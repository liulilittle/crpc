// CRPC -- completion-hook race regression tests.
//
// These cases pin the hook/cookie pairing invariant that
// `diagnostics::set_completion_hook` / `on_completion` must provide: the opaque
// `self` a hook receives must be the exact cookie that was published together
// with that hook, even when installers and readers run on different threads.
//
// The cases are deliberately structured so the pre-fix implementation (two
// independent atomics, two independent reads) fails while the snapshot-based
// implementation passes:
//   * multi-writer install/clear,
//   * single-writer install/clear,
//   * pure identity mismatch (two different hooks, no clear),
//   * a single-install control that must stay green in every implementation,
//   * a re-entrant hook that clears itself and re-enters on_completion.
//
// All counters are atomic because worker threads update them concurrently; the
// joining thread reads them after join(), which supplies the required
// synchronization.
#include <crpc/diagnostics.hpp>
#include <crpc/error.hpp>
#include <crpc/observability/interceptor.hpp>

#include <atomic>
#include <thread>

#include "test_framework.hpp"

namespace {

constexpr int kWriters = 100000;

std::atomic<bool> g_start{false};
std::atomic<bool> g_writers_done{false};

alignas(64) unsigned char g_cookie_a = 0;
alignas(64) unsigned char g_cookie_b = 0;
alignas(64) unsigned char g_cookie_c = 0;

struct tally {
    std::atomic<int> calls{0};
    std::atomic<int> bad{0};
};

tally g_a;
tally g_b;
tally g_clear;
tally g_seq;
tally g_reent;

void reset(tally& t) noexcept {
    t.calls.store(0, std::memory_order_relaxed);
    t.bad.store(0, std::memory_order_relaxed);
}

void hook_expect_a(const crpc::rpc_error&, void* self) noexcept {
    g_a.calls.fetch_add(1, std::memory_order_relaxed);
    if (self != static_cast<void*>(&g_cookie_a)) {
        g_a.bad.fetch_add(1, std::memory_order_relaxed);
    }
}

void hook_expect_b(const crpc::rpc_error&, void* self) noexcept {
    g_b.calls.fetch_add(1, std::memory_order_relaxed);
    if (self != static_cast<void*>(&g_cookie_b)) {
        g_b.bad.fetch_add(1, std::memory_order_relaxed);
    }
}

void hook_expect_clear(const crpc::rpc_error&, void* self) noexcept {
    g_clear.calls.fetch_add(1, std::memory_order_relaxed);
    if (self != static_cast<void*>(&g_cookie_a)) {
        g_clear.bad.fetch_add(1, std::memory_order_relaxed);
    }
}

void hook_expect_seq(const crpc::rpc_error&, void* self) noexcept {
    g_seq.calls.fetch_add(1, std::memory_order_relaxed);
    if (self != static_cast<void*>(&g_cookie_c)) {
        g_seq.bad.fetch_add(1, std::memory_order_relaxed);
    }
}

// A hook that, while holding its own snapshot, re-enters both
// `set_completion_hook` and `on_completion` while other threads concurrently
// install/clear. Each callback validates its cookie before and after a short
// window; if the snapshot were freed underneath an in-flight callback this
// would be a use-after-free (or a wrong-cookie mismatch).
alignas(64) unsigned char g_life_cookie = 0;
std::atomic<int> g_life_depth{0};
std::atomic<int> g_life_bad{0};
std::atomic<bool> g_life_stop{false};

void hook_lifecycle(const crpc::rpc_error&, void* self) noexcept {
    void* expected = static_cast<void*>(&g_life_cookie);
    if (self != expected) {
        g_life_bad.fetch_add(1, std::memory_order_relaxed);
        return;
    }
    const int depth = g_life_depth.fetch_add(1, std::memory_order_relaxed);
    if (depth < 4) {
        crpc::diagnostics::set_completion_hook(&hook_lifecycle, expected);
        crpc::diagnostics::on_completion(crpc::rpc_error(crpc::rpc_code::ok));
    }
    for (volatile int spin = 0; spin < 2000; ) {
        spin = spin + 1;
    }
    if (self != expected) {
        g_life_bad.fetch_add(1, std::memory_order_relaxed);
    }
    g_life_depth.fetch_sub(1, std::memory_order_relaxed);
}

void hook_reentrant(const crpc::rpc_error&, void* self) noexcept {
    g_reent.calls.fetch_add(1, std::memory_order_relaxed);
    if (self != static_cast<void*>(&g_cookie_a)) {
        g_reent.bad.fetch_add(1, std::memory_order_relaxed);
    }
    if (g_reent.calls.load(std::memory_order_relaxed) == 1) {
        crpc::diagnostics::set_completion_hook(nullptr, nullptr);
        crpc::diagnostics::on_completion(crpc::rpc_error(crpc::rpc_code::ok));
    }
}

void wait_start() noexcept {
    while (!g_start.load(std::memory_order_acquire)) {
        std::this_thread::yield();
    }
}

struct hook_scope {
    hook_scope() noexcept {
        crpc::obs::set_default_interceptor_chain(nullptr);
        crpc::diagnostics::set_completion_hook(nullptr, nullptr);
    }
    ~hook_scope() {
        crpc::diagnostics::set_completion_hook(nullptr, nullptr);
        crpc::obs::set_default_interceptor_chain(nullptr);
    }
    hook_scope(const hook_scope&) = delete;
    hook_scope& operator=(const hook_scope&) = delete;
};

void run_readers(std::atomic<bool>& stop, const crpc::rpc_error& err) {
    while (!stop.load(std::memory_order_acquire)) {
        crpc::diagnostics::on_completion(err);
    }
}

} // namespace

