// CRPC -- test harness.
//
// Two things here are not about testing as such but about what happens when a
// test fails badly:
//
//   1. On MSVC Debug, a CRT assertion, an invalid-parameter report or an
//      abort() normally opens a modal "Debug Error!" dialog. In an unattended
//      run that dialog blocks the desktop and the test never returns, so CI
//      hangs instead of failing. Every report mode is redirected to stderr and
//      abort() is turned into a message plus a non-zero exit code. This is the
//      same treatment the corocc harness uses, for the same reason.
//
//   2. A crash (access violation, stack overflow, pure virtual call) is written
//      to a minidump next to the test log, with the crashing thread and the
//      fault address. Without a dump a Windows crash leaves nothing behind but
//      an exit code; with one, the failure is diagnosable after the fact.
//
// The dialog suppression (1) is a CRT/Win32 concern and is installed in both
// Debug and Release: a Release test run that faults must never block the
// desktop behind a Windows Error Reporting dialog. For faults the SEH layer can
// see -- access violation, stack overflow, pure virtual call, std::terminate,
// abort(), invalid CRT parameter -- the filter prints a "CRASH:" line to stderr
// and the process exits non-zero. Fail-fast faults (/GS stack-cookie checks,
// heap corruption, _invoke_watson, exit 0xC0000409 / 0xC0000374) bypass the
// unhandled-exception filter: those still exit non-zero and still do not show a
// dialog (SetErrorMode covers that), but they produce no "CRASH:" line and no
// minidump. The minidump capture (2) runs on every MSVC configuration: the
// build emits a PDB for Release too, so the dump symbolises, and dbghelp is
// linked into the test binaries unconditionally.
#ifndef CRPC_TEST_FRAMEWORK_HPP
#define CRPC_TEST_FRAMEWORK_HPP

#include <chrono>
#include <cstdio>
#include <atomic>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <sstream>
#include <string>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>

// --- Early CRT silencing and crash capture ----------------------------------

#if defined(_MSC_VER)

#include <process.h>
#include <signal.h>

// NOMINMAX is mandatory: <windows.h> otherwise defines min/max as macros and
// every std::min/std::max in a translation unit that includes this header
// fails to compile. WIN32_LEAN_AND_MEAN keeps the header light.
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

// The CRT report redirection is debug-only: the _CrtSetReport* calls are
// no-ops on the release CRT. The minidump writer is NOT debug-only -- a
// Release crash in CI is exactly the case that needs a stack, and the build
// now emits a PDB for Release so the dump symbolises. dbghelp is linked
// unconditionally on MSVC for that reason.
#if defined(_DEBUG)
#include <crtdbg.h>
#endif
#if defined(_MSC_VER)
#include <dbghelp.h>
#pragma comment(lib, "dbghelp.lib")
#endif

