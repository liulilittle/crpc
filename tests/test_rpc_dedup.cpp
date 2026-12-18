// CRPC -- server-side idempotency dedup table tests.
//
// Requirement 12 (reliable/unreliable delivery semantics) and requirement 16
// (retry budget): the server must recognize a replayed `call_id` and answer it
// without running the handler twice. Every boundary the architecture documents
// is pinned here:
//
//   1. exactly once: the same call_id replays the cached response;
//   2. concurrent duplicates: two copies arriving at the same time execute the
//      handler exactly once and both receive the response;
//   3. distinct call ids are independent;
//   4. a request without a key (or with an all-zero key) behaves as before;
//   5. an expired/evicted entry re-executes (the documented window limit);
//   6. a response larger than the cache bound is not cached, but the in-flight
//      window still deduplicates;
//   7. a suspended duplicate ends with an explicit error when its connection
//      closes (dispatcher-level abandon and the server-level wiring);
//   8. the table stays inside its capacity bound;
//   plus: failed calls are not replayed, one-way duplicates are dropped, a
//   table full of in-flight entries degrades to bypass, and the end-to-end
//   server path replays a cached response for two distinct clients.
#include <atomic>
#include <chrono>
#include <cstring>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include <crpc/client_facade.hpp>
#include <crpc/runtime.hpp>
#include <crpc/rpc/dispatcher.hpp>
#include <crpc/server.hpp>

#include "test_framework.hpp"

using namespace std::chrono_literals;

using crpc::buffer;
using crpc::call_envelope;
using crpc::codec_id;
using crpc::encode_call_envelope;
using crpc::encoded_call_envelope_size;
using crpc::rpc_code;
using crpc::rpc_error;
using crpc::u64;
using crpc::rpc::call_context;
using crpc::rpc::call_id;
using crpc::rpc::decode_response;
using crpc::rpc::dedup_options;
using crpc::rpc::dedup_statistics;
using crpc::rpc::dedup_table;
using crpc::rpc::dispatcher;
using crpc::rpc::method_options;
using crpc::rpc::service_registry;
using crpc::status;
using crpc::trace_extension;

namespace crpc {
inline bool operator==(const span<const std::byte>& a, const span<const std::byte>& b) {
    return a.size() == b.size() && (a.empty() || std::memcmp(a.data(), b.data(), a.size()) == 0);
}
} // namespace crpc

namespace {

// --- keyed request builder ----------------------------------------------------

call_id make_key(unsigned char seed) {
    call_id id;
    for (std::size_t i = 0; i < id.client_id.size(); ++i) {
        id.client_id[i] = static_cast<std::byte>(seed + static_cast<unsigned char>(i));
    }
    id.client_epoch = 7;
    id.seq = seed;
    return id;
}

struct built_request {
    buffer payload;
    crpc::frame value;
};

// Encodes a REQUEST (or ONE_WAY) frame whose envelope carries the 32-byte key.
built_request make_call(u64 service_id, u64 method_id, const call_id& key, bool with_key,
                        bool one_way = false) {
    call_envelope envelope;
    envelope.service_id = service_id;
    envelope.method_id = method_id;
    envelope.codec = codec_id::crpc_binary;
    const std::byte body = std::byte{0x2A};
    envelope.body = crpc::span<const std::byte>(&body, 1);
    const std::array<std::byte, 32> encoded = key.encode();
    if (with_key) {
        envelope.call_flags = crpc::call_flag_has_extensions;
        envelope.extensions.flags = trace_extension::has_idempotency_key;
        envelope.extensions.idempotency_key =
            crpc::span<const std::byte>(encoded.data(), encoded.size());
    }

    built_request request;
    const std::size_t size = encoded_call_envelope_size(envelope);
    (void)request.payload.reserve(size);
    std::size_t written = 0;
    (void)encode_call_envelope(
        crpc::span<std::byte>(request.payload.data(), size), envelope, written);
    request.value.header.type = one_way ? crpc::frame_type::one_way : crpc::frame_type::request;
    request.value.header.stream_id = 1;
    request.value.payload = crpc::span<const std::byte>(request.payload.data(), written);
    return request;
}

// --- shared handler state -----------------------------------------------------

struct handler_state {
    std::atomic<int> calls{0};
    // Sleep inside the handler to widen the in-flight window.
    int sleep_ms = 0;
    // Fail the first N invocations with `unavailable`.
    std::atomic<int> failures_remaining{0};
    // Response body size (echoes the request body when zero).
    std::size_t response_bytes = 0;
    // Optional manual gate: with `gate_release` false the handler parks until
    // the test opens it and `gate_entered` records that it got there. The
    // defaults are inert, so every other case runs exactly as before.
    std::atomic<bool> gate_entered{false};
    std::atomic<bool> gate_release{true};
};

status counting_handler(void* self, const call_envelope&, crpc::span<const std::byte> body,
                        buffer& response, call_context&) {
    auto* state = static_cast<handler_state*>(self);
    state->calls.fetch_add(1, std::memory_order_acq_rel);
    if (state->sleep_ms > 0) {
        std::this_thread::sleep_for(std::chrono::milliseconds(state->sleep_ms));
    }
    if (!state->gate_release.load(std::memory_order_acquire)) {
        state->gate_entered.store(true, std::memory_order_release);
        while (!state->gate_release.load(std::memory_order_acquire)) {
            std::this_thread::yield();
        }
    }
    if (state->failures_remaining.fetch_sub(1, std::memory_order_acq_rel) > 0) {
        return status{rpc_error(rpc_code::unavailable, "flaky failure")};
    }
    if (state->response_bytes > 0) {
        const std::vector<std::byte> filler(state->response_bytes, std::byte{0x5A});
        return response.append(filler.data(), filler.size()) ? status{}
                                                             : status{rpc_code::encode_error};
    }
    return response.append(body) ? status{} : status{rpc_code::encode_error};
}

struct fixture {
    service_registry registry;
    dedup_options options;
    handler_state state;
    dispatcher dispatch{registry, options};