CRPC_TEST(diagnostics_hook_race_multi_writer_install_clear) {
    hook_scope scope;
    reset(g_a);
    reset(g_b);
    g_start.store(false, std::memory_order_relaxed);
    g_writers_done.store(false, std::memory_order_relaxed);

    const crpc::rpc_error err(crpc::rpc_code::unavailable, "race");
    auto writer = [](crpc::diagnostics::completion_hook hook, void* cookie) {
        wait_start();
        for (int i = 0; i < kWriters; ++i) {
            if ((i & 1) == 0) {
                crpc::diagnostics::set_completion_hook(hook, cookie);
            } else {
                crpc::diagnostics::set_completion_hook(nullptr, nullptr);
            }
        }
    };

    std::thread w1(writer, &hook_expect_a, static_cast<void*>(&g_cookie_a));
    std::thread w2(writer, &hook_expect_b, static_cast<void*>(&g_cookie_b));
    std::thread r1(run_readers, std::ref(g_writers_done), std::cref(err));
    std::thread r2(run_readers, std::ref(g_writers_done), std::cref(err));

    g_start.store(true, std::memory_order_release);
    w1.join();
    w2.join();
    g_writers_done.store(true, std::memory_order_release);
    r1.join();
    r2.join();

    CRPC_CHECK(g_a.calls.load() > 0);
    CRPC_CHECK(g_b.calls.load() > 0);
    CRPC_CHECK_EQ(0, g_a.bad.load());
    CRPC_CHECK_EQ(0, g_b.bad.load());
}

CRPC_TEST(diagnostics_hook_race_single_writer_install_clear) {
    hook_scope scope;
    reset(g_clear);
    g_start.store(false, std::memory_order_relaxed);
    g_writers_done.store(false, std::memory_order_relaxed);

    const crpc::rpc_error err(crpc::rpc_code::unavailable, "race");
    auto writer = [] {
        wait_start();
        for (int i = 0; i < kWriters; ++i) {
            if ((i & 1) == 0) {
                crpc::diagnostics::set_completion_hook(&hook_expect_clear,
                                                       static_cast<void*>(&g_cookie_a));
            } else {
                crpc::diagnostics::set_completion_hook(nullptr, nullptr);
            }
        }
    };

    std::thread w(writer);
    std::thread r1(run_readers, std::ref(g_writers_done), std::cref(err));
    std::thread r2(run_readers, std::ref(g_writers_done), std::cref(err));

    g_start.store(true, std::memory_order_release);
    w.join();
    g_writers_done.store(true, std::memory_order_release);
    r1.join();
    r2.join();

    CRPC_CHECK(g_clear.calls.load() > 0);
    CRPC_CHECK_EQ(0, g_clear.bad.load());
}

