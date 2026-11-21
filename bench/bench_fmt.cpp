// CRPC -- text::fmt microbenchmarks.
#include <crpc/text/fmt.hpp>
#include <crpc/text/number.hpp>

#include <cstdio>
#include <cstdint>
#include <string>

#include "bench_harness.hpp"
#include "../tests/support/seh_guard.hpp"

namespace {

volatile std::uint64_t sink = 0;

} // namespace

void run_all_cases() {
    constexpr std::size_t iterations = 200000;
    constexpr int runs = 5;
    std::int64_t i = 0;
    crpc_bench::measure("fmt_i64", iterations, runs, [&i](std::size_t n) {
        for (std::size_t k = 0; k < n; ++k) {
            const auto text = crpc::text::format(CRPC_FMT("n={0}"), i++);
            sink += static_cast<std::uint64_t>(text.size());
        }
    });
    i = 0;
    // Same-shape manual path: reserve + append prefix + append rendered value.
    // Chosen over std::string("n=") + format(...) (J path, ~27ns) because the
    // former forces a reallocation+copy of the literal, which format() does not
    // do; the reserve+append form (K path, ~31ns) is the closest hand-written
    // equivalent of what format() returns.
    crpc_bench::measure("fmt_i64_baseline", iterations, runs, [&i](std::size_t n) {
        for (std::size_t k = 0; k < n; ++k) {
            std::string text;
            text.reserve(24);
            text += "n=";
            text += crpc::text::format(i++);
            sink += static_cast<std::uint64_t>(text.size());
        }
    });

    double v = 0.125;
    crpc_bench::measure("fmt_fixed2", iterations, runs, [&v](std::size_t n) {
        for (std::size_t k = 0; k < n; ++k) {
            const auto text = crpc::text::format(CRPC_FMT("{0:F2}"), v);
            sink += static_cast<std::uint64_t>(text.size());
            v += 0.000001;
        }
    });
    v = 0.125;
    crpc_bench::measure("snprintf_fixed2", iterations, runs, [&v](std::size_t n) {
        char buffer[64];
        for (std::size_t k = 0; k < n; ++k) {
            const int written = std::snprintf(buffer, sizeof(buffer), "%.2f", v);
            if (written > 0) sink += static_cast<std::uint64_t>(written);
            v += 0.000001;
        }
    });

    std::string reused;
    crpc_bench::measure("fmt_append_to_reuse", iterations, runs, [&reused](std::size_t n) {
        for (std::size_t k = 0; k < n; ++k) {
            reused.clear();
            (void)crpc::text::append_to(reused, CRPC_FMT("{0:F2}"), 1.25);
            sink += static_cast<std::uint64_t>(reused.size());
        }
    });
    crpc_bench::measure("fmt_new_string", iterations, runs, [](std::size_t n) {
        std::size_t total = 0;
        for (std::size_t k = 0; k < n; ++k) {
            const auto text = crpc::text::format(CRPC_FMT("{0:F2}"), 1.25);
            total += text.size();
        }
        sink += static_cast<std::uint64_t>(total);
    });
    crpc_bench::measure("fmt_three_args", iterations, runs, [](std::size_t n) {
        std::size_t total = 0;
        for (std::size_t k = 0; k < n; ++k) {
            const auto text = crpc::text::format(CRPC_FMT("{0}={1:F2},{2:X}"), 1, 2.5, 255);
            total += text.size();
        }
        sink += static_cast<std::uint64_t>(total);
    });
    crpc_bench::measure("manual_concat", iterations, runs, [](std::size_t n) {
        std::size_t total = 0;
        for (std::size_t k = 0; k < n; ++k) {
            const auto text = std::to_string(1) + "=" + std::to_string(2.5) + "," +
                              std::to_string(255);
            total += text.size();
        }
        sink += static_cast<std::uint64_t>(total);
    });
    std::printf("sink=%llu\n", static_cast<unsigned long long>(sink));
}

int main(int argc, char** argv) {
    crpc::test::install_crash_guards();
    auto run = [&]() {
        crpc_bench::filter() = argc > 1 ? argv[1] : nullptr;
        crpc_bench::print_environment();
        run_all_cases();
        return crpc_bench::summary();
    };
    const int guarded_result = crpc::test::run_guarded(run);
    return guarded_result;
}
