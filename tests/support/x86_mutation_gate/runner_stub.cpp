// CRPC -- x86 mutation gate contract stub.
//
// Used only by tests/support/x86_mutation_gate/contract_tests.ps1. The gate
// runner under test must launch this executable only after validating the
// manifest and artifacts. The stub records an unambiguous launch marker next to
// its own image and on stdout, so the harness can distinguish:
//
//   * gate rejected before launch  -> no marker file, nonzero runner exit
//   * gate launched the stub       -> marker file present, stub exit propagated
//
// The marker is written next to the executable rather than only to stdout
// because a gate is free to redirect the child's stdout somewhere the harness
// cannot predict. It is also independent of environment inheritance.
//
// AGENTS.md requires every executable run in an automated flow to redirect CRT
// reports, suppress OS error dialogs and capture structured exceptions. That is
// done by crpc::test::install_crash_guards() plus crpc::test::run_guarded().
//
// Options:
//   --exit <n>   exit with <n> after recording the marker
//   --fault      dereference null after recording the marker (SEH probe)
//   --no-marker  record STUB_EXECUTED=False (negative control for the harness)
//
// Environment:
//   CRPC_STUB_EXIT          overrides the exit code (decimal)
//   CRPC_STUB_MARKER_FILE   explicit marker path (default: <exedir>\stub-launch-marker.txt)
#include "../../support/seh_guard.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>

#include <windows.h>

namespace {

const char* const kMarkerName = "stub-launch-marker.txt";

std::string env_value(const char* name) {
    char buffer[512] = {0};
    const DWORD len = ::GetEnvironmentVariableA(name, buffer, sizeof(buffer));
    if (len == 0 || len >= sizeof(buffer)) {
        return std::string();
    }
    return std::string(buffer, len);
}

int parse_exit_code(int argc, char** argv, int fallback) {
    int code = fallback;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--exit") == 0 && (i + 1) < argc) {
            code = std::atoi(argv[i + 1]);
            ++i;
        }
    }
    const std::string env = env_value("CRPC_STUB_EXIT");
    if (!env.empty()) {
        code = std::atoi(env.c_str());
    }
    return code;
}

bool has_flag(int argc, char** argv, const char* flag) {
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], flag) == 0) {
            return true;
        }
    }
    return false;
}

std::string marker_path() {
    const std::string env = env_value("CRPC_STUB_MARKER_FILE");
    if (!env.empty()) {
        return env;
    }
    char image[MAX_PATH] = {0};
    const DWORD len = ::GetModuleFileNameA(nullptr, image, MAX_PATH);
    std::string directory;
    if (len > 0 && len < MAX_PATH) {
        std::string full(image, len);
        const std::string::size_type slash = full.find_last_of("\\/");
        if (slash != std::string::npos) {
            directory = full.substr(0, slash);
        }
    }
    if (directory.empty()) {
        return std::string(kMarkerName);
    }
    return directory + "\\" + kMarkerName;
}

void record(bool marker, bool finished, int code) {
    std::printf("STUB_EXECUTED=%s\n", marker ? "True" : "False");
    std::printf("STUB_FINISHED=%s\n", finished ? "True" : "False");
    std::printf("STUB_EXIT=%d\n", code);
    std::printf("STUB_PID=%lu\n", static_cast<unsigned long>(::GetCurrentProcessId()));
    std::fflush(stdout);

    const std::string path = marker_path();
    std::ofstream out(path.c_str(), std::ios::out | std::ios::trunc | std::ios::binary);
    if (out) {
        out << "STUB_EXECUTED=" << (marker ? "True" : "False") << "\n";
        out << "STUB_FINISHED=" << (finished ? "True" : "False") << "\n";
        out << "STUB_EXIT=" << code << "\n";
        out << "STUB_PID=" << static_cast<unsigned long>(::GetCurrentProcessId()) << "\n";
        out.flush();
    }
}

int body(int argc, char** argv) {
    const bool fault = has_flag(argc, argv, "--fault");
    const bool marker = !has_flag(argc, argv, "--no-marker");
    const int code = parse_exit_code(argc, argv, 0);

    if (fault) {
        record(marker, false, 0);
        int* poison = reinterpret_cast<int*>(0);
        *poison = 42;
        std::fputs("STUB_FAULT_NOT_RAISED\n", stdout);
        std::fflush(stdout);
        return 91;
    }

    record(marker, true, code);
    return code;
}

} // namespace

int main(int argc, char** argv) {
    crpc::test::install_crash_guards();
    return crpc::test::run_guarded([argc, argv]() -> int { return body(argc, argv); });
}
