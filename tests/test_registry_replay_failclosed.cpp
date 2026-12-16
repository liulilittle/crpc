// CRPC -- C3[P2] regression: set_raft must fail closed when state-machine
// replay fails, across every production on_* handler entry point.
//
// Root cause: set_raft() (registry_service.cpp:1191-1198) used `(void)replayed`
// to discard the status of apply_committed(). In production registryd never
// calls start(): it attaches raft via set_raft() and registers the ten on_*
// handlers directly on the server, so the discard point was the only attach
// replay and recovery failure was unobservable.
//
// Fix under test: set_raft() records replay failure in the private impl; a
// private helper at the top of each of the ten on_* handlers returns
// failed_precondition("registry: state-machine replay failed") when replay
// failed. The signature of set_raft stays void (zero ABI change).
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <type_traits>
#include <vector>

#include "test_framework.hpp"

#include <crpc/cluster/kv_store.hpp>
#include <crpc/cluster/raft_node.hpp>
#include <crpc/cluster/registry_log.hpp>
#include <crpc/cluster/registry_service.hpp>
#include <crpc/cluster/registry_wire.hpp>
#include <crpc/error.hpp>
#include <crpc/fs/temp.hpp>

namespace cl = crpc::cluster;
namespace fs = crpc::fs;
using namespace std::chrono_literals;

namespace {

crpc::u64 fnv1a(const std::string& value) {
    crpc::u64 hash = 1469598103934665603ull;
    for (const char c : value) {
        hash ^= static_cast<unsigned char>(c);
        hash *= 1099511628211ull;
    }
    return hash;
}

struct manual_clock {
    cl::monotonic_clock::time_point now{};
    void advance(std::chrono::milliseconds delta) { now += delta; }
};

cl::monotonic_clock::time_point manual_now(void* context) noexcept {
    return static_cast<manual_clock*>(context)->now;
}

cl::monotonic_clock make_clock(manual_clock& clock) noexcept {
    return cl::monotonic_clock{&manual_now, &clock};
}

// A single-node raft whose commit index is 1 and whose one committed entry is
// an undecodable payload (a lone 0xFF). This is the exact real failure the
// double audit used: apply_committed() returns decode_error (code 15) and the
// apply cursor does not advance. log/clock/raft outlive the caller's service.
struct bad_raft_harness {
    fs::temp_dir state_dir;
    manual_clock clock;
    std::unique_ptr<cl::memory_registry_log> log;
    std::unique_ptr<cl::raft_node> raft;

    explicit bad_raft_harness(const fs::path& parent) {
        auto created = fs::temp_dir::create(parent, "c3-badraft-");
        if (created.ok()) {
            state_dir = std::move(created).value();
        }
        log = std::make_unique<cl::memory_registry_log>();
        cl::raft_config config;
        config.node_id = "n1";
        config.election_timeout_min = 10ms;
        config.election_timeout_max = 10ms;
        config.heartbeat_interval = 5ms;
        raft = std::make_unique<cl::raft_node>(
            config, *log, state_dir.native(), make_clock(clock));
    }

    bool commit_bad_entry() {
        if (!raft->start().ok()) {
            return false;
        }
        clock.advance(20ms);
        raft->tick();
        std::vector<std::byte> bad{std::byte{0xFF}};
        const auto proposed = raft->propose(
            crpc::span<const std::byte>(bad.data(), bad.size()));
        return proposed.ok() && raft->commit_index() >= 1;
    }
};

cl::registry_service_config base_config(const fs::path& state_dir, cl::kv_store* kv) {
    cl::registry_service_config config;
    config.state_dir = state_dir;
    config.listen = crpc::endpoint{};
    config.backend = nullptr;
    config.kv = kv;
    // A valid bearer token with a seed rule, so a healthy handler that reaches
    // ACL checking with a well-formed body is not denied for unrelated reasons.
    cl::acl_rule rule;
    rule.token_hash = fnv1a("token-A");
    rule.principal_id = "p-A";
    rule.write_prefixes.push_back("");
    rule.read_prefixes.push_back("");
    rule.admin = true;
    config.acl.push_back(rule);
    return config;
}

bool is_replay_fail_closed(const crpc::status& status) {
    return status.code() == crpc::rpc_code::failed_precondition &&
           status.message().find("state-machine replay failed") != std::string::npos;
}

constexpr crpc::u64 k_methods[] = {
    cl::registry_method_register,   cl::registry_method_deregister,
    cl::registry_method_set_state,  cl::registry_method_query,
    cl::registry_method_next_fence, cl::registry_method_ping,
    cl::registry_method_kv_get,     cl::registry_method_kv_put,
    cl::registry_method_kv_cas,     cl::registry_method_kv_delete,
};

const char* method_name(crpc::u64 method) {
    switch (method) {
    case cl::registry_method_register: return "register";
    case cl::registry_method_deregister: return "deregister";
    case cl::registry_method_set_state: return "set_state";
    case cl::registry_method_query: return "query";
    case cl::registry_method_next_fence: return "next_fence";
    case cl::registry_method_ping: return "ping";
    case cl::registry_method_kv_get: return "kv_get";
    case cl::registry_method_kv_put: return "kv_put";
    case cl::registry_method_kv_cas: return "kv_cas";
    case cl::registry_method_kv_delete: return "kv_delete";
    default: return "unknown";
    }
}

} // namespace