    explicit fixture(dedup_options opts) : options(std::move(opts)) {
        (void)registry.register_service(1, "svc");
        (void)registry.register_method(1, 1, "op", &counting_handler, &state,
                                       method_options{});
        (void)registry.freeze();
    }
};

struct dispatch_result {
    status dispatched;
    buffer response;
    bool has_response = false;
    bool handler_ran = false;
};

dispatch_result run(dispatcher& d, const built_request& request, const void* wait_key = nullptr) {
    dispatch_result out;
    out.dispatched = d.dispatch(request.value, out.response, out.has_response,
                                std::chrono::steady_clock::now(), out.handler_ran, wait_key);
    return out;
}

rpc_code response_code(const dispatch_result& result) {
    if (!result.dispatched.ok()) {
        return result.dispatched.code();
    }
    if (!result.has_response) {
        return rpc_code::ok;
    }
    rpc_code code = rpc_code::ok;
    rpc_error error;
    crpc::span<const std::byte> body;
    if (!decode_response(result.response.readable(), code, error, body).ok()) {
        return rpc_code::protocol_error;
    }
    return code;
}

} // namespace

// 1. Exactly once: the same call_id three times -> one execution, three
// identical responses.
CRPC_TEST(dedup_same_call_id_executes_once_and_replays) {
    fixture fx{dedup_options{}};
    const built_request request = make_call(1, 1, make_key(1), true);

    dispatch_result first = run(fx.dispatch, request);
    CRPC_CHECK(first.dispatched.ok());
    CRPC_CHECK(first.has_response);
    CRPC_CHECK_EQ(1, fx.state.calls.load());

    dispatch_result second = run(fx.dispatch, request);
    dispatch_result third = run(fx.dispatch, request);
    CRPC_CHECK(second.dispatched.ok());
    CRPC_CHECK(third.dispatched.ok());
    CRPC_CHECK_EQ(1, fx.state.calls.load());
    CRPC_CHECK(second.response.readable() == first.response.readable());
    CRPC_CHECK(third.response.readable() == first.response.readable());

    const dedup_statistics stats = fx.dispatch.dedup().stats();
    CRPC_CHECK_EQ(1u, stats.claims_leader);
    CRPC_CHECK_EQ(2u, stats.claims_replay);
    // A replay does not report the handler as run.
    CRPC_CHECK(first.handler_ran);
    CRPC_CHECK_FALSE(second.handler_ran);
}

// 2. Concurrent duplicates: both arrive while the handler is running; the
// handler executes exactly once and both callers receive the response.
CRPC_TEST(dedup_concurrent_duplicates_execute_once) {
    dedup_options options;
    options.max_wait = 2000ms;
    fixture fx{options};
    fx.state.sleep_ms = 150;
    const built_request request = make_call(1, 1, make_key(2), true);

    std::atomic<bool> first_ok{false};
    std::atomic<bool> second_ok{false};
    buffer first_response;
    buffer second_response;
    auto leader = std::thread([&] {
        dispatch_result result = run(fx.dispatch, request);
        first_ok.store(result.dispatched.ok() && result.has_response, std::memory_order_release);
        first_response = std::move(result.response);
    });
    auto follower = std::thread([&] {
        // Give the leader a moment to claim the entry first.
        std::this_thread::sleep_for(20ms);
        dispatch_result result = run(fx.dispatch, request);
        second_ok.store(result.dispatched.ok() && result.has_response, std::memory_order_release);
        second_response = std::move(result.response);
    });
    leader.join();
    follower.join();

    CRPC_CHECK(first_ok.load());
    CRPC_CHECK(second_ok.load());
    CRPC_CHECK_EQ(1, fx.state.calls.load());
    CRPC_CHECK(second_response.readable() == first_response.readable());

    const dedup_statistics stats = fx.dispatch.dedup().stats();
    CRPC_CHECK_EQ(1u, stats.claims_leader);
    CRPC_CHECK_EQ(1u, stats.claims_waiter);
    CRPC_CHECK_EQ(1u, stats.waiters_woken);
}

// 3. Distinct call ids are independent: N keys, N executions.
CRPC_TEST(dedup_different_call_ids_are_independent) {
    fixture fx{dedup_options{}};
    for (unsigned char seed = 1; seed <= 5; ++seed) {
        const built_request request = make_call(1, 1, make_key(seed), true);
        const dispatch_result result = run(fx.dispatch, request);
        CRPC_CHECK(result.dispatched.ok());
    }
    CRPC_CHECK_EQ(5, fx.state.calls.load());
}

// 4. Regression: a request without a key -- or with an all-zero key -- behaves
// exactly as before the table existed.
CRPC_TEST(dedup_without_key_behaves_as_before) {
    fixture fx{dedup_options{}};
    for (int i = 0; i < 3; ++i) {
        const built_request request = make_call(1, 1, call_id{}, false);
        const dispatch_result result = run(fx.dispatch, request);
        CRPC_CHECK(result.dispatched.ok());
    }
    for (int i = 0; i < 3; ++i) {
        // The zero key is the "not set" marker even when the flag is present.
        const built_request request = make_call(1, 1, call_id{}, true);
        const dispatch_result result = run(fx.dispatch, request);
        CRPC_CHECK(result.dispatched.ok());
    }
    CRPC_CHECK_EQ(6, fx.state.calls.load());
    const dedup_statistics stats = fx.dispatch.dedup().stats();
    CRPC_CHECK_EQ(0u, stats.claims_leader);
    CRPC_CHECK_EQ(0u, stats.claims_replay);
}

// 5. The documented window limit: after the TTL the entry no longer
// deduplicates and the handler runs again.
CRPC_TEST(dedup_expired_entry_reruns_handler) {
    dedup_options options;
    options.entry_ttl = 50ms;
    fixture fx{options};
    const built_request request = make_call(1, 1, make_key(3), true);

    dispatch_result first = run(fx.dispatch, request);
    CRPC_CHECK(first.dispatched.ok());
    CRPC_CHECK_EQ(1, fx.state.calls.load());

    std::this_thread::sleep_for(120ms);
    dispatch_result second = run(fx.dispatch, request);
    CRPC_CHECK(second.dispatched.ok());
    CRPC_CHECK_EQ(2, fx.state.calls.load());
    CRPC_CHECK(second.response.readable() == first.response.readable());
}

