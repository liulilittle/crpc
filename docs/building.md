# Building and testing CRPC

[简体中文](building.zh-CN.md) | **English**

Version 2.0 / 2026-10-24

This document describes how to configure, build, test and diagnose CRPC on
Windows and Linux. The one-click scripts are the supported entry point; CI is
designed to call the same scripts rather than reimplement their logic.

## Contents

| # | Section |
|---|---|
| [1](#s1) | Prerequisites |
| [2](#s2) | Dependency checkouts |
| [3](#s3) | CMake options |
| [4](#s4) | Static and shared builds |
| [5](#s5) | One-click scripts |
| [6](#s6) | Build layout and artifacts |
| [7](#s7) | Sanitizers |
| [8](#s8) | Unattended Windows tests |
| [9](#s9) | CI reuse |
| [10](#s10) | Troubleshooting |
| [11](#s11) | Verification |

## 1. Prerequisites <a id="s1"></a>

- CMake 3.16 or newer.
- A C++17 compiler: MSVC 2022, GCC 9+, or Clang 10+. The build enables
  `-Wall -Wextra -Wpedantic -Werror` (GCC/Clang) or `/W4 /WX` (MSVC); warnings
  are errors.
- Ninja is preferred; without it the scripts fall back to NMake Makefiles
  (Windows) or the default Unix generator. The compiler is auto-detected:
  `vswhere`/`vcvars` for MSVC, `PATH` for GCC/Clang.
- A filesystem with room for two build trees when `Both` is requested. All
  artifacts go under `.opencode/tmp` by default; no build output is placed in
  the source tree or on `C:` by the scripts.

Windows x86/x64 and Linux x64 are the tested targets. `config.hpp` also accepts
macOS, but only the in-process backend is available there; the epoll backend is
Linux-only and the IOCP backend is Windows-only.

## 2. Dependency checkouts <a id="s2"></a>

Two optional dependencies are consumed through their public headers and CMake
targets:

- **RTTI** — reflection and serialization (`include/rtti/reflect.hpp`).
- **corocc** — stackful coroutines (`include/corocc/coro.h`).

Both dependencies ship as git submodules under `third_party/` (`rtti`, `corocc`),
so a normal clone already has them and the configure step picks the in-tree copy
up automatically; **no `CRPC_RTTI_DIR` / `CRPC_COROCC_DIR` setting is needed
unless you want to point at a checkout somewhere else**. Run
`git submodule update --init --recursive` once if the directories are empty.
Point CMake at their checkout roots with cache variables or environment
variables only in that case:

```powershell
$env:CRPC_RTTI_DIR   = 'F:\RTTI'
$env:CRPC_COROCC_DIR = 'F:\corocc'
.\scripts\build.ps1 -Config Debug -Arch x64
```

```sh
export CRPC_RTTI_DIR=/path/to/RTTI
export CRPC_COROCC_DIR=/path/to/corocc
./scripts/build.sh --config Debug --arch x64
```

The variables are read at configure time only when the cache value is empty, and
an explicit cache variable or environment variable always wins over the in-tree
submodule ([CMakeLists.txt](../CMakeLists.txt):37-51). The scripts also forward an
existing environment value explicitly as `-DCRPC_RTTI_DIR=...` /
`-DCRPC_COROCC_DIR=...`. When neither the variable nor `third_party/<dep>` is
present, the scripts print an error naming both remedies and stop before
configuring; when only the variable is absent they log "using the third_party
submodule" and continue, because this repository always builds the test suite
and the tests that use the reflection macros cannot be compiled without it. Each root is
validated (`include/rtti/reflect.hpp`, `include/corocc/coro.h`) and added with
`add_subdirectory(... EXCLUDE_FROM_ALL)` under the build tree's `_deps`
directory. RTTI's own test entries are excluded by name from CTest because they
are not built under `EXCLUDE_FROM_ALL`. `COROCC_BUILD_TESTS` is forced off.

The strict warning policy (`-Wall -Wextra -Wpedantic -Werror` on GCC/Clang,
`/W4 /WX` on MSVC) is attached to crpc's own targets with
`target_compile_options`, not to the directory, so it never reaches these
vendored checkouts: a dependency's warnings cannot fail the crpc build, and
crpc's `-Wpedantic` is not imposed on third-party code.

If a dependency is absent, the corresponding `CRPC_HAVE_*` macro is off:
RTTI-dependent codecs are not registered, the MVC field-attribute macros are not
defined, and coroutine-backed components are not compiled. The test targets that
register reflected types unconditionally (`test_codec`, `test_mvc`, and in a
shared build `test_shared_link`) are skipped with a `STATUS` message; every other
test still builds and runs. The current CRPC sources do
not call `coro_rt_*`; corocc is linked but its runtime is not yet used. This is
stated so a build without corocc is not mistaken for a broken build.

## 3. CMake options <a id="s3"></a>

| Option | Default | Meaning |
|---|---|---|
| `CRPC_BUILD_TESTS` | `ON` | build `tests/` and register CTest entries |
| `CRPC_BUILD_BENCH` | `OFF` | build `bench/`; benchmarks are not registered in CTest, and in a shared build the benchmark executables sit in the build root next to `crpc.dll` |
| `CRPC_BUILD_EXAMPLES` | `OFF` | build `examples/`; every `quickstart*.cpp` becomes `crpc_example_<file-stem>` and is registered in CTest (quickstart, microservice, MVC, game) |
| `CRPC_WARNINGS_AS_ERRORS` | `ON` | `/W4 /WX` or `-Werror` |
| `CRPC_ENABLE_LTO` | `ON` | IPO/LTO for Release when supported and no sanitizer is active |
| `CRPC_BUILD_SHARED` | `OFF` | build a shared library instead of a static archive |
| `CRPC_WITH_OPENSSL` | `OFF` | find and link OpenSSL, define `CRPC_HAVE_OPENSSL` |
| `CRPC_SANITIZER` | empty | `address`, `undefined`, or `thread` |
| `CRPC_RTTI_DIR` | empty | RTTI checkout root (env fallback) |
| `CRPC_COROCC_DIR` | empty | corocc checkout root (env fallback) |

`CRPC_WITH_OPENSSL` links `OpenSSL::SSL` and `OpenSSL::Crypto` and defines
`CRPC_HAVE_OPENSSL`. The TLS decorator is implemented in
`src/io/tls_openssl.cpp` and exposed through `include/crpc/io/tls.hpp` and
`http_server::listen_tls`; public headers never include an OpenSSL header. With
the option off, the same entry points return `tls_errc::ssl_not_available` and
`test_tls` prints its documented skip line.

Verification status: the guarded branch was built and run under WSL with
OpenSSL 3.0.13, and on Windows with `CRPC_WITH_OPENSSL=ON` against
OpenSSL 4.0.3 (OpenSSL-Win64); `crpc_test_tls` is 8 cases / 80 assertions green
in both configurations. The suite covers the handshake and ALPN, verification
failure, clean EOF, backpressure and resume, truncated records, session
resumption, certificate reload and the paired decorator entry points. Windows
HTTPS is therefore verified for this configuration.

### Compiler feature requirements

**Exceptions.** Headers build without them; the library does not.

- *Prebuilt library, `CRPC_HAVE_RTTI=0`:* all public headers (251 at the time of writing) compile with `-fno-exceptions` and with MSVC `/EHs-c-`. The library itself must be the default exception-enabled build; only the consumer switches exceptions off.
- *Rebuilding the library without exceptions is not supported:* 13 of the 205 `src/` TUs contain a `try`/`catch` statement (e.g. `src/observability/log.cpp` catch `:270` / try `:268`, `src/rpc/dispatcher.cpp` catch `:368` / try `:366`, `src/c_api.cpp` catch `:291` / try `:248`; MSVC reports the `try` line). Failure counts differ per target: Linux GCC 11 of 203, MinGW GCC 12, MSVC 13. The accounting: `src/io/iocp_backend.cpp` is an empty TU only on **non-Windows** GCC; MinGW GCC compiles it and fails on its `try`/`catch` at `:1257`, so MinGW GCC fails on 12 of 203. Relative to Linux GCC, MSVC adds `src/http2/connection.cpp`, which has no `try`/`catch` of its own but trips C4530 inside MSVC's `<vector>(1224)` and fails under `/WX`, and drops `src/io/tls_openssl.cpp`, whose `catch` is preprocessed out without OpenSSL: 11 + 1 + 1 = 13. CMake has no switch that removes exception handling.
- *`CRPC_RTTI_DIR` + `-fno-exceptions`:* fails at the header stage, before any `src/` file: MSVC reports C4530 (C2220 under `/WX`) at the `try` on `rtti/convert.hpp:2597`, GCC reports "exception handling disabled" at the `catch` on `:2599`.

Throw semantics per boundary: [architecture §15](architecture.md#s15). These flags decide what builds, not how a throw is recovered.

**RTTI.** What `-fno-rtti` does depends on whether the reflection dependency is present, and the two cases fail very differently.

- *`CRPC_HAVE_RTTI=0`:* `encode_into`/`decode_from` are a **compile-time error**, not a returned status. The `crpc_binary` branch of the switch instantiates `binary_codec::encode_typed` unconditionally, and its `static_assert` fires: "crpc-binary requires the RTTI dependency" (`include/crpc/codec.hpp:1073`).
- *Reflection present + `-fno-rtti`:* compilation dies inside the dependency before any CRPC template is instantiated. With GCC 13.3 and Clang 18.1.3 the first error is the dependency's own `rtti/reflection.hpp:2183` (`typeid`); GCC reports 34 errors (32 `typeid` sites plus 2 `dynamic_cast` at `rtti/proto.hpp:2527,2529`), while Clang stops at its default 20-error limit, so the `proto.hpp` pair only appears with `-ferror-limit=0`. A newer Clang may report the `proto.hpp` pair first; either way the failure is in the dependency, not in a CRPC header.
- *`CRPC_CAN_USE_TYPEID=0` branch:* an unrecognised custom codec id returns `failed_precondition` (HTTP 409) instead of reaching `typeid` (`include/crpc/codec.hpp:1553-1557`); built-in ids still encode and decode normally. That branch is **currently unreachable through any documented configuration**: `CRPC_HAVE_RTTI=0` trips the `codec.hpp:1073` `static_assert` first (a custom-id call instantiates the `crpc_binary` branch too), reflection plus no `typeid` dies in the dependency, MSVC and clang-cl always derive `1`, and defining the macro yourself is a hard `#error` (`codec.hpp:156-165`). It is kept for a future toolchain that lacks `typeid` but has the reflection library.
- *MSVC `/GR-`:* usable when `CRPC_HAVE_RTTI=0` (cl accepts the static `typeid(T)` that this library writes even under `/GR-`). With the reflection library, `/GR-` reports C4541 at `rtti/proto.hpp:2527,2529` (`dynamic_cast` is UB under `/GR-`): without `/WX` the compile exits 0 with those two warnings -- it builds, with UB -- and with `/WX` the warning becomes C2220.

Two consistency requirements, neither of which a build error can enforce for you:

- `codec.hpp`'s inline templates branch on `CRPC_HAVE_RTTI`, so the consumer's value must match the library's; `CMakeLists.txt:117-120` decides the library side from `CRPC_RTTI_DIR`.
- Every translation unit in one binary must use the same RTTI flags. Flag-level mixing is invisible to the preprocessor, so no `#error` can catch it, and the linker keeps one copy of the inline body: which one depends on link order. Measured with a two-TU probe that branches on `__cpp_rtti` and is linked in both orders, `A(-frtti) B(-fno-rtti)` printed `b=1 a=1` while `B(-fno-rtti) A(-frtti)` printed `b=0 a=0`.

`CRPC_HAVE_RTTI` means "the rtti reflection library is available", not compiler RTTI; the two are orthogonal. With no reflection checkout it is `0`: text/schema codecs are not registered, MVC field-attribute macros are undefined, and MVC binding returns `failed_precondition` (HTTP 409) "binding requires the RTTI dependency" (`mvc/binding.hpp:533`).

```bat
rem MSVC: 251 public headers, no exceptions, no compiler RTTI, warnings are errors.
for /r include %f in (*.hpp *.h) do @cl /nologo /std:c++17 /EHs-c- /GR- /W4 /WX /TP /Zs /I include %f
```

```sh
# GCC: 251 public headers, no exceptions, warnings are errors.
find include -name '*.hpp' -o -name '*.h' | while read -r f; do
  g++ -std=c++17 -fsyntax-only -Wall -Wextra -Wpedantic -Werror \
      -fno-exceptions -I include "$f" || echo "FAIL $f"
done
# Rebuilding the library without exceptions must fail (11 of 205 TUs on GCC):
g++ -std=c++17 -I include -fno-exceptions -c src/observability/log.cpp -o /tmp/log.o
```

The library is one target, `crpc` (alias `crpc::crpc` and `crpc_core`).
Sources are globbed recursively from `src` with `CONFIGURE_DEPENDS`, so adding a
file does not require editing `CMakeLists.txt`.

## 4. Static and shared builds <a id="s4"></a>

The default is a static archive. `-DCRPC_BUILD_SHARED=ON` builds a shared
library and defines `CRPC_SHARED` (public) and `CRPC_BUILDING` (private). The
shared build sets hidden visibility, hides inline symbols, disables automatic
export of all symbols on Windows, and on non-MSVC adds
`-Wl,--no-undefined`. On MSVC, C4251 is suppressed because private STL members
never appear in a signature; the layout rules in [ABI policy](abi.md) still
apply, and a shared library must use the same toolchain family and debug setting
as its consumer.

A shared build carries a **link gate**: `tests/test_shared_link.cpp` is built
against the import library whenever `CRPC_BUILD_SHARED=ON` and the RTTI checkout
is present (the probe registers a reflected DTO), and registered as
`crpc_test_shared_link` in CTest. The file is a consumer, not a unit test: it
includes only public headers and calls the documented API directly, so any
public symbol the shared build fails to export becomes an unresolved external at
link time. It covers three cases a hand-written call list cannot: the
header-inline template `client_detail::wake_functor` (which compiles a call to
`call_core::signal` into the consumer's object file), a type that holds
`std::optional<bulkhead_permit>` by value (whose implicit destructor is emitted
in the consumer), and the namespace-scope helpers such as `parse_query`,
`default_router` and `serialize`. With `CRPC_BUILD_SHARED=OFF` the target is not
created at all: a static archive has no export table to get wrong.

`scripts/build.ps1 -Shared` and `scripts/build.sh --shared` select the shared
build; `scripts/test.ps1 -Shared` / `scripts/test.sh --shared` also run the link
gate directly, so a filtered CTest invocation cannot skip it. See
[ABI policy](abi.md) section 3 for the decoration rule this gate enforces.

## 5. One-click scripts <a id="s5"></a>

Windows:

```powershell
.\scripts\build.ps1 [-Config Debug|Release|Both] [-Arch x86|x64]
                    [-Sanitizer none|asan|ubsan|tsan] [-Jobs N] [-Clean] [-Shared]
                    [-Examples] [-NoTests] [-Bench]
                    [-SourceDir <path>] [-BuildRoot <path>]
.\scripts\test.ps1  [-Config Debug|Release|Both] [-Arch x86|x64]
                    [-Sanitizer none|asan|ubsan|tsan|all] [-Filter <regex>]
                    [-Repeat N] [-Shared] [-Examples] [-NoTests]
                    [-SourceDir <path>] [-BuildRoot <path>]
```

Linux/macOS:

```sh
./scripts/build.sh [--config Debug|Release|Both] [--arch x86|x64]
                   [--compiler gcc|clang] [--sanitizer none|asan|ubsan|tsan]
                   [--cxx-standard 17|20]
                   [--jobs N] [--clean] [--shared]
                   [--examples] [--no-tests] [--bench]
                   [--source DIR] [--build-root DIR]
./scripts/test.sh  [--config Debug|Release|Both] [--arch x86|x64]
                   [--compiler gcc|clang] [--sanitizer none|asan|ubsan|tsan|all]
                   [--cxx-standard 17|20]
                   [--filter REGEX] [--repeat N] [--shared]
                   [--examples] [--no-tests]
                   [--source DIR] [--build-root DIR]
```

Build behavior: `Config Both` builds Debug and Release in separate directories.
`-CxxStandard`/`--cxx-standard` selects the language standard. `17` is the
default and what every other job builds. `20` exists because the library must
also compile under C++20 -- `response<Resp>::operator co_await` needs it -- and
without a build that asks for it, `tests/test_rpc_response_cpp20.cpp` is a no-op
in every configuration (its cases had never run anywhere until this switch was
added). The standard is part of the build directory name (`...-cxx20`), so a
C++20 configure cannot silently reconfigure the C++17 tree.

`-Jobs`/`--jobs` defaults to the processor count. `-Clean`/`--clean` removes
only the selected build directory, never the source or the whole artifact root.
The Windows script runs CMake inside the detected `vcvars` environment when one
is available; the POSIX script selects `g++`/`clang++` explicitly and passes
`-m32` for `--arch x86`.

Test behavior: `test.ps1`/`test.sh` build first (calling the build script), then
run CTest in each build directory and inspect the output for sanitizer reports.
`-Filter`/`--filter` is a CTest regex. `-Repeat`/`--repeat` runs the whole CTest
set N times. `-Sanitizer all` builds and runs ASan, UBSan and TSan in separate
directories; this is a Linux/Clang workflow. On MSVC the Windows scripts reject
`-Sanitizer all` (and `asan`/`ubsan`/`tsan`) with a non-zero exit, because MSVC
implements only `address` and the Windows sanitizer gate is unavailable;
coverage is provided by the Linux CI three-gate job.

Every script writes a timestamped UTF-8 log and exits non-zero on the first
failure summary. PowerShell uses `[System.IO.File]::AppendAllText` with UTF-8
rather than `Tee-Object`, which writes UTF-16 on PowerShell 5.1.

## 6. Build layout and artifacts <a id="s6"></a>

The default artifact root is `<source>/.opencode/tmp/out`. A build directory is
`build/<arch>-<config>[-<sanitizer>]`, for example
`.opencode/tmp/out/build/x64-Debug-asan`. Logs are
`.opencode/tmp/out/logs/build-<arch>-<config>-<sanitizer>-<timestamp>.log` and
`test-...log`. Minidumps go to `.opencode/tmp/out/dumps` during tests.

The library is `crpc.lib`/`crpc.dll` on Windows or `libcrpc.a`/`libcrpc.so` on
Linux, inside the selected build directory. Test executables are
`crpc_test_<area>` and are registered one per source by `tests/CMakeLists.txt`.
Every consumer executable (tests and, when enabled, benchmarks) is written to
the build root, next to the library, through `RUNTIME_OUTPUT_DIRECTORY`; there
is no copy step, so an incremental rebuild of the library alone always leaves
the executable running against the freshly linked `crpc.dll`. Dependency builds
live under `<build>/_deps`. There are no `install()` rules, so
`cmake --install` is not a supported deployment path yet.

## 7. Sanitizers <a id="s7"></a>

The scripts map their names to CMake values:

| Script name | CMake `CRPC_SANITIZER` | Compiler flag |
|---|---|---|
| `asan` | `address` | `-fsanitize=address` / `/fsanitize=address` (MSVC: address only) |
| `ubsan` | `undefined` | `-fsanitize=undefined` (GCC/Clang only; MSVC: no such option) |
| `tsan` | `thread` | `-fsanitize=thread` (GCC/Clang only; MSVC: no such option) |

The mapping above is the Linux/GCC/Clang workflow. MSVC only implements
`/fsanitize=address`; it has no `undefined`/`thread` sanitizer (these are
future-release items). The Windows scripts (`build.ps1`/`test.ps1`)
therefore reject every non-`none` sanitizer explicitly with a non-zero exit,
and `-Sanitizer all` is a Linux/Clang workflow only. Windows has no sanitizer
coverage; that coverage is provided by the Linux CI three-gate job
(`linux-sanitizers` / `test.sh --sanitizer all` in `ci.yml`). Passing
`-DCRPC_SANITIZER=undefined|thread` to CMake directly on MSVC is not a
validated gate: it only produces `D9002` unknown-option warnings promoted by
`/WX` (a fake red), not real sanitizer instrumentation.

On GCC/Clang the build adds `-fno-omit-frame-pointer` and the sanitizer to the
link line. A sanitizer build disables LTO. `test.ps1`/`test.sh` detect
`AddressSanitizer`, `LeakSanitizer`, `UndefinedBehaviorSanitizer` and
`ThreadSanitizer` reports, plus `runtime error:`, and count a hit as a failure
even if the process exited zero.

The intended merge matrix is ASan+LSan (frame parsing, buffers, slot recycling,
close races), UBSan (`-fno-sanitize-recover=all` on Linux), and TSan (multi-shard
concurrency, Linux Clang `-O1 -g`). Sharding itself is implemented: a shard is one
`crpc::runtime` instance with its own thread (`include/crpc/runtime.hpp`), and the
automatic count policy is `server::builder::shards_auto()` /
`rpc::default_shard_count()`, which maps `n` physical cores to
`clamp(n - 1, 1, 32)` shards; it is opt-in and the default remains 1. TSan's
coverage boundary is therefore decided by how each backend holds its threads, not
by the absence of a shard: this is a coverage gap only for the per-shard I/O
ownership the design still describes as unimplemented, not a missing feature. This
matrix is a Linux/GCC/Clang workflow. MSVC implements only `address`;
`ubsan`/`tsan` are future releases. The Windows scripts uniformly reject sanitizer
builds, so Windows has no sanitizer coverage and that coverage is provided by the
Linux CI three-gate job. Use the POSIX script (`test.sh --sanitizer all`) for the
sanitizer gate.

### 7.1 Recorded full ASan+LSan run (2026-11-24) <a id="s7-1"></a>

The whole test suite, not a sample, was built and run under
`CRPC_SANITIZER=address` with leak detection on:

| Item | Result |
|---|---|
| Toolchain | GCC 13.3, `-O1 -g -fno-omit-frame-pointer`, Ubuntu 24.04 (WSL2) |
| Build | 416 targets, 0 failed |
| Run | `ASAN_OPTIONS=detect_leaks=1`, one process per suite, 255 suites |
| AddressSanitizer reports | 0 |
| LeakSanitizer reports | 0 |

A run is counted bad if the process exits non-zero **or** its output contains
`ERROR: AddressSanitizer` / `LeakSanitizer`. The procedure is scripted in
`.opencode/tmp/asan-build-all2.sh` (build) and `.opencode/tmp/asan-ctest-all.sh`
(run); the machine summary it writes is `.opencode/tmp/asan_ctest_summary.txt`.
This is the evidence behind the "no memory leak" claim for the current tree; it
is a point-in-time result for the toolchain above and must be re-run after a
change that touches ownership or teardown.

## 8. Unattended Windows tests <a id="s8"></a>

A Debug build that hits a CRT assertion, invalid parameter, pure virtual call or
access violation can open a modal dialog and hang an unattended run. Three
layers prevent that:

1. `test.ps1` sets `HKCU\Software\Microsoft\Windows\Windows Error Reporting`
   `DontShowUI=1` and `Disabled=1`, and exports `CRPC_TEST_MINIDUMP_DIR` pointing
   at the dump directory.
2. `tests/test_framework.hpp` redirects `_CRT_WARN`/`_CRT_ERROR`/`_CRT_ASSERT`
   to stderr, disables report-fault on abort, installs handlers for invalid
   parameter, pure virtual call and `std::terminate`, sets `SetErrorMode` and
   installs an unhandled-exception filter. The filter prints the exception code,
   address and thread, writes a minidump (`MiniDumpWithDataSegs`,
   `MiniDumpWithHandleData`, `MiniDumpWithThreadInfo`, unloaded modules,
   indirectly referenced memory) and exits non-zero.
3. `test.ps1` gives every CTest entry a 300-second timeout and kills leftover
   `crpc_test_*` processes after each run, so a wedged child cannot poison the
   next iteration. **`test.sh` does not add this per-test timeout or the
   leftover-process cleanup;** CTest's default is used on POSIX.

The guards are Debug-only where they depend on the MSVC CRT. A Release crash is
still expected to fail the process; it simply may not leave a minidump.

## 9. CI reuse <a id="s9"></a>

`.github/workflows/ci.yml` is checked in, and every job is a checkout plus a call to
`scripts/build.*` / `scripts/test.*` with documented flags only -- no build logic is
duplicated outside the scripts, which is what makes the scripts the single source of
truth (requirement 25).

| Job | Matrix |
| --- | --- |
| `linux` | gcc x64 and clang x64, each Debug and Release, static and shared |
| `linux-sanitizers` | `test.sh --sanitizer all` (asan + ubsan + tsan) |
| `linux/gcc/cxx20` | `test.sh --cxx-standard 20`, so the C++20-only code is compiled and its cases actually run |
| `windows` | MSVC x64 and x86, each Debug and Release |
| `windows/shared` | MSVC x64 shared build plus the export gate |
| `windows/examples` | builds and runs `examples/` with `CRPC_BUILD_TESTS=OFF` |
| `windows/bench-compile` | compiles every benchmark, runs none |
| `linux/bench-compile` | same for the POSIX compiler |

Both optimiser settings appear on both platforms because a Release-only defect has
shipped twice, and both Linux compilers appear because clang's `-Werror` diagnostics
are not a superset of MSVC's `/W4`: five clang-only warnings (unused constants, unused
internal declarations) were hiding in code that built clean on Windows.

Not yet in the workflow, and therefore still a local step: MSVC x86, fuzz smoke,
golden bytes and the benchmark report. The local equivalents are
`.\scripts\test.ps1 -Config Both -Arch x64 -Sanitizer none`,
`.\scripts\build.ps1 -Config Debug -Arch x86` and
`./scripts/test.sh --config Debug --arch x64 --sanitizer all --compiler clang`.

A "zero warnings" claim requires the build log to contain no `warning:` line;
the scripts treat a warning as a failure even when the compiler emitted no
error. Rerun the scripts to confirm the current tree; the suite count changes as
subsystems are added, so no fixed number is stated here.

## 10. Troubleshooting <a id="s10"></a>

| Symptom | Cause / action |
|---|---|
| `CRPC_RTTI_DIR does not look like an RTTI checkout` | point it at the checkout root, not `include/` |
| `CRPC_COROCC_DIR does not look like a corocc checkout` | point it at the root containing `include/corocc/coro.h` |
| examples are not built | examples are now available: set `CRPC_BUILD_EXAMPLES=ON`; every `quickstart*.cpp` is built as `crpc_example_<file-stem>` and registered in CTest |
| a sanitizer is requested on MSVC | the Windows scripts reject it explicitly (non-zero exit): MSVC only implements `address`, `ubsan`/`tsan` are future releases, Windows sanitizer coverage is provided by the Linux CI three-gate job; use `test.sh --sanitizer all` |
| `cmake` or `ninja` not found | the scripts search `PATH`, Program Files and the VS bundle; install CMake/Ninja or add them to `PATH` |
| a test hangs on Windows | inspect `.opencode/tmp/out/dumps`, the test log, and the 300 s CTest timeout |

## 11. Verification <a id="s11"></a>

A build is verified when: configure succeeds; every target compiles with zero
warnings and zero errors; `ctest` reports all registered tests passed; the
sanitizer run reports no ASan/LSan/UBSan/TSan diagnostics; and the resulting
library links into the test executables for the requested architecture. Record
the command, build directory, log path and result in the task report rather
than asserting success without output.
