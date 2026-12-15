// CRPC -- retry_after hint overflow regression (V7 7th site: duration_cast).
//
// A peer-controlled wire `retry_after` is narrowed to int64 milliseconds in
// dispatcher.cpp and reaches client::should_retry, which converts it to
// nanoseconds (x1e6). Without an upper bound, a large positive hint overflows
// the signed product (UBSan: chrono.h signed integer overflow) and the hint
// silently wraps to a negative value. A' fixes this in should_retry with a
// bounded 1h cap: hints above 1h are treated as absent (fail-open, min_delay
// stays 0), legal values (<= 1h) are converted byte-for-byte as before, and
// negative/zero hints remain untouched.
//
// The test reaches the real product `client::should_retry` through the repo's
// established `#define private public` seam (see test_log_write_failure.cpp).
// It drives the exact product translation unit, so a mutation of the guard in
// client_facade.cpp is genuinely rebuilt and observed -- this is not a mirror
// probe. Each case sets `retry_after` directly on rpc_error (the value a
// hostile peer puts on the wire); the delay the retry policy reports is the
// observable product of the conversion. Backoff is configured to zero so the
// reported delay equals min_delay exactly (max(0, min_delay) == min_delay).
#include <chrono>
#include <cstdint>
#include <limits>
#include <memory>

#include "test_framework.hpp"

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wkeyword-macro"
#endif
#define private public
#define protected public
#include <crpc/client_facade.hpp>
#undef protected
#undef private
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

namespace {

struct null_backend final : crpc::backend_factory {
    std::unique_ptr<crpc::connection> connect(const crpc::endpoint&,
                                              const crpc::connect_options&) override {
        return nullptr;
    }
    std::unique_ptr<crpc::listener> listen(const crpc::endpoint&,
                                           const crpc::listen_options&) override {
        return nullptr;
    }
};

null_backend& backend() {
    static null_backend instance;
    return instance;
}

// A retry policy with zero backoff and no jitter: the delay should_retry
// reports is then exactly min_delay, so a hint's nanosecond value is observed
// byte-for-byte without a backoff floor masking fail-open (which must be 0).
crpc::resilience::retry_policy zero_backoff_policy() {
    crpc::resilience::retry_policy policy;
    policy.max_attempts = 2;
    policy.initial_backoff = std::chrono::nanoseconds{0};
    policy.max_backoff = std::chrono::nanoseconds{0};
    policy.jitter_ratio = 0.0;
    policy.retry_budget = 10.0;
    return policy;
}

std::unique_ptr<crpc::client> make_client() {
    crpc::client::builder cb;
    cb.add_endpoint(crpc::endpoint::inproc("ra-hint"), backend());
    cb.retry(zero_backoff_policy());
    return cb.build();
}

// Drives the real product should_retry with a given wire retry_after hint and
// returns the delay it computed. `remote` + idempotent + overload is a legal
// retry path for any retry_after value (the hint is read before the backoff).
std::chrono::nanoseconds hint_delay(crpc::client& cli, std::chrono::milliseconds hint) {
    crpc::client_detail::call_core core;
    core.idempotent = true;
    crpc::resilience::retry_sequence seq(zero_backoff_policy());
    core.retry = &seq;

    crpc::rpc_error error(crpc::rpc_code::overload);
    error.retry_after = hint;

    std::chrono::nanoseconds delay{-1};
    const bool retry = cli.should_retry(
        core, error, crpc::failure_origin::remote, delay);
    // The overload code is retryable and idempotent is true, so a retry must be
    // granted. -2 is a sentinel no expected delay equals, so an unexpected
    // refusal surfaces as a test failure rather than a false green.
    return retry ? delay : std::chrono::nanoseconds{-2};
}

} // namespace

// INT64_MAX ms: a large positive hint. The unguarded x1e6 overflows (UBSan
// signed integer overflow). A' treats it as absent -> delay 0 (no backoff here).
CRPC_TEST(retry_after_int64max_fails_open) {
    auto cli = make_client();
    CRPC_REQUIRE(cli != nullptr);
    std::chrono::milliseconds hostile{
        (std::numeric_limits<std::int64_t>::max)()};
    CRPC_CHECK_EQ(std::int64_t{0}, hint_delay(*cli, hostile).count());
}

// One ms above the 1h cap (3,600,001 ms): overflow-adjacent boundary in the
// fail-open region. A' leaves min_delay at 0.
CRPC_TEST(retry_after_one_ms_over_one_hour_fails_open) {
    auto cli = make_client();
    CRPC_REQUIRE(cli != nullptr);
    CRPC_CHECK_EQ(std::int64_t{0},
                  hint_delay(*cli, std::chrono::milliseconds{3600001}).count());
}

// Exactly 1h (3,600,000 ms): the upper edge of the legal region. The value must
// survive byte-for-byte as 3.6e12 ns (unchanged from before the fix).
CRPC_TEST(retry_after_one_hour_is_unchanged) {
    auto cli = make_client();
    CRPC_REQUIRE(cli != nullptr);
    CRPC_CHECK_EQ(std::int64_t{3600000000000LL},
                  hint_delay(*cli, std::chrono::milliseconds{3600000}).count());
}

// A normal hint (5000 ms): unchanged, converted to 5e9 ns byte-for-byte.
CRPC_TEST(retry_after_normal_value_is_unchanged) {
    auto cli = make_client();
    CRPC_REQUIRE(cli != nullptr);
    CRPC_CHECK_EQ(std::int64_t{5000000000LL},
                  hint_delay(*cli, std::chrono::milliseconds{5000}).count());
}

// A negative hint (-1 ms): fail-open exactly as before the fix. min_delay
// stays 0, so with zero backoff the reported delay is 0.
CRPC_TEST(retry_after_negative_fails_open) {
    auto cli = make_client();
    CRPC_REQUIRE(cli != nullptr);
    CRPC_CHECK_EQ(std::int64_t{0},
                  hint_delay(*cli, std::chrono::milliseconds{-1}).count());
}

CRPC_TEST_MAIN()