CRPC_TEST(diagnostics_hook_race_pure_identity_mismatch) {
    hook_scope scope;
    reset(g_a);
    reset(g_b);
    g_start.store(false, std::memory_order_relaxed);
    g_writers_done.store(false, std::memory_order_relaxed);

    const crpc::rpc_error err(crpc::rpc_code::unavailable, "race");
    auto writer = [](crpc::diagnostics::completion_hook hook, void* cookie) {
        wait_start();
        for (int i = 0; i < kWriters; ++i) {
            crpc::diagnostics::set_completion_hook(hook, cookie);
        }
    };

    std::thread w1(writer, &hook_expect_a, static_cast<void*>(&g_cookie_a));
    std::thread w2(writer, &hook_expect_b, static_cast<void*>(&g_cookie_b));
    std::thread r1(run_readers, std::ref(g_writers_done), std::cref(err));
    std::thread r2(run_readers, std::ref(g_writers_done), std::cref(err));

    g_start.store(true, std::memory_order_release);
    w1.join();
    w2.join();
    g_writers_done.store(true, std::memory_order_release);
    r1.join();
    r2.join();

    CRPC_CHECK(g_a.calls.load() > 0);
    CRPC_CHECK(g_b.calls.load() > 0);
    CRPC_CHECK_EQ(0, g_a.bad.load());
    CRPC_CHECK_EQ(0, g_b.bad.load());
}

CRPC_TEST(diagnostics_hook_race_single_install_control) {
    hook_scope scope;
    reset(g_seq);
    crpc::diagnostics::set_completion_hook(&hook_expect_seq,
                                           static_cast<void*>(&g_cookie_c));
    const crpc::rpc_error err(crpc::rpc_code::ok);
    for (int i = 0; i < 1000; ++i) {
        crpc::diagnostics::on_completion(err);
    }
    CRPC_CHECK_EQ(1000, g_seq.calls.load());
    CRPC_CHECK_EQ(0, g_seq.bad.load());
}

CRPC_TEST(diagnostics_hook_race_reentrant_clear_and_notify) {
    hook_scope scope;
    reset(g_reent);
    crpc::diagnostics::set_completion_hook(&hook_reentrant,
                                           static_cast<void*>(&g_cookie_a));
    crpc::diagnostics::on_completion(crpc::rpc_error(crpc::rpc_code::ok));
    CRPC_CHECK_EQ(1, g_reent.calls.load());
    CRPC_CHECK_EQ(0, g_reent.bad.load());
}

CRPC_TEST(diagnostics_hook_race_reentrant_lifecycle_no_uaf) {
    hook_scope scope;
    g_life_depth.store(0, std::memory_order_relaxed);
    g_life_bad.store(0, std::memory_order_relaxed);
    g_life_stop.store(false, std::memory_order_relaxed);

    const crpc::rpc_error err(crpc::rpc_code::ok);
    crpc::diagnostics::set_completion_hook(&hook_lifecycle,
                                           static_cast<void*>(&g_life_cookie));

    auto churn = [] {
        for (int i = 0; i < 5000; ++i) {
            if ((i & 1) == 0) {
                crpc::diagnostics::set_completion_hook(&hook_lifecycle,
                                                       static_cast<void*>(&g_life_cookie));
            } else {
                crpc::diagnostics::set_completion_hook(nullptr, nullptr);
            }
        }
        g_life_stop.store(true, std::memory_order_release);
    };
    std::thread w(churn);
    while (!g_life_stop.load(std::memory_order_acquire)) {
        crpc::diagnostics::on_completion(err);
    }
    w.join();
    // Leave no hook installed for the next case.
    crpc::diagnostics::set_completion_hook(nullptr, nullptr);

    CRPC_CHECK_EQ(0, g_life_bad.load());
    CRPC_CHECK_EQ(0, g_life_depth.load());
}

CRPC_TEST_MAIN()