// 6. An oversized response is not cached, but the in-flight window still
// deduplicates: concurrent duplicates execute once; a later replay re-executes.
CRPC_TEST(dedup_oversized_response_not_cached_but_still_deduped) {
    dedup_options options;
    options.max_wait = 2000ms;
    options.max_cached_bytes = 8;
    fixture fx{options};
    fx.state.response_bytes = 64;
    // Long enough that a thread created after the leader claimed still
    // reaches dispatch inside the window. 100 ms was a bet on thread
    // start-up latency, and on a loaded x86 Debug machine it lost: the
    // leader finished first, the follower re-executed, and `calls` became
    // 2 instead of 1.
    fx.state.sleep_ms = 500;
    const built_request request = make_call(1, 1, make_key(4), true);

    std::atomic<bool> first_ok{false};
    std::atomic<bool> second_ok{false};
    buffer first_response;
    buffer second_response;
    const auto body_of = [](const dispatch_result& result) {
        rpc_code code = rpc_code::ok;
        rpc_error error;
        crpc::span<const std::byte> body;
        if (!result.has_response ||
            !decode_response(result.response.readable(), code, error, body).ok()) {
            return crpc::span<const std::byte>();
        }
        return body;
    };
    auto leader = std::thread([&] {
        dispatch_result result = run(fx.dispatch, request);
        first_ok.store(result.dispatched.ok() && body_of(result).size() == 64,
                       std::memory_order_release);
        first_response = std::move(result.response);
    });
    // The follower must arrive while the leader is still in flight. Poll the
    // table's own record of the claim instead of sleeping a fixed 20 ms.
    const auto claim_deadline = std::chrono::steady_clock::now() + 5s;
    while (fx.dispatch.dedup().stats().claims_leader == 0 &&
           std::chrono::steady_clock::now() < claim_deadline) {
        std::this_thread::sleep_for(1ms);
    }
    CRPC_CHECK_EQ(1u, fx.dispatch.dedup().stats().claims_leader);
    auto follower = std::thread([&] {
        dispatch_result result = run(fx.dispatch, request);
        second_ok.store(result.dispatched.ok() && body_of(result).size() == 64,
                        std::memory_order_release);
        second_response = std::move(result.response);
    });
    leader.join();
    follower.join();
    // The dedup path, not the re-execute path, must have served the second
    // call: that is what `calls == 1` below means, and pinning it directly
    // makes a failure say which of the two went wrong.
    CRPC_CHECK_EQ(1u, fx.dispatch.dedup().stats().claims_waiter);

    // The in-flight window deduplicated: one execution, both served.
    CRPC_CHECK(first_ok.load());
    CRPC_CHECK(second_ok.load());
    CRPC_CHECK_EQ(1, fx.state.calls.load());
    CRPC_CHECK(second_response.readable() == first_response.readable());

    // The oversized response was not cached: a later replay re-executes.
    dispatch_result third = run(fx.dispatch, request);
    CRPC_CHECK(third.dispatched.ok());
    CRPC_CHECK_EQ(2, fx.state.calls.load());
    CRPC_CHECK(body_of(third).size() == 64);
}

// 7. A suspended duplicate ends with an explicit error when its connection
// closes (`abandon`), and the leader is unaffected.
CRPC_TEST(dedup_abandoned_waiter_gets_explicit_error) {
    dedup_options options;
    options.max_wait = 5000ms;
    fixture fx{options};
    fx.state.sleep_ms = 300;
    const built_request request = make_call(1, 1, make_key(5), true);

    int connection = 0;
    std::atomic<bool> leader_ok{false};
    std::atomic<bool> follower_abandoned{false};
    std::atomic<int> follower_calls{0};
    auto leader = std::thread([&] {
        dispatch_result result = run(fx.dispatch, request);
        leader_ok.store(result.dispatched.ok() && result.has_response, std::memory_order_release);
    });
    // Wait for the leader to own the key instead of sleeping: a fixed delay is
    // a bet on thread start-up latency, and on a loaded x86 Debug machine the
    // follower could claim first (then it would be the leader, and the abandon
    // below would find no waiter).
    const auto claim_deadline = std::chrono::steady_clock::now() + 5s;
    while (fx.dispatch.dedup().stats().claims_leader == 0 &&
           std::chrono::steady_clock::now() < claim_deadline) {
        std::this_thread::sleep_for(1ms);
    }
    CRPC_CHECK_EQ(1u, fx.dispatch.dedup().stats().claims_leader);

    auto follower = std::thread([&] {
        dispatch_result result = run(fx.dispatch, request, &connection);
        follower_calls.store(fx.state.calls.load(), std::memory_order_release);
        follower_abandoned.store(result.dispatched.ok() &&
                                     response_code(result) == rpc_code::canceled,
                                 std::memory_order_release);
    });

    // The follower must actually be suspended before its connection is closed;
    // `claims_waiter` is the table's own record of that transition, so poll it
    // rather than guessing how long a thread needs to get there.
    const auto suspend_deadline = std::chrono::steady_clock::now() + 5s;
    while (fx.dispatch.dedup().stats().claims_waiter == 0 &&
           std::chrono::steady_clock::now() < suspend_deadline) {
        std::this_thread::sleep_for(1ms);
    }
    CRPC_CHECK_EQ(1u, fx.dispatch.dedup().stats().claims_waiter);

    const std::size_t ended = fx.dispatch.dedup().abandon(&connection);
    CRPC_CHECK_EQ(1u, ended);

    leader.join();
    follower.join();
    CRPC_CHECK(leader_ok.load());
    CRPC_CHECK(follower_abandoned.load());
    // The follower never ran the handler; the leader ran it once.
    CRPC_CHECK_EQ(1, follower_calls.load());
    CRPC_CHECK_EQ(1, fx.state.calls.load());

    const dedup_statistics stats = fx.dispatch.dedup().stats();
    CRPC_CHECK_EQ(1u, stats.waiters_abandoned);
}

// 8. The table never grows beyond its capacity bound; the least recently used
// entry yields and a replay of an evicted key re-executes.
CRPC_TEST(dedup_capacity_is_bounded) {
    dedup_options options;
    options.capacity = 3;
    fixture fx{options};

    for (unsigned char seed = 1; seed <= 6; ++seed) {
        const built_request request = make_call(1, 1, make_key(seed), true);
        const dispatch_result result = run(fx.dispatch, request);
        CRPC_CHECK(result.dispatched.ok());
    }
    CRPC_CHECK_EQ(6, fx.state.calls.load());

    const dedup_statistics stats = fx.dispatch.dedup().stats();
    // Capacity is a promise in both directions. Six inserts into a three-entry table
    // leave exactly three behind and force exactly three evictions; `<= 3` and `>= 3`
    // were also satisfied by a table that dropped everything on every insert, which
    // stays under the bound, evicts at least three times, and never deduplicates
    // anything at all.
    CRPC_CHECK_EQ(std::size_t{3}, stats.entries);
    CRPC_CHECK_EQ(3u, stats.evictions);

    // Key #1 was evicted: replaying it re-executes the handler.
    const built_request replay = make_call(1, 1, make_key(1), true);
    const dispatch_result result = run(fx.dispatch, replay);
    CRPC_CHECK(result.dispatched.ok());
    CRPC_CHECK_EQ(7, fx.state.calls.load());

    // ...and the most recently used key is still remembered: replaying it must be
    // deduplicated, not executed again. This is what separates "bounded" from
    // "remembers nothing", which the bounds above could not do on their own.
    const built_request recent = make_call(1, 1, make_key(6), true);
    const dispatch_result hit = run(fx.dispatch, recent);
    CRPC_CHECK(hit.dispatched.ok());
    CRPC_CHECK_EQ(7, fx.state.calls.load());
}

