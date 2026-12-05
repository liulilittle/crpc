cmake_minimum_required(VERSION 3.16)
project(crpc VERSION 2.0.0 LANGUAGES CXX)

# ---------------------------------------------------------------------------
# Options
# ---------------------------------------------------------------------------

option(CRPC_BUILD_TESTS "Build the test suite" ON)
option(CRPC_BUILD_BENCH "Build microbenchmarks" OFF)
option(CRPC_BUILD_EXAMPLES "Build the examples" OFF)
option(CRPC_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" ON)
option(CRPC_ENABLE_LTO "Enable link-time optimisation in Release builds" ON)
option(CRPC_BUILD_SHARED "Build crpc as a shared library" OFF)
option(CRPC_WITH_OPENSSL "Enable the OpenSSL TLS backend (HTTPS)" OFF)

# The ODBC bridge is what makes the Access adapter possible: Jet/ACE has no published wire
# protocol, so every maintained client goes through a driver.
option(CRPC_WITH_ODBC "Enable the ODBC bridge (Microsoft Access and other DSNs)" OFF)

set(CRPC_SANITIZER "" CACHE STRING
    "Sanitizer to enable: empty, address, undefined, or thread")

# Dependency locations. Both are consumed read-only through their public
# headers and static libraries. Set these to the checkout roots, either as cache
# variables or through the environment (the one-click scripts forward the
# environment without needing extra arguments).
set(CRPC_RTTI_DIR "" CACHE PATH "Root of the RTTI checkout (overrides the submodule)")
set(CRPC_COROCC_DIR "" CACHE PATH "Root of the corocc checkout (overrides the submodule)")

if(NOT CRPC_RTTI_DIR AND DEFINED ENV{CRPC_RTTI_DIR})
    set(CRPC_RTTI_DIR "$ENV{CRPC_RTTI_DIR}" CACHE PATH "Root of the RTTI checkout" FORCE)
endif()
if(NOT CRPC_COROCC_DIR AND DEFINED ENV{CRPC_COROCC_DIR})
    set(CRPC_COROCC_DIR "$ENV{CRPC_COROCC_DIR}" CACHE PATH "Root of the corocc checkout" FORCE)
endif()

# Both dependencies are git submodules under third_party/. An explicit cache
# variable or environment variable still wins, so a checkout that lives
# elsewhere keeps working without editing anything; but the default is now the
# in-tree submodule, which is what makes a fresh clone build with no extra
# flags and pins the dependency to the exact commit this tree was tested with.
if(NOT CRPC_RTTI_DIR AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/rtti/CMakeLists.txt")
    set(CRPC_RTTI_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/rtti" CACHE PATH
        "Root of the RTTI checkout" FORCE)
    set(CRPC_RTTI_FROM_SUBMODULE ON)
endif()
if(NOT CRPC_COROCC_DIR AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/corocc/CMakeLists.txt")
    set(CRPC_COROCC_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/corocc" CACHE PATH
        "Root of the corocc checkout" FORCE)
    set(CRPC_COROCC_FROM_SUBMODULE ON)
endif()

# ---------------------------------------------------------------------------
# Global settings
# ---------------------------------------------------------------------------

# C++17 is the default. An explicit -DCMAKE_CXX_STANDARD (the C++20 co_await
# build uses one) wins, so the language mode is not silently forced back to 17.
if(NOT DEFINED CMAKE_CXX_STANDARD)
    set(CMAKE_CXX_STANDARD 17)
endif()
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

if(MSVC)
    # The conformance and warning flags below are C/C++ compiler options, not
    # assembler options. They are attached at directory scope so that every
    # in-tree target inherits them, but that scope also reaches the vendored
    # corocc MASM backend (ml64/ml under the Visual Studio generator). Scoping
    # each option with a COMPILE_LANGUAGE generator expression keeps them on
    # C and C++ sources only: ml64 otherwise rejects /W4 /WX /utf-8 as
    # "invalid command-line option" (A4018/A4008), which MSB3721 turns into a
    # hard build failure and the missing x86_64_ms.obj then breaks the link.
    #
    # /utf-8 keeps source encoding stable; /permissive- enforces standard
    # conformance; /Zc:preprocessor is required by the RTTI macro machinery.
    add_compile_options(
        "$<$<COMPILE_LANGUAGE:C,CXX>:/utf-8>"
        "$<$<COMPILE_LANGUAGE:C,CXX>:/permissive->"
        "$<$<COMPILE_LANGUAGE:C,CXX>:/Zc:preprocessor>"
        "$<$<COMPILE_LANGUAGE:C,CXX>:/Zc:__cplusplus>"
    )
    # NOMINMAX and WIN32_LEAN_AND_MEAN are defined for every target: a public
    # header that ends up including <windows.h> would otherwise turn min/max
    # into macros and break std::min/std::max in consumer code.
    add_compile_definitions(NOMINMAX WIN32_LEAN_AND_MEAN)
    if(CRPC_WARNINGS_AS_ERRORS)
        add_compile_options(
            "$<$<COMPILE_LANGUAGE:C,CXX>:/W4>"
            "$<$<COMPILE_LANGUAGE:C,CXX>:/WX>"
            "$<$<COMPILE_LANGUAGE:C,CXX>:/we4062>"
        )
    else()
        add_compile_options("$<$<COMPILE_LANGUAGE:C,CXX>:/W4>")
    endif()
    # Release keeps a PDB. A Release crash in CI is currently undiagnosable:
    # `test_framework.hpp` can only write a minidump when a matching PDB
    # exists, and without /Zi the Release binaries carry no debug info at
    # all, so a 0xC0000005 arrives as a bare exit code with no stack.
    # /Zi + /DEBUG cost build time and disk, not runtime speed, and only
    # affect the MSVC build. A dump is still written only when the harness
    # is told where to put it (CRPC_TEST_MINIDUMP_DIR), so no test's
    # behaviour changes.
    add_compile_options("$<$<COMPILE_LANGUAGE:C,CXX>:/Zi>")
    add_link_options("$<$<CONFIG:Release>:/DEBUG>")
    add_link_options("$<$<CONFIG:RelWithDebInfo>:/DEBUG>")
else()
    # GCC/Clang warning policy. It is kept in a variable and attached to the
    # crpc target below (target_compile_options) rather than to the directory
    # (add_compile_options). Directory-scope options are inherited by every
    # add_subdirectory(), including the vendored corocc checkout further down,
    # whose own -Werror then turns crpc's -Wpedantic into hard errors in
    # third-party code crpc does not own. PUBLIC scope still propagates the
    # policy to every in-tree consumer (tests, bench, examples) through their
    # link to crpc, so crpc's own code stays fully checked.
    set(CRPC_WARNING_OPTIONS -Wall -Wextra -Wpedantic)
    if(CRPC_WARNINGS_AS_ERRORS)
        list(APPEND CRPC_WARNING_OPTIONS -Werror)
    endif()
endif()

# Kept in a variable and applied to the crpc target below, for the same
# reason as the warning policy: add_compile_options() is directory-scoped
# and would instrument the vendored rtti and corocc checkouts too. corocc
# uses atomic_thread_fence, which -fsanitize=thread rejects outright
# ("atomic_thread_fence is not supported with -fsanitize=thread"), so a
# directory-scoped flag makes the TSan configuration impossible to build.
# Instrumenting the code this project owns is what the gate is for;
# third-party code is not analysed, which can hide a race inside it but
# never invents one here.
set(CRPC_SANITIZER_OPTIONS "")
if(CRPC_SANITIZER)
    if(MSVC)
        set(CRPC_SANITIZER_OPTIONS /fsanitize=${CRPC_SANITIZER})
    else()
        set(CRPC_SANITIZER_OPTIONS -fsanitize=${CRPC_SANITIZER} -fno-omit-frame-pointer)
        # UBSan is recoverable by default: it prints a report and the program
        # still exits 0, so a CI job that only looks at the exit code cannot
        # fail on undefined behaviour. -fno-sanitize-recover=all turns every
        # UBSan diagnostic into a trap. Scope it to the undefined sanitizer:
        # ASan/TSan already abort on error, and adding the option there would
        # change their exit behaviour for no reason.
        if(CRPC_SANITIZER STREQUAL "undefined")
            list(APPEND CRPC_SANITIZER_OPTIONS -fno-sanitize-recover=all)
        endif()
    endif()
endif()

if(CRPC_ENABLE_LTO AND NOT CRPC_SANITIZER)
    include(CheckIPOSupported)
    check_ipo_supported(RESULT CRPC_IPO_SUPPORTED OUTPUT CRPC_IPO_ERROR)
    if(CRPC_IPO_SUPPORTED)
        set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE ON)
    endif()
endif()

# ---------------------------------------------------------------------------
# Dependencies
# ---------------------------------------------------------------------------

if(CRPC_RTTI_DIR)
    if(NOT EXISTS "${CRPC_RTTI_DIR}/include/rtti/reflect.hpp")
        message(FATAL_ERROR "CRPC_RTTI_DIR does not look like an RTTI checkout: ${CRPC_RTTI_DIR}")
    endif()
    add_subdirectory("${CRPC_RTTI_DIR}" "${CMAKE_BINARY_DIR}/_deps/rtti" EXCLUDE_FROM_ALL)
    set(CRPC_HAVE_RTTI ON)
else()
    message(STATUS "CRPC_RTTI_DIR not set: RTTI-dependent components are disabled")
    set(CRPC_HAVE_RTTI OFF)
endif()

if(CRPC_COROCC_DIR)
    if(NOT EXISTS "${CRPC_COROCC_DIR}/include/corocc/coro.h")
        message(FATAL_ERROR "CRPC_COROCC_DIR does not look like a corocc checkout: ${CRPC_COROCC_DIR}")
    endif()
    set(COROCC_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    add_subdirectory("${CRPC_COROCC_DIR}" "${CMAKE_BINARY_DIR}/_deps/corocc" EXCLUDE_FROM_ALL)
    set(CRPC_HAVE_COROCC ON)
else()
    message(STATUS "CRPC_COROCC_DIR not set: coroutine-backed components are disabled")
    set(CRPC_HAVE_COROCC OFF)
endif()

# ---------------------------------------------------------------------------
# Vendored header-only libraries (git submodules under third_party/)
# ---------------------------------------------------------------------------
#
# `mpmc_map` and `mpmc_queue` both declare an INTERFACE target literally named
# `mpmc`, so add_subdirectory() on both would be a duplicate-target error. They
# are header-only and their whole interface is an include directory, so this
# project exposes one combined target instead of editing either checkout. The
# upstream repositories are treated as read-only: they are already tested where
# they live, and a local patch here would mean re-testing them here too.
set(CRPC_MPMC_MAP_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/mpmc_map")
set(CRPC_MPMC_QUEUE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/mpmc_queue")

add_library(crpc_mpmc INTERFACE)
if(EXISTS "${CRPC_MPMC_MAP_DIR}/include/mpmc/mpmc_map.hpp")
    target_include_directories(crpc_mpmc INTERFACE "${CRPC_MPMC_MAP_DIR}/include")
    message(STATUS "CRPC: mpmc_map headers enabled (third_party/mpmc_map)")
endif()
if(EXISTS "${CRPC_MPMC_QUEUE_DIR}/include/mpmc/mpmc_queue.hpp")
    target_include_directories(crpc_mpmc INTERFACE "${CRPC_MPMC_QUEUE_DIR}/include")
    message(STATUS "CRPC: mpmc_queue headers enabled (third_party/mpmc_queue)")
endif()
if(CRPC_HAVE_COROCC)
    # The queue's blocking operations are built on the coroutine primitives.
    target_link_libraries(crpc_mpmc INTERFACE corocc)
endif()

# Without the RTTI checkout the suite still builds and runs: only the targets
# that register reflected types are dropped (see tests/CMakeLists.txt). A
# FATAL_ERROR here would reject a configuration that is known to work, so the
# gate is per target and this block only reports the consequence.
if(CRPC_BUILD_TESTS AND NOT CRPC_HAVE_RTTI)
    message(STATUS
        "CRPC: tests that use the RTTI reflection macros are skipped; "
        "set CRPC_RTTI_DIR (CMake variable or environment) to include them")
endif()

# ---------------------------------------------------------------------------
# Core library
# ---------------------------------------------------------------------------
#
# The library builds either as a static archive or as a shared library. Both
# forms are first-class: a static build is the default because it has no
# runtime deployment requirements, and a shared build is what a plugin host or
# a multi-language deployment needs. The ABI rules in docs/abi.md apply to the
# shared form.
#
# CRPC_BUILD_SHARED=ON  -> shared library, CRPC_SHARED/CRPC_BUILDING defined
# CRPC_BUILD_SHARED=OFF -> static archive (default)

# CRPC_BUILD_SHARED is declared in the options block at the top.

set(CRPC_LIBRARY_TYPE STATIC)
if(CRPC_BUILD_SHARED)
    set(CRPC_LIBRARY_TYPE SHARED)
endif()

add_library(crpc ${CRPC_LIBRARY_TYPE})

# The warning policy is target-scoped, not directory-scoped, so it never
# reaches the vendored corocc checkout while still covering every target that
# links crpc (the library itself, tests, bench, examples). MSVC keeps its
# directory-level policy above: its options are language-guarded to C/CXX and
# already exclude the MASM backend.
if(NOT MSVC)
    target_compile_options(crpc PUBLIC ${CRPC_WARNING_OPTIONS})
endif()

if(CRPC_SANITIZER_OPTIONS)
    # PUBLIC so tests, bench and examples are instrumented too: an
    # uninstrumented test cannot observe the library's races.
    target_compile_options(crpc PUBLIC ${CRPC_SANITIZER_OPTIONS})
    target_link_options(crpc PUBLIC ${CRPC_SANITIZER_OPTIONS})
endif()

# CRPC_TESTING is defined for the LIBRARY only when the test suite is built
# (CRPC_BUILD_TESTS=ON), so the test-only seams are compiled into `crpc.lib` in
# exactly the same configurations where test executables exist
# (tests/CMakeLists.txt defines it for those targets too, so declaration,
# definition and calls all agree). A pure ship build (CRPC_BUILD_TESTS=OFF)
# defines it nowhere, so the symbols are absent from the shipped library and
# cannot be reached by a caller -- each header declaration is inside
# `#if defined(CRPC_TESTING)`. The guarded seams are the 6+1 members:
#   registry_client::set_request_identity      registry_client::set_stale_retries
#   registry_client::set_token_issued_at       registry_client::local_anchor_for
#   registry_client::set_local_anchor          registry_service::set_authority_for_test
#   registry_service::inject_persist_failure
# (`registry_client::set_local_anchor` was the first, guarded since 1afd9cb;
#  the other 6 joined it in the D2 ship-view 6[F] fix.)
#
# Keying off CRPC_BUILD_TESTS (not the build configuration) is deliberate: the
# seam is for tests, and a production build must not carry it in any config. The
# generator expression ties the library to the real test-build flag without a
# second target, keeping every configuration consistent.
target_compile_definitions(crpc PRIVATE $<$<BOOL:${CRPC_BUILD_TESTS}>:CRPC_TESTING>)

# Sources are discovered by pattern so that independent subsystems can be added
# without editing this file. CONFIGURE_DEPENDS re-globs on reconfigure.
file(GLOB_RECURSE CRPC_CORE_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp")
target_sources(crpc PRIVATE ${CRPC_CORE_SOURCES})

# t2s.cpp includes a generated table whose two phrase blobs are 308 KB and
# 503 KB of data written as adjacent string literals. Clang reports those as
# -Woverlength-strings ("exceeds maximum length 65536 that C++ compilers are
# required to support") and -Werror turns it into a build failure; GCC does
# not diagnose the case at all, and MSVC accepts it. Splitting the literals
# does not help, because adjacent literals are concatenated into a single
# object before the limit applies. The warning is about a portability
# ceiling on compiler support, not about a defect in the data, so it is
# disabled for this one translation unit rather than weakening the policy
# for the whole target.
if(NOT MSVC)
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/src/text/t2s.cpp"
        PROPERTIES COMPILE_OPTIONS "-Wno-overlength-strings")
endif()

# The alias keeps test and consumer targets independent of the library type.
add_library(crpc::crpc ALIAS crpc)
add_library(crpc_core ALIAS crpc)

target_include_directories(crpc PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)

target_compile_features(crpc PUBLIC cxx_std_17)

if(CRPC_BUILD_SHARED)
    target_compile_definitions(crpc PUBLIC CRPC_SHARED)
    target_compile_definitions(crpc PRIVATE CRPC_BUILDING)
    set_target_properties(crpc PROPERTIES
        CXX_VISIBILITY_PRESET hidden
        VISIBILITY_INLINES_HIDDEN ON
        WINDOWS_EXPORT_ALL_SYMBOLS OFF)
    if(MSVC)
        # C4251 warns that a class with a private STL member is exported. The
        # members are private and never appear in a signature; what they affect
        # is the object's size and layout, which docs/abi.md section 7 already
        # constrains to "same toolchain family and debug setting". Suppressing
        # the warning here records that decision rather than hiding an unknown
        # risk: a consumer built with a different STL is unsupported either way.
        target_compile_options(crpc PUBLIC /wd4251)
    endif()
    if(NOT MSVC)
        # Every exported symbol is marked CRPC_API; anything else stays hidden.
        target_link_options(crpc PRIVATE -Wl,--no-undefined)
    endif()
endif()

# ---------------------------------------------------------------------------
# Executable placement
# ---------------------------------------------------------------------------
#
# In a shared build every consumer executable imports crpc.dll, which is
# written to the build root. Windows resolves an import from the executable's
# own directory (then the system directories, then the current directory); it
# never searches the *parent* of the executable's directory. An executable left
# in its per-directory default location (tests/, bench/) would therefore die
# before main() with STATUS_DLL_NOT_FOUND (0xC0000135), which a test runner
# reports as a bare exit code with no output -- indistinguishable from a hang.
#
# The fix is placement, not copying: every consumer executable sets
# RUNTIME_OUTPUT_DIRECTORY to the build root (see tests/CMakeLists.txt and
# bench/CMakeLists.txt), so it is written next to crpc.dll and the loader finds
# the import with no PATH entry and no working-directory property. A POST_BUILD
# copy of the DLL would only run when the executable itself relinks, so a
# library-only rebuild would leave a stale crpc.dll beside the executable and a
# test run could pass against the old binary.
#
# Static builds use the same property: the executables sit next to crpc.lib and
# the layout is identical in both modes.

# Platform libraries the transport and timing layers need.
if(WIN32)
    target_link_libraries(crpc PUBLIC ws2_32 mswsock)
    if(CRPC_WITH_ODBC)
        # odbc32 is the driver manager every Windows install ships; a specific driver is
        # what a connection string names.
        target_link_libraries(crpc PUBLIC odbc32)
        target_compile_definitions(crpc PUBLIC CRPC_HAVE_ODBC=1)
        message(STATUS "CRPC: ODBC bridge enabled")
    else()
        message(STATUS "CRPC: ODBC bridge disabled")
    endif()
elseif(UNIX)
    find_package(Threads REQUIRED)
    target_link_libraries(crpc PUBLIC Threads::Threads)
endif()

if(CRPC_HAVE_COROCC)
    target_link_libraries(crpc PUBLIC corocc)
    target_compile_definitions(crpc PUBLIC CRPC_HAVE_COROCC=1)
endif()

if(CRPC_HAVE_RTTI)
    target_link_libraries(crpc PUBLIC rtti)
    target_compile_definitions(crpc PUBLIC CRPC_HAVE_RTTI=1)
endif()

# The vendored MPMC containers are public API: application code is expected to
# use them directly for shared state, so the include paths travel with `crpc`.
if(TARGET crpc_mpmc)
    target_link_libraries(crpc PUBLIC crpc_mpmc)
    target_compile_definitions(crpc PUBLIC CRPC_HAVE_MPMC=1)
endif()

# --- Optional OpenSSL TLS backend -------------------------------------------
#
# Off by default: the library is fully functional without it (plain TCP and
# HTTP/1.1 + HTTP/2 over cleartext). Turning it on adds the HTTPS entry point.
# The public headers never include an OpenSSL header, so consumers that do not
# enable it are unaffected.

if(CRPC_WITH_OPENSSL)
    find_package(OpenSSL REQUIRED)
    target_link_libraries(crpc PUBLIC OpenSSL::SSL OpenSSL::Crypto)
    target_compile_definitions(crpc PUBLIC CRPC_HAVE_OPENSSL=1)
    message(STATUS "CRPC: OpenSSL ${OPENSSL_VERSION} enabled (HTTPS)")
else()
    message(STATUS "CRPC: OpenSSL disabled (no HTTPS)")
endif()


# The codec layer consumes RTTI's public reflection headers and (for JSON and
# the text/schema adapters) its compiled static library. Linking it PUBLIC also
# propagates the RTTI include directory to every crpc consumer. This is already
# covered by the CRPC_HAVE_RTTI block above; the duplicate was removed.

# ---------------------------------------------------------------------------
# Tests
# ---------------------------------------------------------------------------

# enable_testing() has to run for the examples and for the shared ship build
# too: examples/CMakeLists.txt registers one CTest entry per example and its
# header comment promises "a build proves it actually runs"; a shared build with
# CRPC_BUILD_TESTS=OFF registers crpc_test_shared_link below, and without
# enable_testing() add_test() would either fail or be silently ignored, leaving
# the export gate out of `ctest` in exactly the configuration that ships.
# That was only true when CRPC_BUILD_TESTS or CRPC_BUILD_EXAMPLES was set, so
# the ship configuration (BUILD_SHARED=ON, TESTS=OFF, EXAMPLES=OFF) produced a
# tree where `ctest -N` listed 0 tests and nothing ran.
if(CRPC_BUILD_TESTS OR CRPC_BUILD_EXAMPLES OR CRPC_BUILD_SHARED)
    enable_testing()

    # RTTI's own CMakeLists calls enable_testing() and registers its test
    # binaries unconditionally. We add it with EXCLUDE_FROM_ALL (we only need
    # the library), so those entries exist in CTest but are never built, which
    # makes `ctest` report three "Not Run" failures -- and they appear in the
    # examples-only tree as soon as enable_testing() is called there too. They
    # belong to the dependency's own CI, not to ours: exclude them by name
    # rather than patching the dependency. The ignore list therefore has to be
    # written whenever enable_testing() is, not only for the test build.
    set(CRPC_EXTERNAL_TESTS
        rtti_tests
        rtti_proto_extension_tests
        rtti_flat_schema_tests
        rtti_bench)
    file(WRITE "${CMAKE_BINARY_DIR}/CTestCustom.cmake"
         "set(CTEST_CUSTOM_TESTS_IGNORE \${CTEST_CUSTOM_TESTS_IGNORE} ${CRPC_EXTERNAL_TESTS})\n")
endif()

if(CRPC_BUILD_TESTS)
    add_subdirectory(tests)
endif()

# --- Shared-build link gate (ship shape) ------------------------------------
#
# This is the same target that tests/CMakeLists.txt builds when the test suite
# is on. It is registered here as well so the shared-build consumer gate exists
# in the *ship* configuration (CRPC_BUILD_SHARED=ON, CRPC_BUILD_TESTS=OFF),
# which is the configuration a release DLL is produced in: without this block
# `ctest -N` listed 0 tests there, and the only thing that could have caught a
# public symbol missing from the export table -- the consumer link probe -- was
# never built at all. The target is defined once per configuration: this block
# covers TESTS=OFF, tests/CMakeLists.txt covers TESTS=ON, and the guards are
# mutually exclusive, so no name is ever defined twice.
if(CRPC_BUILD_SHARED AND NOT CRPC_BUILD_TESTS)
    # Boundary mirrors tests/CMakeLists.txt: the executable is written to the
    # build root, beside crpc.dll, so the import resolves from its own directory.
    add_executable(crpc_test_shared_link
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_shared_link.cpp")
    target_link_libraries(crpc_test_shared_link PRIVATE crpc_core)
    target_include_directories(crpc_test_shared_link
        PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests)
    set_target_properties(crpc_test_shared_link PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
    add_test(NAME crpc_test_shared_link COMMAND crpc_test_shared_link)
    set_tests_properties(crpc_test_shared_link PROPERTIES TIMEOUT 60)
endif()

if(CRPC_BUILD_BENCH)
    add_subdirectory(bench)
endif()

if(CRPC_BUILD_EXAMPLES)
    add_subdirectory(examples)
endif()