namespace crpc_test {
namespace detail {

#if defined(_MSC_VER)
inline char* dump_path_storage() {
    static char path[MAX_PATH] = {0};
    return path;
}

// Writes a minidump for `info`. Called from the unhandled-exception filter,
// where almost nothing is safe: no allocation, no C++ objects, no CRT calls
// that can take a lock the crashing thread already holds. CreateFileA,
// MiniDumpWriteDump and CloseHandle are the documented-safe subset.
inline void write_minidump(EXCEPTION_POINTERS* info) {
    char* path = dump_path_storage();
    if (path[0] == '\0') {
        return;
    }
    HANDLE file = CreateFileA(path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        return;
    }
    MINIDUMP_EXCEPTION_INFORMATION exception_info = {};
    exception_info.ThreadId = GetCurrentThreadId();
    exception_info.ExceptionPointers = info;
    exception_info.ClientPointers = FALSE;

    const MINIDUMP_TYPE type = static_cast<MINIDUMP_TYPE>(
        MiniDumpWithDataSegs | MiniDumpWithHandleData | MiniDumpWithThreadInfo |
        MiniDumpWithUnloadedModules | MiniDumpWithIndirectlyReferencedMemory);

    (void)MiniDumpWriteDump(GetCurrentProcess(), GetCurrentProcessId(), file, type,
                            &exception_info, nullptr, nullptr);
    (void)CloseHandle(file);
}
#endif // _MSC_VER

inline LONG WINAPI unhandled_exception_filter(EXCEPTION_POINTERS* info) {
    const DWORD code = info != nullptr && info->ExceptionRecord != nullptr
                           ? info->ExceptionRecord->ExceptionCode
                           : 0;
    void* address = info != nullptr && info->ExceptionRecord != nullptr
                        ? info->ExceptionRecord->ExceptionAddress
                        : nullptr;

    std::fprintf(stderr,
                 "CRASH: unhandled exception 0x%08lX at %p (thread %lu)\n",
                 static_cast<unsigned long>(code), address,
                 static_cast<unsigned long>(GetCurrentThreadId()));
    std::fflush(stderr);

#if defined(_MSC_VER)
    write_minidump(info);
    if (dump_path_storage()[0] != '\0') {
        std::fprintf(stderr, "CRASH: minidump written to %s\n", dump_path_storage());
        std::fflush(stderr);
    }
#endif
    // EXCEPTION_EXECUTE_HANDLER would swallow the crash; the process must still
    // terminate with a failure code so the caller sees a non-zero exit.
    return EXCEPTION_EXECUTE_HANDLER;
}

inline void on_abort(int sig) {
    (void)sig;
    std::fputs("CRPC-TEST: SIGABRT (abort() called)\n", stderr);
    std::fflush(stderr);
    // Returning re-enters abort()'s message path; leave the process instead.
    _exit(3);
}

// Invalid parameters (e.g. a bad format string, a null buffer passed to the CRT)
// raise a report that opens the same modal dialog as an assertion. The handler
// prints and exits; it must not return, because returning lets the CRT continue
// with an invalid argument.
inline void on_invalid_parameter(const wchar_t* expression,
                                 const wchar_t* function,
                                 const wchar_t* file,
                                 unsigned int line,
                                 uintptr_t reserved) {
    (void)reserved;
    std::fputs("CRPC-TEST: invalid parameter", stderr);
    if (function != nullptr) {
        std::fprintf(stderr, " in %ls", function);
    }
    if (file != nullptr) {
        std::fprintf(stderr, " at %ls:%u", file, line);
    }
    if (expression != nullptr) {
        std::fprintf(stderr, " [%ls]", expression);
    }
    std::fputs("\n", stderr);
    std::fflush(stderr);
    _exit(4);
}

// A pure virtual call or a failed std::terminate would also show a dialog in
// some configurations. Route both to stderr and a non-zero exit.
inline void on_purecall() {
    std::fputs("CRPC-TEST: pure virtual function call\n", stderr);
    std::fflush(stderr);
    _exit(5);
}

inline void on_terminate() {
    std::fputs("CRPC-TEST: std::terminate called\n", stderr);
    std::fflush(stderr);
    _exit(6);
}

inline int quiet_crt() {
#if defined(_DEBUG)
    (void)_CrtSetReportMode(_CRT_WARN, _CRTDBG_MODE_FILE);
    (void)_CrtSetReportFile(_CRT_WARN, _CRTDBG_FILE_STDERR);
    (void)_CrtSetReportMode(_CRT_ERROR, _CRTDBG_MODE_FILE);
    (void)_CrtSetReportFile(_CRT_ERROR, _CRTDBG_FILE_STDERR);
    (void)_CrtSetReportMode(_CRT_ASSERT, _CRTDBG_MODE_FILE);
    (void)_CrtSetReportFile(_CRT_ASSERT, _CRTDBG_FILE_STDERR);
#endif
    // Suppress the abort message and never call report-fault (the dialog). The
    // SIGABRT handler below is what actually runs on abort().
    (void)_set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
    (void)signal(SIGABRT, on_abort);
    (void)_set_invalid_parameter_handler(&on_invalid_parameter);
    (void)_set_purecall_handler(&on_purecall);
    (void)std::set_terminate(&on_terminate);
    (void)SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX |
                       SEM_NOOPENFILEERRORBOX);
    (void)SetUnhandledExceptionFilter(&unhandled_exception_filter);
    return 0;
}

// The guards are installed from main, not from a CRT initializer.
//
// An earlier version put a constructor pointer in .CRT$XCU so the guards were
// active before any other static initializer. That is a well-known MSVC trick,
// but it has a side effect that cost real debugging time: declaring the section
// `read` makes the compiler skip dynamic initialization for later `static
// inline` members in the same translation unit. RTTI's reflected field tables
// are exactly such members, so a test translation unit that included this
// header silently got empty field tables. Installing the guards at the top of
// main is equivalent for a test binary -- no test *case* runs before main -- and
// has no effect on other static data.
//
// A test binary that does not use CRPC_TEST_MAIN must call
// crpc_test::install_crash_guards() itself.
//
// KNOWN BOUNDARY -- guards do not cover static initialization. Because the
// guards are installed as the first statement of main, a crash in a global or
// static object's constructor (which runs before main) still reaches Windows
// with no guard installed, and can raise the Error Reporting dialog. This is
// true in Debug and Release alike and is not a regression of the Release fix:
// it is inherent to installing at main. Closing it needs an initializer in
// .CRT$XCU, which the paragraph above explains breaks RTTI's static field
// tables in every translation unit that includes this header, so it must not
// be done blindly. Do not read "install_crash_guards() ran" as "every crash is
// caught": it only covers main and everything reached from it.
//
// KNOWN BOUNDARY -- fail-fast faults bypass the filter. __fastfail and
// _invoke_watson (/GS stack-cookie failure, heap corruption, a report-fault
// abort) terminate through a path that never reaches
// SetUnhandledExceptionFilter, so unhandled_exception_filter does not run: no
// "CRASH:" line, no minidump, only the exit code (0xC0000409, 0xC0000374). The
// dialog is still suppressed because SetErrorMode does that, not the filter.
// Seeing a 0xC0000409 with an empty stderr is therefore this boundary, not a
// failed guard.

} // namespace detail