// 9. A failed call is never replayed: the entry completes as an uncached
// tombstone and the retry runs the handler again.
CRPC_TEST(dedup_failed_call_is_not_replayed) {
    fixture fx{dedup_options{}};
    fx.state.failures_remaining.store(1);
    const built_request request = make_call(1, 1, make_key(6), true);

    dispatch_result first = run(fx.dispatch, request);
    CRPC_CHECK(first.dispatched.ok());
    CRPC_CHECK_EQ(rpc_code::unavailable, response_code(first));
    CRPC_CHECK_EQ(1, fx.state.calls.load());

    dispatch_result second = run(fx.dispatch, request);
    CRPC_CHECK(second.dispatched.ok());
    CRPC_CHECK_EQ(rpc_code::ok, response_code(second));
    CRPC_CHECK_EQ(2, fx.state.calls.load());
}

// 10. A replayed ONE_WAY duplicate is dropped silently; the side effect ran
// once and nobody waits for a response that will never come.
CRPC_TEST(dedup_one_way_duplicate_executes_once) {
    fixture fx{dedup_options{}};
    const built_request request = make_call(1, 1, make_key(7), true, /*one_way=*/true);

    dispatch_result first = run(fx.dispatch, request);
    CRPC_CHECK(first.dispatched.ok());
    CRPC_CHECK_FALSE(first.has_response);
    CRPC_CHECK_EQ(1, fx.state.calls.load());

    dispatch_result second = run(fx.dispatch, request);
    CRPC_CHECK(second.dispatched.ok());
    CRPC_CHECK_FALSE(second.has_response);
    CRPC_CHECK_EQ(1, fx.state.calls.load());

    const dedup_statistics stats = fx.dispatch.dedup().stats();
    CRPC_CHECK_EQ(1u, stats.claims_leader);
    CRPC_CHECK_EQ(0u, stats.claims_waiter);
}

// 11. A table saturated with in-flight entries degrades to bypass: the new key
// executes without dedup instead of hanging or growing memory.
CRPC_TEST(dedup_table_full_of_inflight_bypasses) {
    dedup_options options;
    options.capacity = 1;
    options.max_wait = 2000ms;
    fixture fx{options};
    fx.state.sleep_ms = 150;
    const built_request leader_request = make_call(1, 1, make_key(8), true);

    std::atomic<bool> leader_ok{false};
    auto leader = std::thread([&] {
        dispatch_result result = run(fx.dispatch, leader_request);
        leader_ok.store(result.dispatched.ok() && result.has_response, std::memory_order_release);
    });
    // Deterministic claim ordering: wait until the leader's handler is inside
    // its sleep, so its entry is in flight when the second key arrives.
    CRPC_CHECK(crpc_test::wait_for([&fx] { return fx.state.calls.load() >= 1; }, 2000));

    const built_request other = make_call(1, 1, make_key(9), true);
    const dispatch_result result = run(fx.dispatch, other);
    CRPC_CHECK(result.dispatched.ok());
    CRPC_CHECK(result.has_response);
    // The leader's handler plus the bypass execution.
    CRPC_CHECK_EQ(2, fx.state.calls.load());

    leader.join();
    CRPC_CHECK(leader_ok.load());
    const dedup_statistics stats = fx.dispatch.dedup().stats();
    CRPC_CHECK_EQ(1u, stats.claims_bypass);
}

// 12. A ONE_WAY duplicate that overlaps an in-flight leader must be DROPPED,
// not re-executed: a one-way frame has no response to wait for, so the second
// dispatch returns at once and the side effect runs exactly once.
CRPC_TEST(dedup_one_way_concurrent_duplicate_executes_once) {
    dedup_options options;
    options.max_wait = 5000ms;
    fixture fx{options};
    // Park the leader inside the handler until the duplicate has been tried.
    fx.state.gate_release.store(false, std::memory_order_release);
    const built_request request = make_call(1, 1, make_key(12), true, /*one_way=*/true);

    std::atomic<bool> leader_ok{false};
    auto leader = std::thread([&] {
        dispatch_result result = run(fx.dispatch, request);
        leader_ok.store(result.dispatched.ok() && !result.has_response,
                        std::memory_order_release);
    });
    CRPC_CHECK(crpc_test::wait_for(
        [&fx] { return fx.state.gate_entered.load(std::memory_order_acquire); }, 5000));
    CRPC_CHECK_EQ(1u, fx.dispatch.dedup().stats().claims_leader);

    std::atomic<bool> duplicate_done{false};
    dispatch_result duplicate_result;
    const auto duplicate_start = std::chrono::steady_clock::now();
    auto duplicate = std::thread([&] {
        duplicate_result = run(fx.dispatch, request);
        duplicate_done.store(true, std::memory_order_release);
    });
    // The duplicate cannot be suspended (there is no response) and must not
    // run the handler either (it is already in flight): it returns while the
    // leader is still parked, far below `max_wait`.
    const bool returned_in_flight =
        crpc_test::wait_for([&] { return duplicate_done.load(std::memory_order_acquire); },
                            1000);
    const auto duplicate_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                                  std::chrono::steady_clock::now() - duplicate_start)
                                  .count();
    fx.state.gate_release.store(true, std::memory_order_release);
    duplicate.join();
    leader.join();

    CRPC_CHECK(returned_in_flight);
    CRPC_CHECK(duplicate_ms < 1000);
    CRPC_CHECK(duplicate_result.dispatched.ok());
    CRPC_CHECK_FALSE(duplicate_result.has_response);
    CRPC_CHECK_FALSE(duplicate_result.handler_ran);
    CRPC_CHECK(leader_ok.load());
    CRPC_CHECK_EQ(1, fx.state.calls.load());

    const dedup_statistics stats = fx.dispatch.dedup().stats();
    CRPC_CHECK_EQ(1u, stats.claims_leader);
    CRPC_CHECK_EQ(0u, stats.claims_waiter);
}