// A path: production registryd order -- prepare() with raft still null, then
// set_raft(&raft). Replay failure must be surfaced via replay_ok() and every
// production handler must fail closed.
CRPC_TEST(c3_set_raft_surfaces_replay_failure_and_all_handlers_fail_closed) {
    auto root = fs::temp_dir::create();
    CRPC_REQUIRE(root.ok());
    bad_raft_harness raft_harness(root.value().native());
    CRPC_REQUIRE(raft_harness.commit_bad_entry());

    cl::kv_store kv;
    cl::registry_service_config config =
        base_config(raft_harness.state_dir.native(), &kv);
    // config.raft intentionally left null (the production prepare() order).
    cl::registry_service service(std::move(config));
    crpc::server::builder builder;
    const crpc::status prepared = service.prepare(builder);
    CRPC_REQUIRE(prepared.ok());
    CRPC_CHECK(service.replay_ok());

    service.set_raft(raft_harness.raft.get());

    CRPC_CHECK_FALSE(service.replay_ok());

    const crpc::span<const std::byte> empty;
    for (crpc::u64 method : k_methods) {
        crpc::buffer response;
        const crpc::status dispatched = service.dispatch(method, empty, response);
        if (!is_replay_fail_closed(dispatched)) {
            std::fprintf(stderr,
                         "  handler %s did not fail closed: code=%d msg=%s\n",
                         method_name(method), static_cast<int>(dispatched.code()),
                         dispatched.message().c_str());
        }
        CRPC_CHECK(is_replay_fail_closed(dispatched));
    }
}

// B path: raft attached BEFORE prepare(). prepare() already propagates the
// same decode failure (code 15). This is the control proving the failure is
// real and reproducible, not an artifact of the test harness.
CRPC_TEST(c3_prepare_propagates_same_replay_failure_when_raft_preattached) {
    auto root = fs::temp_dir::create();
    CRPC_REQUIRE(root.ok());
    bad_raft_harness raft_harness(root.value().native());
    CRPC_REQUIRE(raft_harness.commit_bad_entry());

    cl::kv_store kv;
    cl::registry_service_config config =
        base_config(raft_harness.state_dir.native(), &kv);
    config.raft = raft_harness.raft.get();
    cl::registry_service service(std::move(config));
    crpc::server::builder builder;
    const crpc::status prepared = service.prepare(builder);
    CRPC_CHECK_FALSE(prepared.ok());
    CRPC_CHECK_EQ(static_cast<int>(crpc::rpc_code::decode_error),
                  static_cast<int>(prepared.code()));
}

// Healthy path: a service whose replay succeeds must not be failed closed.
// With an empty body each handler reaches its own decode gate and returns
// decode_error (15), never the replay failure signature. This proves the
// fail-closed check at the top of every handler is pass-through on success.
CRPC_TEST(c3_successful_replay_leaves_all_handlers_operational) {
    auto root = fs::temp_dir::create();
    CRPC_REQUIRE(root.ok());
    auto state = fs::temp_dir::create(root.value().native(), "c3-healthy-");
    CRPC_REQUIRE(state.ok());

    cl::kv_store kv;
    cl::registry_service_config config = base_config(state.value().native(), &kv);
    cl::registry_service service(std::move(config));
    crpc::server::builder builder;
    CRPC_REQUIRE(service.prepare(builder).ok());
    CRPC_CHECK(service.replay_ok());

    const crpc::span<const std::byte> empty;
    for (crpc::u64 method : k_methods) {
        crpc::buffer response;
        const crpc::status dispatched = service.dispatch(method, empty, response);
        if (is_replay_fail_closed(dispatched)) {
            std::fprintf(stderr, "  handler %s was wrongly failed closed\n",
                         method_name(method));
        }
        CRPC_CHECK_FALSE(is_replay_fail_closed(dispatched));
        CRPC_CHECK_EQ(static_cast<int>(crpc::rpc_code::decode_error),
                      static_cast<int>(dispatched.code()));
    }
}

// Zero ABI: the public set_raft signature is unchanged and the class stays a
// single-pointer pimpl (the new replay-failure flag lives in the private impl).
CRPC_TEST(c3_zero_abi_signature_and_size_unchanged) {
    static_assert(std::is_same_v<decltype(&cl::registry_service::set_raft),
                                 void (cl::registry_service::*)(cl::raft_node*)>,
                  "set_raft must keep its void signature");
    static_assert(sizeof(cl::registry_service) == sizeof(void*),
                  "registry_service must stay a single-pointer pimpl");
    CRPC_CHECK(sizeof(cl::registry_service) == sizeof(void*));
}

CRPC_TEST_MAIN()