// Installs the CRT report redirection, the abort/invalid-parameter/purecall/
// terminate handlers, and the minidump writer. Idempotent.
inline void install_crash_guards() {
    (void)detail::quiet_crt();
}

} // namespace crpc_test

#define CRPC_TEST_EARLY() ((void)::crpc_test::install_crash_guards())

#else

#define CRPC_TEST_EARLY() ((void)0)

#endif

namespace crpc_test {

// Sets where a minidump is written. On MSVC this must be called before the
// first failing assertion to be useful; it is safe to call later for crashes.
// On other platforms it only records the path for the report.
inline void set_minidump_path(const char* path) {
#if defined(_MSC_VER)
    if (path == nullptr) {
        return;
    }
    char* storage = detail::dump_path_storage();
    const std::size_t limit = sizeof(char) * MAX_PATH;
    std::size_t i = 0;
    for (; path[i] != '\0' && i + 1 < limit; ++i) {
        storage[i] = path[i];
    }
    storage[i] = '\0';
#else
    (void)path;
#endif
}

// Returns the dump path last stored by set_minidump_path, or an empty string
// when none was set or the platform has no dump writer. Exists so a test can
// assert the setter is actually compiled in for the configuration under test:
// a Release build that silently stubbed the setter would otherwise look
// identical to a working one until a real crash produced no dump.
inline const char* minidump_path() {
#if defined(_MSC_VER)
    return detail::dump_path_storage();
#else
    return "";
#endif
}

struct case_entry {
    const char* name;
    void (*fn)();
};

inline std::vector<case_entry>& registry() {
    static std::vector<case_entry> entries;
    return entries;
}

// Atomic: a case may assert from a worker thread it started, so these
// counters are incremented concurrently. ThreadSanitizer reports the plain
// `int` version as a data race on every multithreaded case.
inline std::atomic<int>& failure_count() {
    static std::atomic<int> count{0};
    return count;
}

inline std::atomic<int>& check_count() {
    static std::atomic<int> count{0};
    return count;
}

inline const char*& current_case() {
    static const char* name = "<none>";
    return name;
}

inline int& skip_count() {
    static int count = 0;
    return count;
}

// Thrown by skip(). It deliberately does not derive from std::exception so the
// generic "uncaught exception" handler in run_all() cannot turn a skip into a
// failure.
struct skipped_case {};

// Marks the current case as skipped: prints one visible SKIP line containing the
// reason, then unwinds to run_all(), which counts the case as passed (exit code
// is unaffected) and includes it in the skipped total.
[[noreturn]] inline void skip(const char* reason) {
    ++skip_count();
    std::printf("SKIP %s: %s\n", current_case(),
                reason != nullptr ? reason : "no reason given");
    std::fflush(stdout);
    throw skipped_case{};
}

struct registrar {
    registrar(const char* name, void (*fn)()) { registry().push_back({name, fn}); }
};

inline void report_failure(const char* file, int line, const char* expression,
                           const std::string& detail) {
    ++failure_count();
    std::fprintf(stderr, "FAIL %s:%d\n  case: %s\n  expr: %s\n  %s\n", file, line,
                 current_case(), expression, detail.c_str());
    std::fflush(stderr);
}

// Does `os << value` compile for T? Several test files provide stream
// operators for their enum classes (to_string-based) in the enums' own
// namespaces so argument-dependent lookup finds them here; the detection
// prefers those whenever they exist and never competes with them.
template <typename T, typename = void>
struct stream_insertable : std::false_type {};

template <typename T>
struct stream_insertable<T, std::void_t<decltype(std::declval<std::ostream&>()
                                                 << std::declval<const T&>())>>
    : std::true_type {};

// Renders one side of a failed comparison. GCC resolves unqualified names in
// templates strictly at the definition point plus ADL, so an enum with no ADL
// stream operator (the ws/* enums live in a nested namespace their printers do
// not match) must fall back to the underlying integer instead of failing to
// compile the whole test.
template <typename A>
void render_check_value(std::ostream& out, const A& value) {
    if constexpr (stream_insertable<A>::value) {
        out << value;
    } else if constexpr (std::is_enum<A>::value) {
        out << static_cast<std::underlying_type_t<A>>(value);
    } else {
        out << "<unprintable value>";
    }
}

// Heterogeneous integral comparisons (a size_t against a literal int, say) are
// exactly the comparison `a == b` would perform -- usual arithmetic conversions
// match std::common_type -- but spelled out with explicit casts so GCC's
// -Wsign-compare does not fire on legitimate test expressions.
template <typename A, typename B>
bool equal_renderable(const A& a, const B& b) {
    if constexpr (std::is_integral<A>::value && std::is_integral<B>::value) {
        using common = std::common_type_t<A, B>;
        return static_cast<common>(a) == static_cast<common>(b);
    } else {
        return a == b;
    }
}

template <typename A, typename B>
void check_equal(const char* file, int line, const char* expression, const A& expected,
                 const B& actual) {
    ++check_count();
    if (!equal_renderable(expected, actual)) {
        std::ostringstream out;
        out << "expected: ";
        render_check_value(out, expected);
        out << "\n  actual:   ";
        render_check_value(out, actual);
        report_failure(file, line, expression, out.str());
    }
}

// Returns the observed value so CRPC_REQUIRE can abort a case on a failed
// precondition. Plain CRPC_CHECK ignores the result.
inline bool check_true(const char* file, int line, const char* expression, bool value) {
    ++check_count();
    if (!value) {
        report_failure(file, line, expression, "expected: true\n  actual:   false");
    }
    return value;
}

inline void check_false(const char* file, int line, const char* expression, bool value) {
    ++check_count();
    if (value) {
        report_failure(file, line, expression, "expected: false\n  actual:   true");
    }
}

// Waits until `pred` is true or `timeout_ms` elapses.
//
// A plain "sleep 1 ms then poll" loop is wrong on Windows: the default timer
// resolution is ~15.6 ms, so sleep_for(1ms) actually sleeps ~15.6 ms. A test
// that waits for 10,000 sequential completions then takes 156 seconds instead
// of a few hundred milliseconds, which looks exactly like a hang and hides
// real stalls. Spin with yield() first (completions arrive in microseconds),
// and only fall back to sleeping once the wait is clearly long.
template <class Pred>
inline bool wait_for(Pred pred, int timeout_ms) {
    const auto deadline =
        std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout_ms);
    unsigned spins = 0;
    for (;;) {
        if (pred()) {
            return true;
        }
        if (std::chrono::steady_clock::now() >= deadline) {
            return false;
        }
        if (spins < 2000) {
            ++spins;
            std::this_thread::yield();
        } else {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    }
}

inline int run_all(int argc, char** argv) {
    const char* filter = argc > 1 ? argv[1] : nullptr;

    // A dump path is derived from the environment so the runner controls where
    // artefacts land; the harness does not invent a location. Without the
    // variable, crashes still print to stderr but no dump is written.
#if defined(_MSC_VER)
    // _dupenv_s rather than getenv: MSVC deprecates getenv and the build treats
    // warnings as errors. The buffer is freed immediately after copying.
    char* dir = nullptr;
    std::size_t dir_size = 0;
    if (_dupenv_s(&dir, &dir_size, "CRPC_TEST_MINIDUMP_DIR") == 0 && dir != nullptr) {
        char path[MAX_PATH] = {0};
        const char* name = argc > 0 && argv[0] != nullptr ? argv[0] : "crpc_test";
        const char* base = name;
        for (const char* p = name; *p != '\0'; ++p) {
            if (*p == '\\' || *p == '/') {
                base = p + 1;
            }
        }
        std::snprintf(path, sizeof(path), "%s\\%s.dmp", dir, base);
        set_minidump_path(path);
        std::free(dir);
    }
#endif

    int ran = 0;
    for (const case_entry& entry : registry()) {
        if (filter != nullptr &&
            std::string(entry.name).find(filter) == std::string::npos) {
            continue;
        }
        current_case() = entry.name;
        const int before = failure_count();
        try {
            entry.fn();
        } catch (const skipped_case&) {
            // skip() already reported the case; it is not a failure.
        } catch (const std::exception& ex) {
            report_failure(entry.name, 0, "uncaught exception", ex.what());
        } catch (...) {
            report_failure(entry.name, 0, "uncaught exception", "unknown exception type");
        }
        ++ran;
        // A skipped case counts as passed; skip() already printed the visible
        // "SKIP <case>: <reason>" line, so the per-case stream stays uniform.
        //
        // The flush is deliberate and load-bearing for diagnosis: a test process
        // killed by an external timeout (ctest TIMEOUT sends a hard kill) never
        // reaches the summary printf below, and stdout is block-buffered when it
        // is a redirected file. Without this flush the log ends with the *previous*
        // case and the case that actually hung is invisible -- which is exactly
        // how a 120 s docs_lint timeout stayed unattributed. One line per case is
        // cheap; the alternative is guessing.
        std::printf("%s %s\n", failure_count().load() == before ? "PASS" : "FAIL",
                    entry.name);
        std::fflush(stdout);
    }
    // std::atomic<int> is not copyable, so it cannot be passed through a
    // variadic printf; load each counter once.
    std::printf("\n%d case(s), %d check(s), %d failure(s), %d skipped\n", ran,
                check_count().load(), failure_count().load(), skip_count());
    std::fflush(stdout);
    return failure_count().load() == 0 ? 0 : 1;
}

} // namespace crpc_test

