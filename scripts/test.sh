#!/usr/bin/env bash
# test.sh -- one-click test for CRPC (Linux/macOS).
# Location in the final repo: <repo>/scripts/test.sh
#
# Usage:
#   scripts/test.sh [--config Debug|Release|Both] [--arch x86|x64]
#                   [--compiler gcc|clang] [--sanitizer none|asan|ubsan|tsan|all]
#                   [--cxx-standard 17|20]
#                   [--filter REGEX] [--repeat N] [--shared]
#                   [--examples] [--no-tests]
#                   [--source DIR] [--build-root DIR]
#
# --shared builds and tests CRPC_BUILD_SHARED=ON. In that mode the run also
# executes crpc_test_shared_link directly: it is the consumer link gate, and
# running it explicitly keeps a filtered ctest invocation from skipping it.
#
# --examples builds CRPC_BUILD_EXAMPLES=ON and additionally runs the
# `crpc_example_` tests; --no-tests configures with CRPC_BUILD_TESTS=OFF (the
# examples-only shape, where enable_testing() must still run or zero tests are
# registered). Both mirror build.ps1/test.ps1.
#
# Runs CTest per build dir, then each test binary for per-case output.
# Detects sanitizer reports. Non-zero exit on any failure.

set -euo pipefail

CONFIG="Debug"
ARCH="x64"
COMPILER="gcc"
SANITIZER="none"
CXX_STANDARD="17"
FILTER=""
REPEAT=1
SHARED=0
EXAMPLES=0
TESTS=1
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
SOURCE_DIR="$(cd "$SCRIPT_DIR/.." && pwd)"
BUILD_ROOT=""

while [[ $# -gt 0 ]]; do
  case "$1" in
    --config) CONFIG="$2"; shift 2 ;;
    --arch) ARCH="$2"; shift 2 ;;
    --compiler) COMPILER="$2"; shift 2 ;;
    --sanitizer) SANITIZER="$2"; shift 2 ;;
    --cxx-standard) CXX_STANDARD="$2"; shift 2 ;;
    --filter) FILTER="$2"; shift 2 ;;
    --repeat) REPEAT="$2"; shift 2 ;;
    --shared) SHARED=1; shift ;;
    --examples) EXAMPLES=1; shift ;;
    --no-tests) TESTS=0; shift ;;
    --source) SOURCE_DIR="$2"; shift 2 ;;
    --build-root) BUILD_ROOT="$2"; shift 2 ;;
    # Print the leading comment block instead of a hardcoded line range: the
    # range used to be '2,22p' and silently cut the block in half once the
    # header grew. Stopping at the first non-comment line cannot drift.
    -h|--help) sed -n '2,/^[^#]/p' "$0" | sed '$d'; exit 0 ;;
    *) echo "unknown argument: $1" >&2; exit 2 ;;
  esac
done

[[ -z "$BUILD_ROOT" ]] && BUILD_ROOT="$SOURCE_DIR/.opencode/tmp/out"
LOG_DIR="$BUILD_ROOT/logs"
mkdir -p "$LOG_DIR"
# The per-round log is selected inside the `for san` loop so a report from one
# sanitizer cannot leak into the next one's check. Until then (argument and
# toolchain errors) messages go to a single early log.
LOG=""
EARLY_LOG="$LOG_DIR/early-$(date +%Y%m%d-%H%M%S).log"

log() {
  local level="$1"; shift
  local line="[$(date '+%Y-%m-%d %H:%M:%S')] [$level] $*"
  printf '%s\n' "$line" | tee -a "${LOG:-$EARLY_LOG}"
}

CMAKE="$(command -v cmake || true)"
CTEST="$(command -v ctest || true)"
[[ -z "$CMAKE" ]] && { log ERROR "cmake not found"; exit 2; }
[[ -z "$CTEST" ]] && { log ERROR "ctest not found"; exit 2; }

# `--no-tests=<action>` only exists in ctest >= 3.26, but CMakeLists.txt (and the
# documented requirement) still accepts 3.16. Probe instead of raising the floor.
# On an older ctest the flag is refused by ctest itself; below we refuse even
# earlier, because the guarantee this gate exists for ("a run that selected
# nothing is a failure") cannot be expressed on that ctest. Dropping the flag
# silently would let a build root with zero tests (or a filter matching
# nothing) exit 0 and look green -- the exact false green to avoid.
CTEST_VERSION_TEXT="$("$CTEST" --version 2>/dev/null || true)"
CTEST_MAJOR=0
CTEST_MINOR=0
if [[ "$CTEST_VERSION_TEXT" =~ ([0-9]+)\.([0-9]+) ]]; then
  CTEST_MAJOR="${BASH_REMATCH[1]}"
  CTEST_MINOR="${BASH_REMATCH[2]}"
fi
CTEST_NO_TESTS=0
if (( CTEST_MAJOR > 3 || (CTEST_MAJOR == 3 && CTEST_MINOR >= 26) )); then
  CTEST_NO_TESTS=1
