# CRPC test suite.
#
# Tests are discovered by pattern so that adding a test file never requires
# editing this file. That keeps parallel work on independent subsystems free of
# merge conflicts on the build script. CONFIGURE_DEPENDS makes CMake re-glob
# when a file is added or removed, so a stale configure is not a trap.

# The C ABI smoke test is a real C translation unit (not C++ compiled with a C
# driver), so the C language must be enabled for this directory.
enable_language(C)

# Every test executable is written to the build root, next to crpc.dll (shared
# builds) and crpc.lib (static builds). Windows resolves an import from the
# executable's own directory and then the current directory; it does not search
# the parent of the executable's directory, so a test staged into <build>/tests/
# would die before main() with STATUS_DLL_NOT_FOUND (0xC0000135).
#
# `RUNTIME_OUTPUT_DIRECTORY` is used instead of a POST_BUILD copy of crpc.dll
# because a copy command attached to the executable only runs when that
# executable relinks. In the common loop "edit the library, rebuild" only
# crpc.dll is relinked, so a stale copy would survive beside the test and the
# suite could pass against the old DLL.
#
# The scripts only ever select single-configuration generators (Ninja, or NMake
# Makefiles as a fallback), so the build root is exactly the directory above and
# `scripts/test.ps1` / `scripts/test.sh` look for the executables there. A
# multi-configuration generator (Visual Studio) would append `/<CONFIG>`
# automatically, so this setting would still be right for the build itself, but
# those generators are not supported by the scripts: the probe path would not
# resolve. Use `cmake --build <dir> --config <cfg>` directly in that case.