// 13. Erasing a completed-but-uncached entry while duplicates are still
// suspended must not free the node (and its condition_variable): the entry is
// unlinked from the index and freed by the last waiter's exit. Under ASan the
// old code reports a heap-use-after-free in the waiter's predicate read.
CRPC_TEST(dedup_entry_erase_does_not_free_suspended_waiters) {
    dedup_options options;
    options.entry_ttl = 60000ms;
    options.max_wait = 30000ms;
    // The 8-byte payload would fit, but `ok=false` forces an uncached
    // tombstone, so a third claim of the same key erases the entry.
    options.max_cached_bytes = 8;
    dedup_table table{options};

    const std::size_t waiters_per_round = 8;
    const unsigned rounds = 20;
    std::atomic<int> served{0};
    std::atomic<int> unexpected{0};
    const std::byte payload[8] = {std::byte{1}, std::byte{2}, std::byte{3}, std::byte{4},
                                  std::byte{5}, std::byte{6}, std::byte{7}, std::byte{8}};

    for (unsigned round = 0; round < rounds; ++round) {
        const call_id key = make_key(static_cast<unsigned char>(40 + round));
        const auto now = std::chrono::steady_clock::now();
        // `far` is a macro in the Windows SDK headers that MSVC pulls in,
        // so the deadline local cannot use that name.
        const auto wait_until = now + 30s;
        auto leader = table.claim(key, 1, 1, now, wait_until, nullptr, true);
        CRPC_CHECK(leader.is_leader());

        const u64 base_waiters = table.stats().claims_waiter;
        std::vector<std::thread> waiters;
        waiters.reserve(waiters_per_round);
        for (std::size_t i = 0; i < waiters_per_round; ++i) {
            waiters.emplace_back([&] {
                auto outcome = table.claim(key, 1, 1, std::chrono::steady_clock::now(),
                                           wait_until, nullptr, true);
                if (outcome.state() == dedup_table::lease::action::served) {
                    served.fetch_add(1, std::memory_order_acq_rel);
                } else {
                    unexpected.fetch_add(1, std::memory_order_acq_rel);
                }
            });
        }
        const bool all_suspended = crpc_test::wait_for(
            [&table, base_waiters] {
                return table.stats().claims_waiter >= base_waiters + waiters_per_round;
            },
            5000);

        // Uncacheable completion, then a third claim of the same key: the
        // erased node must outlive every waiter suspended on it.
        leader.complete(crpc::span<const std::byte>(payload, sizeof(payload)),
                        /*ok=*/false, rpc_code::unavailable);
        auto third = table.claim(key, 1, 1, std::chrono::steady_clock::now(),
                                 std::chrono::steady_clock::now() + 30s, nullptr, true);
        CRPC_CHECK(third.is_leader());
        third.complete_failed();

        for (auto& waiter : waiters) {
            waiter.join();
        }
        CRPC_CHECK(all_suspended);
        CRPC_CHECK_EQ(std::size_t{0}, static_cast<std::size_t>(unexpected.load()));
    }

    const dedup_statistics stats = table.stats();
    CRPC_CHECK_EQ(static_cast<std::size_t>(waiters_per_round * rounds),
                  static_cast<std::size_t>(served.load()));
    CRPC_CHECK_EQ(0u, stats.waiters_expired);
    CRPC_CHECK_EQ(0u, stats.waiters_abandoned);
    CRPC_CHECK_EQ(static_cast<std::size_t>(waiters_per_round * rounds), stats.waiters_woken);
    // Each round's re-claim leaves one completed (uncached) tombstone; the
    // suspended node itself must not survive its last waiter (ASan/leak gate).
    CRPC_CHECK_EQ(static_cast<std::size_t>(rounds), stats.entries);
}

// --- server wiring ------------------------------------------------------------

struct gate_state {
    std::atomic<int> calls{0};
    std::atomic<bool> release{false};
    std::atomic<bool> entered{false};
};

status gated_handler(void* self, const call_envelope&, crpc::span<const std::byte> body,
                     buffer& response, call_context&) {
    auto* state = static_cast<gate_state*>(self);
    state->calls.fetch_add(1, std::memory_order_acq_rel);
    state->entered.store(true, std::memory_order_release);
    while (!state->release.load(std::memory_order_acquire)) {
        std::this_thread::yield();
    }
    return response.append(body) ? status{} : status{rpc_code::encode_error};
}

// 12. End to end: two clients presenting the same call_id to a real server;
// the second receives the cached response without a second execution.
CRPC_TEST(server_dedup_replays_cached_response) {
    crpc::inproc_backend backend;
    gate_state state;
    // The gate stays open here: no in-flight window is needed for the
    // sequential replay path (test 13 exercises the gated one).
    state.release.store(true, std::memory_order_release);

    crpc::server::builder sb;
    sb.add_listener(crpc::endpoint::inproc("dedup-replay"), backend);
    sb.add_service(1, "svc");
    sb.add_raw_method(1, 1, "op", &gated_handler, &state);
    auto srv = sb.build();
    CRPC_CHECK(srv != nullptr);
    if (!srv) {
        return;
    }
    CRPC_CHECK(srv->start().ok());

    crpc::runtime_options ro;
    ro.start_handler_pool = false;
    crpc::runtime shard(ro);
    shard.start_thread();

    auto make_client = [&](const char* name) {
        crpc::client::builder cb;
        cb.add_endpoint(crpc::endpoint::inproc(name), backend);
        cb.pool_size(1);
        cb.default_deadline(5s);
        cb.on_shard(shard);
        return cb.build();
    };
    auto first = make_client("dedup-replay");
    auto second = make_client("dedup-replay");
    if (!first || !second) {
        if (first) {
            first->close();
        }
        if (second) {
            second->close();
        }
        srv->stop();
        shard.stop();
        shard.join();
        return;
    }

    // The same explicit R6 triple on both calls: this is what a client that
    // reuses its key across a reconnect looks like on the wire.
    const call_id key = make_key(10);
    const auto call_once = [&](crpc::client& client) {
        auto stub = client.service<std::string, std::string>(1, 1);
        crpc::rpc::call_context ctx;
        ctx.idempotent = true;
        ctx.has_idempotency_key = true;
        ctx.idempotency = key;
        auto started = stub.call(std::string("payload"), ctx);
        if (!started.ok()) {
            return crpc::rpc::rpc_result<std::string>(rpc_error(started.code(), "start failed"));
        }
        return started.value().get();
    };

    const crpc::rpc::rpc_result<std::string> first_result = call_once(*first);
    CRPC_CHECK(first_result.ok());
    CRPC_CHECK_EQ(1, state.calls.load());

    const crpc::rpc::rpc_result<std::string> second_result = call_once(*second);
    CRPC_CHECK(second_result.ok());
    if (first_result.ok() && second_result.ok()) {
        CRPC_CHECK_EQ(first_result.value(), second_result.value());
    }
    CRPC_CHECK_EQ(1, state.calls.load());

    first->close();
    second->close();
    srv->stop();
    shard.stop();
    shard.join();
}