else
  log ERROR "ctest $CTEST_MAJOR.$CTEST_MINOR has no --no-tests=<action>; a build with zero tests would exit 0 and pass the gate without running anything, which is the blind spot this gate exists to close. Refusing to run rather than silently drop the guarantee."
  exit 2
fi

BUILD_SH="$SCRIPT_DIR/build.sh"
FAILURES=0

case "$SANITIZER" in
  all) SAN_LIST=(asan ubsan tsan) ;;
  none|asan|ubsan|tsan) SAN_LIST=("$SANITIZER") ;;
  *) log ERROR "bad sanitizer: $SANITIZER"; exit 2 ;;
esac

case "$CONFIG" in
  Both) CFG_LIST=(Debug Release) ;;
  *) CFG_LIST=("$CONFIG") ;;
esac

SHARED_ARG=()
[[ $SHARED -eq 1 ]] && SHARED_ARG=(--shared)
# build.ps1 gained -Examples/-NoTests for the CI jobs that guard examples/ and
# bench/ from rotting; this script forwards the same two so the Linux path can
# reproduce those jobs. See build.sh for why TESTS=OFF exists at all.
EXTRA_ARGS=()
[[ $EXAMPLES -eq 1 ]] && EXTRA_ARGS+=(--examples)
[[ $TESTS -eq 0 ]] && EXTRA_ARGS+=(--no-tests)

