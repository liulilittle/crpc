// CRPC -- x86 mutation gate guarded stub (product side).
//
// The gate runner (scripts/ci/run_x86_mutation.ps1) starts this executable only
// after the manifest and every artifact have been validated. It exists so the
// contract suites can observe an unambiguous launch:
//
//   * marker on stdout  : "STUB_EXECUTED=True"            (audit A observation)
//   * marker in a file  : $env:CRPC_X86_STUB_MARKER       (audit B observation)
//
// Both channels are always written when their target exists; D2 requires both.
// Exit code is $env:CRPC_X86_STUB_EXIT (decimal), default 0, so the runner's
// exit-code propagation can be asserted.
//
// AGENTS.md: every executable driven by automation must suppress modal CRT/OS
// dialogs and capture structured exceptions. That is install_crash_guards() +
// run_guarded() from tests/support/seh_guard.hpp.
#include "../../support/seh_guard.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace {

std::string env_value(const char* name) {
    char* raw = nullptr;
    size_t len = 0;
    if (_dupenv_s(&raw, &len, name) != 0 || raw == nullptr) {
        std::free(raw);
        return std::string();
    }
    std::string value(raw);
    std::free(raw);
    return value;
}

int env_int(const char* name, int fallback) {
    const std::string text = env_value(name);
    if (text.empty()) {
        return fallback;
    }
    return std::atoi(text.c_str());
}

void write_marker_file() {
    const std::string path = env_value("CRPC_X86_STUB_MARKER");
    if (path.empty()) {
        return;
    }
    FILE* file = nullptr;
    if (fopen_s(&file, path.c_str(), "wb") == 0 && file != nullptr) {
        std::fputs("STUB_EXECUTED=True\n", file);
        std::fputs("STUB_FINISHED=True\n", file);
        std::fclose(file);
    }
}

int stub_body() {
    std::printf("STUB_EXECUTED=True\n");
    std::printf("STUB_FINISHED=True\n");
    std::fflush(stdout);

    write_marker_file();

    const int code = env_int("CRPC_X86_STUB_EXIT", 0);
    std::printf("STUB_EXIT=%d\n", code);
    std::fflush(stdout);

    // SEH probe (D20): CRPC_X86_STUB_FAULT=1 dereferences null AFTER the marker
    // is written. The runner must still see a nonzero child exit with no
    // success state, and no dialog may block the wait. run_guarded() turns the
    // access violation into exit code 90 plus an "SEH-GUARD:" line on stderr.
    if (env_int("CRPC_X86_STUB_FAULT", 0) != 0) {
        int* poison = nullptr;
        *poison = 42;
        std::printf("SEH_FAULT_NOT_RAISED\n");
        std::fflush(stdout);
        return 91;
    }

    return code;
}

} // namespace

int main() {
    crpc::test::install_crash_guards();
    return crpc::test::run_guarded([]() -> int { return stub_body(); });
}