// 13. Server wiring: a duplicate suspended on shard B while the original runs
// on shard A ends with an explicit error when its connection closes.
CRPC_TEST(server_dedup_abandons_suspended_duplicate_on_disconnect) {
    crpc::inproc_backend backend;
    gate_state state;

    crpc::server::builder sb;
    sb.add_listener(crpc::endpoint::inproc("dedup-abandon"), backend);
    sb.add_service(1, "svc");
    sb.add_raw_method(1, 1, "op", &gated_handler, &state);
    sb.shards(2);
    auto srv = sb.build();
    CRPC_CHECK(srv != nullptr);
    if (!srv) {
        return;
    }
    CRPC_CHECK(srv->start().ok());

    crpc::runtime_options ro;
    ro.start_handler_pool = false;
    crpc::runtime shard(ro);
    shard.start_thread();

    auto make_client = [&](const char* name) {
        crpc::client::builder cb;
        cb.add_endpoint(crpc::endpoint::inproc(name), backend);
        cb.pool_size(1);
        cb.default_deadline(5s);
        cb.on_shard(shard);
        return cb.build();
    };
    auto leader_client = make_client("dedup-abandon");
    auto follower_client = make_client("dedup-abandon");
    if (!leader_client || !follower_client) {
        if (leader_client) {
            leader_client->close();
        }
        if (follower_client) {
            follower_client->close();
        }
        srv->stop();
        shard.stop();
        shard.join();
        return;
    }

    const call_id key = make_key(11);
    const auto call_once = [&](crpc::client& client) {
        auto stub = client.service<std::string, std::string>(1, 1);
        crpc::rpc::call_context ctx;
        ctx.idempotent = true;
        ctx.has_idempotency_key = true;
        ctx.idempotency = key;
        auto started = stub.call(std::string("payload"), ctx);
        if (!started.ok()) {
            return crpc::rpc::rpc_result<std::string>(rpc_error(started.code(), "start failed"));
        }
        return started.value().get();
    };

    std::atomic<bool> leader_done{false};
    crpc::rpc::rpc_result<std::string> leader_result(
        rpc_error(rpc_code::canceled, "leader call did not run"));
    auto leader = std::thread([&] {
        leader_result = call_once(*leader_client);
        leader_done.store(true, std::memory_order_release);
    });
    CRPC_CHECK(crpc_test::wait_for([&state] { return state.entered.load(); }, 3000));

    std::atomic<bool> follower_done{false};
    auto follower = std::thread([&] {
        (void)call_once(*follower_client);
        follower_done.store(true, std::memory_order_release);
    });
    // Wait until the server holds both calls, then close the follower's
    // connection. A flat 200 ms sleep was a bet on how long the follower
    // takes to reach dispatch, and on a loaded machine it lost: the close
    // arrived before the request was even handled, so `requests_handled`
    // was 1 instead of 2. `in_flight_calls` is the server's own record that
    // both jobs were admitted.
    CRPC_CHECK(crpc_test::wait_for(
        [&srv] { return srv->stats().in_flight_calls >= 2; }, 5000));
    follower_client->close();

    state.release.store(true, std::memory_order_release);
    CRPC_CHECK(crpc_test::wait_for([&] { return leader_done.load() && follower_done.load(); },
                                   5000));

    leader.join();
    follower.join();
    CRPC_CHECK(leader_result.ok());
    CRPC_CHECK_EQ(1, state.calls.load());
    // Both requests were handled (one executed, one abandoned) and the server
    // is still healthy afterwards.
    //
    // `requests_handled` is incremented at the *end* of `handle_request`, and
    // for the follower that end comes after its connection was closed and the
    // duplicate was abandoned -- so it can still read 1 when both client-side
    // calls have already returned. Asserting the snapshot right after `join()`
    // therefore failed intermittently (2 in 6 runs under load). Wait for the
    // server to finish the second request, then assert the exact count.
    CRPC_CHECK(crpc_test::wait_for(
        [&srv] { return srv->stats().requests_handled >= 2; }, 5000));
    CRPC_CHECK_EQ(2u, srv->stats().requests_handled);

    leader_client->close();
    srv->stop();
    shard.stop();
    shard.join();
}