file(GLOB CRPC_TEST_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/test_*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/*/test_*.cpp")

# One executable per top-level test file: test_<area>.cpp becomes
# crpc_test_<area>. A nested file tests/<area>/test_<case>.cpp joins the
# executable of that area when it exists, otherwise it gets its own.
#
# test_codec, test_mvc and the ORM suite are skipped without the RTTI
# dependency: they use RTTI_DEFINE_TYPE / CRPC_ORM_ENTITY unconditionally and do
# not compile when CRPC_HAVE_RTTI is off. Every other test builds and runs in
# both cases, so this is a per-target guard rather than a hard requirement on
# the whole suite.
set(CRPC_RTTI_DEPENDENT_TESTS test_codec test_mvc test_orm_metadata test_orm_sql
                              test_orm_session test_orm_value test_orm_mysql_it)
if(NOT CRPC_HAVE_RTTI)
    message(STATUS "CRPC: RTTI dependency absent, skipping ${CRPC_RTTI_DEPENDENT_TESTS}")
endif()

foreach(source ${CRPC_TEST_SOURCES})
    get_filename_component(file_name "${source}" NAME_WE)
    get_filename_component(dir_name "${source}" DIRECTORY)
    get_filename_component(dir_name "${dir_name}" NAME)

    # test_shared_link is the shared-build consumer gate. It is registered
    # explicitly below, and only when CRPC_BUILD_SHARED=ON: in a static build
    # every symbol is in the archive by definition, so the probe would not
    # test anything the other targets do not already cover.
    if(file_name STREQUAL "test_shared_link")
        continue()
    endif()

    if(NOT CRPC_HAVE_RTTI AND file_name IN_LIST CRPC_RTTI_DEPENDENT_TESTS)
        continue()
    endif()

    if(dir_name STREQUAL "tests")
        set(target "crpc_${file_name}")
        set(sources "${source}")
    else()
        set(target "crpc_test_${dir_name}_${file_name}")
        set(sources "${source}")
    endif()

    add_executable(${target} ${sources})
    target_link_libraries(${target} PRIVATE crpc_core)
    # `CRPC_TESTING` is defined for TEST TARGETS ONLY. It unlocks test-only
    # seams in public headers (the 6+1 members named in CMakeLists.txt:
    # registry_client::set_request_identity / set_stale_retries /
    # set_token_issued_at / local_anchor_for / set_local_anchor and
    # registry_service::set_authority_for_test / inject_persist_failure), which
    # let a case construct a state that is unreachable through the published API
    # -- a client that keeps its anchor while the service it talks to restarts.
    # The library defines the same macro for its own translation units, but only
    # when CRPC_BUILD_TESTS=ON (CMakeLists.txt: `$<BOOL:${CRPC_BUILD_TESTS}>`), so
    # the examples -- which never define it -- cannot reach a seam: a seam is
    # present only where a consumer that names it is compiled with the macro too
    # (the header's `#if defined` is evaluated per TU).
    target_compile_definitions(${target} PRIVATE CRPC_TESTING)
    if(WIN32)
        # `tests/ephemeral_ports.hpp` reads the system TCP table so a
        # connection-churning case can tell "this machine ran out of
        # ephemeral ports" from "the iteration failed for a reason that
        # matters". iphlpapi is a Windows system library.
        target_link_libraries(${target} PRIVATE iphlpapi)
    endif()
    target_include_directories(${target} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    set_target_properties(${target} PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
    add_test(NAME ${target} COMMAND ${target})
    # The timeout is a hang detector, not a performance gate. A deadlock never
    # finishes, so any finite limit catches it; a limit tight enough to also
    # bound runtime turns "this machine is slow or busy" into a gate failure.
    # It did: a flat 30 s timed out `crpc_test_rpc_core` (44 s of 21992 checks
    # in a Debug x86 build) and `crpc_test_abi_docs` (41 s, since fixed to 2.8 s
    # by indexing its scan). 120 s keeps ~2.7x headroom over the slowest
    # legitimate case while still failing a hang inside a run.
    set_tests_properties(${target} PROPERTIES TIMEOUT 120)
endforeach()

# --- C4 write-failure regression: the test TU uses a `#define private public`
# hack to read logger::file_size_, so it must obtain the singleton from a helper
# TU compiled WITHOUT the hack (private ctor/dtor keep production mangling).
if(TARGET crpc_test_log_write_failure)
    target_sources(crpc_test_log_write_failure PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/support/log_write_failure_helper.cpp")
endif()

# server_client is the slowest suite (55 s in Debug x86: it starts real
# runtimes and waits for deadlines to expire). It needs more than the default
# hang window, and it is a wall-clock-bound test rather than a compute one.
set_tests_properties(crpc_test_server_client PROPERTIES TIMEOUT 300)
# The lane E2E suite drives real shard runtimes plus one bounded gap wait of
# 3 s; on a saturated box every runtime-driven wait slows down together, so
# the suite gets the same headroom as the server/client suite.
set_tests_properties(crpc_test_rpc_lanes PROPERTIES TIMEOUT 300)

# --- Connect-latency gate: must not share the machine ---------------------
#
# `crpc_test_io_connect_latency` asserts a p90 on connection establishment, so
# it is only meaningful when the box is not saturated. A wall-clock form of
# the same check was tried inside test_io_iocp and went red on a correct
# build under `ctest -j24` (8 of 200 connects over 8 ms), which is a defect in
# the check, not in the library. RUN_SERIAL is the stated scope limit: the
# case still runs in the same suite, just not concurrently with 20+ siblings.
set_tests_properties(crpc_test_io_connect_latency PROPERTIES
    TIMEOUT 120 RUN_SERIAL TRUE)

# --- fmt negative-compile gate -----------------------------------------------
# Keep try_compile compile-only: an executable target can fail at link time and
# accidentally make valid format strings look rejected.
set(CRPC_FMT_COMPILE_FAIL_DIR "${CMAKE_CURRENT_SOURCE_DIR}/fmt_compile_fail")
set(CRPC_FMT_MUST_FAIL
    currency_needs_symbol.cpp
    integer_precision_rejected.cpp
    out_of_range.cpp
    runtime_string_rejected.cpp
    runtime_char_array_rejected.cpp
    runtime_const_char_pointer_rejected.cpp
    type_mismatch.cpp
    unknown_specifier.cpp)
set(CRPC_FMT_MUST_PASS valid_control.cpp)
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

foreach(file ${CRPC_FMT_MUST_FAIL})
    try_compile(CRPC_FMT_NEGATIVE_COMPILED
        "${CMAKE_CURRENT_BINARY_DIR}/fmt_compile_fail/${file}"
        "${CRPC_FMT_COMPILE_FAIL_DIR}/${file}"
        CMAKE_FLAGS
            "-DCMAKE_CXX_STANDARD=17"
            "-DCMAKE_CXX_STANDARD_REQUIRED=ON"
            "-DCMAKE_CXX_EXTENSIONS=OFF"
            "-DINCLUDE_DIRECTORIES=${CMAKE_SOURCE_DIR}/include"
        OUTPUT_VARIABLE CRPC_FMT_NEGATIVE_OUT)
    if(CRPC_FMT_NEGATIVE_COMPILED)
        message(FATAL_ERROR
            "tests/fmt_compile_fail/${file} compiled but must not compile")
    endif()
    if(CRPC_FMT_NEGATIVE_OUT MATCHES "C1083"
       OR CRPC_FMT_NEGATIVE_OUT MATCHES "LNK[0-9]"
       OR CRPC_FMT_NEGATIVE_OUT MATCHES "No such file or directory"
       OR CRPC_FMT_NEGATIVE_OUT MATCHES "file not found")
        message(FATAL_ERROR
            "tests/fmt_compile_fail/${file} failed for the wrong reason "
            "(missing header or link error):\n${CRPC_FMT_NEGATIVE_OUT}")
    endif()
    if(CRPC_FMT_NEGATIVE_OUT MATCHES "UNRELATED_FMT_MARKER")
        message(FATAL_ERROR
            "tests/fmt_compile_fail/${file} failed for an unrelated reason:\n${CRPC_FMT_NEGATIVE_OUT}")
    endif()
    # A runtime string reaching the wrapper is rejected by the `S::str()`
    # lookup, not by a static_assert: `std::string`, `char[]` and `const char*`
    # have no `str` member, so every compiler stops there. The diagnostics
    # differ per compiler and per argument shape -- clang: "no member named
    # 'str'", gcc: "'str' is not a member of", MSVC on std::string: "is not a
    # member of" (C2039), but MSVC on `char[]`/`const char*`: C2825/C2510
    # ("left of '::' must be a class/struct/union") plus C3861 ('str': identifier
    # not found). The gate therefore keys on the error codes as well as the
    # message text, so it holds under any console code page.
    if(file MATCHES "^runtime_.*_rejected\\.cpp$")
        if(NOT CRPC_FMT_NEGATIVE_OUT MATCHES
            "no matching function|cannot convert|no viable|not a member|no member named|has no members|is not a member|does not have a member|C2039|C2510|C2825|C3861")
            message(FATAL_ERROR
                "tests/fmt_compile_fail/${file} failed without a format-wrapper diagnostic:\n${CRPC_FMT_NEGATIVE_OUT}")
        endif()
    else()
        if(NOT CRPC_FMT_NEGATIVE_OUT MATCHES "static assertion failed|static_assert")
            message(FATAL_ERROR
                "tests/fmt_compile_fail/${file} failed without a static assertion:\n${CRPC_FMT_NEGATIVE_OUT}")
        endif()
    endif()
endforeach()

try_compile(CRPC_FMT_POSITIVE_COMPILED
    "${CMAKE_CURRENT_BINARY_DIR}/fmt_compile_fail/${CRPC_FMT_MUST_PASS}"
    "${CRPC_FMT_COMPILE_FAIL_DIR}/${CRPC_FMT_MUST_PASS}"
    CMAKE_FLAGS
        "-DCMAKE_CXX_STANDARD=17"
        "-DCMAKE_CXX_STANDARD_REQUIRED=ON"
        "-DCMAKE_CXX_EXTENSIONS=OFF"
        "-DINCLUDE_DIRECTORIES=${CMAKE_SOURCE_DIR}/include"
    OUTPUT_VARIABLE CRPC_FMT_POSITIVE_OUT)
if(NOT CRPC_FMT_POSITIVE_COMPILED)
    message(FATAL_ERROR
        "tests/fmt_compile_fail/${CRPC_FMT_MUST_PASS} must compile but did not:\n${CRPC_FMT_POSITIVE_OUT}")
endif()

# --- C ABI smoke test --------------------------------------------------------
# Compiled as C and linked against the (C++) library. LINKER_LANGUAGE CXX is
# required because the library needs the C++ runtime at link time.
add_executable(crpc_test_c_api "${CMAKE_CURRENT_SOURCE_DIR}/test_c_api.c")
set_target_properties(crpc_test_c_api PROPERTIES
    LINKER_LANGUAGE CXX
    C_STANDARD 11
    C_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
target_link_libraries(crpc_test_c_api PRIVATE crpc_core)
add_test(NAME crpc_test_c_api COMMAND crpc_test_c_api)
set_tests_properties(crpc_test_c_api PROPERTIES TIMEOUT 30)

# --- Shared-build link gate --------------------------------------------------
#
# A shared build only works if every public symbol a consumer can reference is
# in the export table. That is not something a runtime assertion can check: the
# failure mode is an unresolved external at *consumer* link time, and it can be
# reached through header-inline templates that no hand-written call list
# mentions (client_detail::wake_functor calls call_core::signal; mvc's
# bind_request calls route_params::find and header_list::find/add).
#
# Building this target against the shared library turns that into a build
# failure. It is registered for CRPC_BUILD_SHARED=ON in every configuration,
# including a no-RTTI one: the reflection DTO inside it is guarded by
# `#if CRPC_HAVE_RTTI` and the one case that needs it skips, so the export
# check itself survives. Registering it only when RTTI is present would leave a
# no-RTTI shared build with no runtime export gate at all -- and a symbol no
# test references would then go missing with no warning.
if(CRPC_BUILD_SHARED)
    add_executable(crpc_test_shared_link
        "${CMAKE_CURRENT_SOURCE_DIR}/test_shared_link.cpp")
    target_link_libraries(crpc_test_shared_link PRIVATE crpc_core)
    target_include_directories(crpc_test_shared_link
        PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    # Same placement as every other test: the executable sits in the build root
    # next to crpc.dll, so the import resolves from its own directory.
    set_target_properties(crpc_test_shared_link PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
    add_test(NAME crpc_test_shared_link COMMAND crpc_test_shared_link)
    set_tests_properties(crpc_test_shared_link PROPERTIES TIMEOUT 60)
endif()
