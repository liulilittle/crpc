#include "../seh_guard.hpp"

#include <cstdio>
#include <cstdlib>

#if defined(_WIN32)
#include <windows.h>
#endif

namespace {

void write_marker() {
    char* path = nullptr;
    size_t len = 0;
    if (_dupenv_s(&path, &len, "CRPC_X86_STUB_MARKER") != 0 ||
        path == nullptr || path[0] == '\0') {
        std::free(path);
        return;
    }
    FILE* file = nullptr;
    if (fopen_s(&file, path, "wb") == 0 && file != nullptr) {
        std::fputs("STUB_EXECUTED=True\n", file);
        std::fclose(file);
    }
    std::free(path);
}

int read_env_int(const char* name) {
    char* text = nullptr;
    size_t len = 0;
    if (_dupenv_s(&text, &len, name) != 0 || text == nullptr) {
        std::free(text);
        return 0;
    }
    const int value = std::atoi(text);
    std::free(text);
    return value;
}

int stub_body(int argc, char** argv) {
    std::printf("STUB_EXECUTED=True\n");
    std::printf("STUB_ARG_COUNT=%d\n", argc - 1);
    if (argc > 1) {
        std::printf("STUB_MANIFEST=%s\n", argv[1]);
    }
    std::fflush(stdout);

    const int sleep_ms = read_env_int("CRPC_X86_STUB_SLEEP_MS");
    if (sleep_ms > 0) {
        Sleep(static_cast<DWORD>(sleep_ms));
    }

    write_marker();
    return read_env_int("CRPC_X86_STUB_EXIT");
}

} // namespace

int main(int argc, char** argv) {
    crpc::test::install_crash_guards();
    return crpc::test::run_guarded([&]() { return stub_body(argc, argv); });
}