#define CRPC_TEST(name)                                                        \
    static void crpc_test_##name();                                            \
    static ::crpc_test::registrar crpc_test_registrar_##name(#name,            \
                                                             &crpc_test_##name); \
    static void crpc_test_##name()

#define CRPC_CHECK(expr) ::crpc_test::check_true(__FILE__, __LINE__, #expr, (expr))
// Aborts the current case after recording the failure. Use it for a precondition
// whose violation would make the rest of the case dereference a null pointer or
// otherwise crash: a second crash destroys the first failure's evidence (the
// process dies before the runner can print which assertion failed), and under a
// sanitizer it turns a clean assertion failure into an unreadable report.
#define CRPC_REQUIRE(expr)                                                     \
    do {                                                                      \
        if (!::crpc_test::check_true(__FILE__, __LINE__, #expr, (expr))) {     \
            return;                                                           \
        }                                                                     \
    } while (false)
#define CRPC_CHECK_FALSE(expr) ::crpc_test::check_false(__FILE__, __LINE__, #expr, (expr))
#define CRPC_CHECK_EQ(expected, actual)                                        \
    ::crpc_test::check_equal(__FILE__, __LINE__, #actual, (expected), (actual))

#define CRPC_TEST_MAIN()                                                       \
    int main(int argc, char** argv) {                                          \
        CRPC_TEST_EARLY();                                                     \
        return ::crpc_test::run_all(argc, argv);                               \
    }

#endif // CRPC_TEST_FRAMEWORK_HPP