// 14. A method-bulkhead rejection is a failed leader completion: its entry is
// NOT retained, so a later same-key call becomes a fresh leader and re-runs the
// handler instead of replaying a stale failure. This pins the public-API,
// sequential shape of the fix in dispatcher.cpp (completion.code=overload on
// the `enter()`-failed branch): the failed entry must not poison later calls.
//
// Scope note: this is deliberately a SEQUENTIAL test. The narrow path this fix
// actually targets -- a payload-less ONE_WAY failed leader with a *suspended*
// response-wanting duplicate reading its replay_code -- has a microsecond
// window with no blocking point in stock code and is not deterministically
// reachable through the public API alone. It is covered by the SEH-wrapped
// timing-instrumentation probe in the execution report (W5). Do not mistake
// this sequential case for narrow-path coverage.
CRPC_TEST(dedup_bulkhead_rejected_leader_is_not_retained_and_reruns) {
    dedup_options options;
    options.max_wait = 2000ms;
    service_registry registry;
    handler_state state;
    dispatcher dispatch{registry, options};
    CRPC_CHECK(registry.register_service(1, "svc").ok());
    method_options method;
    method.max_concurrency = 1;
    CRPC_CHECK(registry.register_method(1, 1, "op", &counting_handler, &state, method).ok());
    CRPC_CHECK(registry.freeze().ok());

    // A(K1) parks inside the handler, holding the sole bulkhead slot.
    state.gate_release.store(false, std::memory_order_release);
    const built_request a = make_call(1, 1, make_key(12), true);
    std::atomic<bool> a_done{false};
    std::thread ta([&] {
        (void)run(dispatch, a);
        a_done.store(true, std::memory_order_release);
    });
    CRPC_CHECK(crpc_test::wait_for([&state] { return state.gate_entered.load(); }, 3000));

    // C(K2) becomes leader but the bulkhead is full: enter() fails and the
    // dispatcher answers overload. Because the request wants a response, the
    // overload frame is encoded into the payload (respond_error), so this call
    // surfaces overload directly -- independent of completion.code.
    const built_request c = make_call(1, 1, make_key(13), true);
    const dispatch_result rejected = run(dispatch, c);
    CRPC_CHECK(rejected.dispatched.ok());
    CRPC_CHECK_EQ(rpc_code::overload, response_code(rejected));
    CRPC_CHECK_FALSE(rejected.handler_ran);

    state.gate_release.store(true, std::memory_order_release);
    ta.join();
    CRPC_CHECK(a_done.load());

    // The failed leader was not retained: a sequential retry with the same key
    // must claim a fresh leader and run the handler again, ending in ok rather
    // than replaying the earlier overload/canceled failure.
    const dispatch_result retry = run(dispatch, c);
    CRPC_CHECK(retry.dispatched.ok());
    CRPC_CHECK_EQ(rpc_code::ok, response_code(retry));
    CRPC_CHECK(retry.handler_ran);
    CRPC_CHECK_EQ(2, state.calls.load());

    const dedup_statistics stats = dispatch.dedup().stats();
    // A(K1), the rejected C(K2) and the re-running retry each claim a leader;
    // none became a replay because the failed entry was never retained.
    CRPC_CHECK_EQ(3u, stats.claims_leader);
    CRPC_CHECK_EQ(0u, stats.claims_replay);
}

// 15. waiters_total_ conservation across every claim outcome. The dedicated
// counter must mirror exactly the number of live waiter records: it rises once
// per push (:146) and falls once per swap-and-pop (:158-165), and every outcome
// (abandoned / served / expired / refused / one-way duplicate) must leave it
// back at zero. The `abandon` fast path depends on this being exact -- a leak
// would keep doing the O(N) scan, a premature drop could skip a real wakeup.
CRPC_TEST(dedup_waiters_total_conservation_across_outcomes) {
    dedup_options options;
    options.max_wait = 30000ms;
    options.entry_ttl = 60000ms;
    dedup_table table{options};
    const std::size_t waiters_per_round = 6;

    const auto suspend = [&](const call_id& key, const void* wait_key,
                             std::vector<std::thread>& threads) {
        const u64 base = table.stats().claims_waiter;
        for (std::size_t i = 0; i < waiters_per_round; ++i) {
            threads.emplace_back([&, wait_key] {
                auto outcome = table.claim(key, 1, 1, std::chrono::steady_clock::now(),
                                           std::chrono::steady_clock::now() + 30s,
                                           wait_key, true);
                (void)outcome;
            });
        }
        CRPC_CHECK(crpc_test::wait_for(
            [&table, base, wr = waiters_per_round] {
                return table.stats().claims_waiter >= base + wr;
            },
            5000));
        CRPC_CHECK_EQ(waiters_per_round, table.debug_waiters_total());
    };
    const auto join_all = [](std::vector<std::thread>& threads) {
        for (auto& t : threads) {
            t.join();
        }
        threads.clear();
    };

    // Round 1: abandoned. Waiters are marked but their records leave only when
    // the woken thread unwinds, so the count returns to zero strictly after join.
    {
        const call_id key = make_key(60);
        int conn = 0;
        auto leader = table.claim(key, 1, 1, std::chrono::steady_clock::now(),
                                  std::chrono::steady_clock::now() + 30s, nullptr, true);
        CRPC_CHECK(leader.is_leader());
        std::vector<std::thread> threads;
        suspend(key, &conn, threads);
        // All waiters on this key share the connection identity; abandon ends
        // every one of them and the counter drains only after they unwind.
        CRPC_CHECK_EQ(waiters_per_round, table.abandon(&conn));
        join_all(threads);
        CRPC_CHECK_EQ(std::size_t{0}, table.debug_waiters_total());
    }

    // Round 2: served by the leader's completion.
    {
        const call_id key = make_key(61);
        auto leader = table.claim(key, 1, 1, std::chrono::steady_clock::now(),
                                  std::chrono::steady_clock::now() + 30s, nullptr, true);
        CRPC_CHECK(leader.is_leader());
        std::vector<std::thread> threads;
        suspend(key, nullptr, threads);
        const std::byte payload[1] = {std::byte{0x7F}};
        leader.complete(crpc::span<const std::byte>(payload, 1), true, rpc_code::ok);
        join_all(threads);
        CRPC_CHECK_EQ(std::size_t{0}, table.debug_waiters_total());
    }

    // Round 3: expired on the wait bound (no completion, no abandon).
    {
        const call_id key = make_key(62);
        auto leader = table.claim(key, 1, 1, std::chrono::steady_clock::now(),
                                  std::chrono::steady_clock::now() + 30s, nullptr, true);
        CRPC_CHECK(leader.is_leader());
        const std::uint64_t base = table.stats().claims_waiter;
        std::vector<std::thread> threads;
        for (std::size_t i = 0; i < waiters_per_round; ++i) {
            threads.emplace_back([&] {
                auto outcome = table.claim(key, 1, 1, std::chrono::steady_clock::now(),
                                           std::chrono::steady_clock::now() + 20ms,
                                           nullptr, true);
                (void)outcome;
            });
        }
        CRPC_CHECK(crpc_test::wait_for(
            [&table, base, wr = waiters_per_round] {
                return table.stats().claims_waiter >= base + wr;
            },
            5000));
        CRPC_CHECK_EQ(waiters_per_round, table.debug_waiters_total());
        join_all(threads);
        CRPC_CHECK_EQ(std::size_t{0}, table.debug_waiters_total());
        leader.complete_failed();
    }

    // Snapshot before round 4: the immediate refusal below is recorded in
    // waiters_expired by stock code (dedup.cpp:140) without ever pushing a
    // waiter, so it must not enter the pushed-waiter conservation identity.
    const dedup_statistics stats = table.stats();

    // Round 4: a refused duplicate (wait_deadline already gone) and a one-way
    // duplicate never push a waiter, so the counter must stay at zero.
    {
        const call_id key = make_key(63);
        auto leader = table.claim(key, 1, 1, std::chrono::steady_clock::now(),
                                  std::chrono::steady_clock::now() + 30s, nullptr, true);
        CRPC_CHECK(leader.is_leader());
        const auto now = std::chrono::steady_clock::now();
        auto refused = table.claim(key, 1, 1, now, now - 1s, nullptr, true);
        CRPC_CHECK(refused.state() == dedup_table::lease::action::expired);
        auto one_way = table.claim(key, 1, 1, now, now + 30s, nullptr, false);
        CRPC_CHECK(one_way.state() == dedup_table::lease::action::duplicate);
        CRPC_CHECK_EQ(std::size_t{0}, table.debug_waiters_total());
        leader.complete_failed();
    }

    // Every waiter that was ever pushed reached exactly one terminal outcome;
    // none is left suspended and no counter leaked.
    CRPC_CHECK_EQ(std::size_t{0}, table.debug_waiters_total());
    CRPC_CHECK_EQ(stats.claims_waiter,
                  stats.waiters_abandoned + stats.waiters_woken + stats.waiters_expired);
}

