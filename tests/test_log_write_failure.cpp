// C4 regression: when file writes fail (bad parent directory), file_size_
// must not be inflated by the theoretical output size. The audit-proven hack
// exposes the private file_size_ for a read-only numeric assertion; the
// singleton is obtained from a helper TU compiled WITHOUT the hack so the
// private ctor/dtor keep their production mangled names.
#include "test_framework.hpp"
#include "support/seh_guard.hpp"

#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <memory>
#include <mutex>
#include <sstream>
#include <string>
#include <string_view>
#include <thread>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>
#include <crpc/config.hpp>

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wkeyword-macro"
#endif
#define private public
#define protected public
#if defined(__clang__)
#pragma clang diagnostic pop
#endif
#include <crpc/observability/log.hpp>
#undef protected
#undef private

namespace obs = crpc::obs;

namespace crpc_test_c4 {
obs::logger* raw_logger_instance();
}

namespace {

std::string read_file(const std::string& path) {
    std::ifstream input(path, std::ios::binary);
    std::ostringstream content;
    content << input.rdbuf();
    return content.str();
}

std::size_t count_newlines(const std::string& text) {
    std::size_t count = 0;
    for (const char c : text) {
        if (c == '\n') {
            ++count;
        }
    }
    return count;
}

void remove_file(const std::string& path) { (void)std::remove(path.c_str()); }

obs::logger_config make_config(const std::string& path, std::size_t capacity) {
    obs::logger_config config;
    config.file_path = path;
    config.ring_capacity = capacity;
    config.max_file_size = 0;
    config.rotate_interval = std::chrono::milliseconds(0);
    config.overflow = obs::overflow_policy::drop_and_count;
    config.enable_file = true;
    return config;
}

void submit_n(obs::logger& log, int n, const char* tag) {
    for (int i = 0; i < n; ++i) {
        char msg[64];
        std::snprintf(msg, sizeof(msg), "%s %d", tag, i);
        const obs::log_record rec = obs::make_record(obs::log_level::info, msg);
        log.submit(rec);
    }
}

} // namespace

CRPC_TEST(file_size_zero_when_all_writes_fail) {
    obs::logger& log = *crpc_test_c4::raw_logger_instance();
    log.reset();

    // open_file() uses OPEN_ALWAYS / O_CREAT and never creates parent dirs, so
    // every write fails. Records are still drained (written_records() is a
    // drain count by contract) but file_size_ must reflect actual bytes = 0.
    const std::string bad =
        "F:/crpc/.opencode/tmp/c4-exec/missing_parent_for_write_failure/x.log";
    log.configure(make_config(bad, 256));
    log.start();

    constexpr int submitted = 5;
    submit_n(log, submitted, "write-failure");
    log.shutdown();

    CRPC_CHECK_EQ(log.file_size_, std::uint64_t{0});
    CRPC_CHECK_EQ(read_file(bad), std::string(""));
    CRPC_CHECK_EQ(log.written_records(), std::uint64_t{submitted});
    log.reset();
}

CRPC_TEST(file_size_matches_file_bytes_on_success) {
    obs::logger& log = *crpc_test_c4::raw_logger_instance();
    log.reset();

    const std::string path = "c4_file_size_success.log";
    remove_file(path);
    log.configure(make_config(path, 256));
    log.start();

    constexpr int submitted = 5;
    submit_n(log, submitted, "file-size-ok");
    log.shutdown();

    const std::string text = read_file(path);
    CRPC_CHECK_EQ(count_newlines(text), std::size_t{submitted});
    CRPC_CHECK_EQ(log.file_size_, static_cast<std::uint64_t>(text.size()));
    CRPC_CHECK_EQ(log.written_records(), std::uint64_t{submitted});
    remove_file(path);
    log.reset();
}

int main(int argc, char** argv) {
    crpc::test::install_crash_guards();
    return crpc::test::run_guarded([&] { return crpc_test::run_all(argc, argv); });
}