for san in "${SAN_LIST[@]}"; do
  # One log per sanitizer round. The sanitizer check below greps a log, and a
  # shared file made an early round's report fail every later 100%-clean round.
  LOG="$LOG_DIR/test-$ARCH-$CONFIG-$san-$(date +%Y%m%d-%H%M%S).log"
  for cfg in "${CFG_LIST[@]}"; do
    log INFO "=== build $ARCH/$cfg/$san shared=$SHARED ==="
    # Invoke through bash rather than relying on the executable bit. Git stores the
    # mode per file, and a checkout that lost the bit -- a Windows working tree, an
    # archive export, a zip download -- would otherwise fail here with
    # "Permission denied" while the build itself is fine. CI calls this script as
    # `bash scripts/test.sh`, so the interpreter is already known to exist.
    if ! bash "$BUILD_SH" --config "$cfg" --arch "$ARCH" --compiler "$COMPILER" \
         --sanitizer "$san" --cxx-standard "$CXX_STANDARD" \
         --source "$SOURCE_DIR" --build-root "$BUILD_ROOT" \
         "${SHARED_ARG[@]}" "${EXTRA_ARGS[@]}"; then
      log ERROR "build failed $ARCH/$cfg/$san"
      FAILURES=$((FAILURES + 1))
      continue
    fi

    suffix=""
    [[ "$san" != "none" ]] && suffix="-$san"
    [[ $SHARED -eq 1 ]] && suffix="$suffix-shared"
    [[ "$CXX_STANDARD" != "17" ]] && suffix="$suffix-cxx$CXX_STANDARD"
    BUILD_DIR="$BUILD_ROOT/build/$ARCH-$cfg$suffix"

    for ((r = 1; r <= REPEAT; ++r)); do
      log INFO "--- ctest $ARCH/$cfg/$san run $r/$REPEAT ---"
      CTEST_ARGS=(--test-dir "$BUILD_DIR" --output-on-failure)
      [[ $CTEST_NO_TESTS -eq 1 ]] && CTEST_ARGS+=(--no-tests=error)
      [[ -n "$FILTER" ]] && CTEST_ARGS+=(-R "$FILTER")
      # ctest < 3.26 has no --no-tests=<action>, so a build with zero tests would
      # exit 0 and pass the gate without running anything. test.sh exits 2 before
      # building in that case; this is the belt-and-braces if the guard above is
      # ever bypassed. A filtered run on 3.26+ is still enforced by
      # --no-tests=error (the filter changes which tests run, not whether any do).
      if [[ $CTEST_NO_TESTS -eq 0 ]]; then
        log ERROR "refusing to run: ctest < 3.26 has no --no-tests=<action>, so a zero-test run would exit 0 and look green (the exact false green this gate exists to close)"
        FAILURES=$((FAILURES + 1))
        continue
      fi
      # A test may deliberately request an impossible allocation to prove the
      # failure is reported as an error instead of crashing
      # (fs_buffer_reserve_failure_is_an_error asks for SIZE_MAX/2). ASan
      # aborts such a request by default, before the code under test can
      # observe a null return, so allow the allocator to return null.
      case "$san" in
        asan|all) export ASAN_OPTIONS="${ASAN_OPTIONS:-}:allocator_may_return_null=1" ;;
      esac
      # The same impossible-allocation test runs under TSan, where the
      # option that turns the abort into a null return lives on
      # TSAN_OPTIONS.
      case "$san" in
        tsan|all) export TSAN_OPTIONS="${TSAN_OPTIONS:-}:allocator_may_return_null=1" ;;
      esac
      # TSan dies (exit 66) when a multithreaded parent forks and the child
      # starts threads, before any test logic runs (test_registry_cross_process
      # forks then run_client spawns the epoll loop thread). The report is a
      # toolchain limitation, not a code defect, so allow it and let the test's
      # own assertions decide. Appended last: TSan resolves repeated options
      # last-wins, so this overrides a pre-set die_after_fork=1.
      case "$san" in
        tsan|all) export TSAN_OPTIONS="${TSAN_OPTIONS:-}:die_after_fork=0" ;;
      esac
      # Also keep this run's output in its own file: the log above is per
      # sanitizer, and with --config Both or --repeat N a second round would
      # otherwise inherit the first round's report. The sanitizer check reads
      # only this file.
      ROUND_LOG="$LOG_DIR/round-$ARCH-$CONFIG-$san-run$r-$(date +%Y%m%d-%H%M%S).log"
      if ! "$CTEST" "${CTEST_ARGS[@]}" 2>&1 | tee -a "$LOG" "$ROUND_LOG"; then
        log ERROR "ctest failed $ARCH/$cfg/$san run $r"
        FAILURES=$((FAILURES + 1))
      fi
      # The shared-build consumer gate is part of the ctest set, but a
      # --filter run can exclude it. Run it unconditionally in shared mode so
      # a filtered invocation cannot skip the export check.
      #
      # Every executable is written to the build root (see
      # tests/CMakeLists.txt), beside crpc.so/crpc.dll, so the probe is there.
      if [[ $SHARED -eq 1 ]]; then
        PROBE="$BUILD_DIR/crpc_test_shared_link"
        if [[ ! -x "$PROBE" ]]; then
          log ERROR "shared link gate missing: $PROBE"
          FAILURES=$((FAILURES + 1))
        elif ! ( cd "$BUILD_DIR" && "$PROBE" ) 2>&1 | tee -a "$LOG"; then
          log ERROR "shared link gate FAILED"
          FAILURES=$((FAILURES + 1))
        else
          log INFO "shared link gate OK"
        fi

        # The probe proves only that the symbols it names are exported. A new
        # public class with a forgotten CRPC_API builds cleanly, exports
        # nothing and passes every suite, so the headers are also compared
        # against the export table. See scripts/export_gate.py.
        GATE="$SOURCE_DIR/scripts/export_gate.py"
        if [[ ! -f "$GATE" ]]; then
          log ERROR "export gate missing: $GATE"
          FAILURES=$((FAILURES + 1))
        elif command -v python3 >/dev/null 2>&1; then
          if ! python3 "$GATE" --root "$SOURCE_DIR" --build-dir "$BUILD_DIR" 2>&1 | tee -a "$LOG"; then
            log ERROR "export gate FAILED"
            FAILURES=$((FAILURES + 1))
          else
            log INFO "export gate OK"
          fi
        else
          log WARN "export gate skipped: python3 not on PATH"
        fi

        # The gate is only as good as its parser, and every historical
        # blindness bug in that parser made it print OK. Pin the parser's three
        # real shapes (ILT suffix, annotation suffix, a name wrapped across two
        # lines) so a regression in `read_exports` fails here rather than
        # silently disabling the export check.
        #
        # Interpreter lookup is deliberately lenient: `python` on Windows,
        # `python3` on Linux/macOS. A missing interpreter skips the self-test
        # with a WARN, never a failure -- the same policy the gate itself uses,
        # so one missing interpreter cannot make two checks fail differently.
        SELFTEST="$SOURCE_DIR/scripts/export_gate_selftest.py"
        SELFTEST_PY=""
        if command -v python3 >/dev/null 2>&1; then
          SELFTEST_PY="python3"
        elif command -v python >/dev/null 2>&1; then
          SELFTEST_PY="python"
        fi
        if [[ ! -f "$SELFTEST" ]]; then
          log ERROR "export gate selftest missing: $SELFTEST"
          FAILURES=$((FAILURES + 1))
        elif [[ -n "$SELFTEST_PY" ]]; then
          if ! "$SELFTEST_PY" "$SELFTEST" 2>&1 | tee -a "$LOG"; then
            log ERROR "export gate selftest FAILED"
            FAILURES=$((FAILURES + 1))
          else
            log INFO "export gate selftest OK"
          fi
        else
          log WARN "export gate selftest skipped: no python interpreter on PATH"
        fi
      fi
      if grep -qE 'ERROR: (AddressSanitizer|LeakSanitizer|UndefinedBehaviorSanitizer|ThreadSanitizer)|runtime error:|SUMMARY: (AddressSanitizer|ThreadSanitizer|LeakSanitizer)' "$ROUND_LOG"; then
        log ERROR "sanitizer report detected"
        FAILURES=$((FAILURES + 1))
      fi
    done
  done
done

log INFO "done: failures=$FAILURES log=$LOG"
[[ $FAILURES -gt 0 ]] && exit 1
exit 0