// 16. The abandon fast path is O(1) when no duplicate is suspended. Fill the
// table with many in-flight leaders (max_wait=0, so no waiter can ever exist),
// then time many `abandon` calls. With the early return this is a lock acquire
// plus one integer load; without it each call scans the whole table. The bound
// is deliberately generous (orders of magnitude above the O(1) cost) so it is
// a trend gate, not a CI-hard performance threshold (see report W5).
CRPC_TEST(dedup_abandon_fast_path_skips_full_scan) {
    dedup_options options;
    options.capacity = 16000;
    options.max_wait = std::chrono::milliseconds{0};
    options.entry_ttl = 60000ms;
    dedup_table table{options};
    constexpr std::size_t kEntries = 8000;
    constexpr int kIters = 300;

    std::vector<dedup_table::lease> leaders;
    leaders.reserve(kEntries);
    const auto now = std::chrono::steady_clock::now();
    for (std::size_t i = 0; i < kEntries; ++i) {
        leaders.push_back(table.claim(make_key(static_cast<unsigned char>(i % 200)),
                                      1, static_cast<u64>(i / 200 + 1), now, now + 30s,
                                      nullptr, true));
    }
    CRPC_CHECK_EQ(std::size_t{0}, table.debug_waiters_total());
    const auto stats_before = table.stats();
    CRPC_CHECK(stats_before.entries >= kEntries);

    int connection = 0;
    const auto start = std::chrono::steady_clock::now();
    for (int i = 0; i < kIters; ++i) {
        // The key never matches any waiter (there are none); a correct fast path
        // returns before touching a single entry.
        CRPC_CHECK_EQ(std::size_t{0}, table.abandon(&connection));
    }
    const auto elapsed = std::chrono::steady_clock::now() - start;
    const auto micros = std::chrono::duration_cast<std::chrono::microseconds>(elapsed).count();
    // O(1): tens of microseconds for the whole loop. O(N) scan of 8000 entries
    // over 300 calls: tens of milliseconds. 5000us separates them by >100x.
    CRPC_CHECK(micros < 5000);
    CRPC_CHECK_EQ(std::size_t{0}, table.debug_waiters_total());
}

// 17. Concurrent stress: many waiters across several keys, with one abandon
// matching only one connection. Every waiter must reach a terminal outcome (no
// lost wakeup) and the counter must come back to exactly zero.
CRPC_TEST(dedup_concurrent_waiters_conserve_under_stress) {
    dedup_options options;
    options.capacity = 64;
    options.max_wait = 30000ms;
    dedup_table table{options};
    constexpr std::size_t kLeaders = 8;
    constexpr std::size_t kWaiters = 10;
    int target_conn = 0;
    int other_conn = 0;

    std::vector<dedup_table::lease> leaders;
    std::vector<std::thread> waiters;
    std::atomic<int> terminal{0};
    const u64 base = table.stats().claims_waiter;
    for (std::size_t k = 0; k < kLeaders; ++k) {
        const call_id key = make_key(static_cast<unsigned char>(70 + k));
        auto leader = table.claim(key, 1, 1, std::chrono::steady_clock::now(),
                                  std::chrono::steady_clock::now() + 30s, nullptr, true);
        CRPC_CHECK(leader.is_leader());
        leaders.push_back(std::move(leader));
        const bool is_target = (k == 0);
        for (std::size_t i = 0; i < kWaiters; ++i) {
            waiters.emplace_back([&, key, is_target] {
                const void* wk = is_target ? static_cast<const void*>(&target_conn)
                                           : static_cast<const void*>(&other_conn);
                auto outcome = table.claim(key, 1, 1, std::chrono::steady_clock::now(),
                                           std::chrono::steady_clock::now() + 30s, wk, true);
                const auto st = outcome.state();
                if (st == dedup_table::lease::action::abandoned ||
                    st == dedup_table::lease::action::served ||
                    st == dedup_table::lease::action::expired) {
                    terminal.fetch_add(1, std::memory_order_acq_rel);
                }
            });
        }
    }
    const std::size_t expected = kLeaders * kWaiters;
    CRPC_CHECK(crpc_test::wait_for(
        [&table, base] { return table.stats().claims_waiter >= base + expected; },
        5000));
    CRPC_CHECK_EQ(expected, table.debug_waiters_total());

    // Only the target connection's waiters are abandoned; publish the rest so
    // every waiter has a wakeup source and none hangs to its deadline.
    CRPC_CHECK_EQ(kWaiters, table.abandon(&target_conn));
    for (auto& leader : leaders) {
        const std::byte payload[1] = {std::byte{0x11}};
        leader.complete(crpc::span<const std::byte>(payload, 1), true, rpc_code::ok);
    }
    for (auto& w : waiters) {
        w.join();
    }
    CRPC_CHECK_EQ(expected, static_cast<std::size_t>(terminal.load()));
    CRPC_CHECK_EQ(std::size_t{0}, table.debug_waiters_total());
    const dedup_statistics stats = table.stats();
    CRPC_CHECK_EQ(std::size_t{0}, stats.waiters_expired);
    CRPC_CHECK_EQ(stats.claims_waiter,
                  stats.waiters_abandoned + stats.waiters_woken + stats.waiters_expired);
}

CRPC_TEST_MAIN()
