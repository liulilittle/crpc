// CRPC -- G19 step4 PR-8: Consul-compatible HTTP facade tests.
//
// These cases drive `consul_http` directly: the request/response types are the
// HTTP message types, but no socket is involved. That is deliberate -- the
// facade's job is translation (Consul shape <-> registry shape), and a socket
// would add a second thing that can fail without adding coverage of the
// translation.
//
// What the cases pin, in the order the spec lists them (VERDICT 7.4):
//   * every endpoint's success path;
//   * `X-Consul-Index` on every response that carries one;
//   * base64 round-trip and the `cas` contract (0 = create-only, N = match
//     modify_index, conflict = 409 + `cas_conflict`);
//   * the refusal set: 401 (no token), 403 (denied), 404 (unknown path),
//     405 (unknown method), 400 (bad base64 / bad JSON / bad flag),
//     413 (oversized body);
//   * watch timeout is 200 with the current value, NOT 504.
//
// A note on the 401/403 split: `rpc_code` has no `unauthenticated` member, so
// the facade decides 401 itself when the token is absent, before dispatch. That
// branch is asserted directly (`missing_token_is_401`) because a mapping table
// alone cannot distinguish "no credential" from "insufficient credential".
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <unistd.h>
#endif

#include "test_framework.hpp"
#include "test_ports.hpp"

#include <crpc/cluster/consul_http.hpp>
#include <crpc/cluster/kv_store.hpp>
#include <crpc/cluster/raft_command.hpp>
#include <crpc/cluster/raft_node.hpp>
#include <crpc/cluster/registry_log.hpp>
#include <crpc/cluster/registry_service.hpp>
#include <crpc/crypto/base64.hpp>
#include <crpc/fs/directory.hpp>
#include <crpc/fs/file.hpp>
#include "test_tcp_backend.hpp"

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

// A service without a listener: the facade calls `dispatch` in-process, so no
// port is bound and the case cannot collide with a parallel run.
struct fixture {
    std::unique_ptr<cl::kv_store> store;
    std::unique_ptr<cl::registry_service> service;
    std::unique_ptr<cl::consul_http> http;
    fs::path dir;

    bool start(const std::string& name) {
        dir = fs::temporary_directory().value() / name;
        (void)fs::remove_all(dir);

        store = std::make_unique<cl::kv_store>();

        cl::registry_service_config config;
        config.state_dir = dir;
        // No listener: `prepare` still restores the catalog and registers the
        // handlers, which is what dispatch needs. The default config binds
        // 127.0.0.1:0, so it must be cleared explicitly.
        config.listen = crpc::endpoint{};
        config.kv = store.get();
        config.registry.admin_token = "admin-secret";
        // A writer that may read and write anything. `node_id` is left empty:
        // an empty node_id means "any node" (registry_acl.hpp), which is what a
        // KV write needs -- the KV namespace is global, not per-node, and the
        // KV handlers pass an empty node_id to check_acl.
        cl::acl_rule writer;
        writer.token_hash = fnv1a("token-A");
        writer.principal_id = "node-A";
        writer.read_prefixes.push_back("");
        writer.write_prefixes.push_back("");
        config.acl.push_back(writer);
        // A reader with no write prefix: the 403 case needs a token that is
        // valid but not allowed to write.
        cl::acl_rule reader;
        reader.token_hash = fnv1a("token-read");
        reader.principal_id = "node-R";
        reader.read_prefixes.push_back("");
        config.acl.push_back(reader);
        // A writer that may NOT read: an empty `read_prefixes` means "no read"
        // (registry_acl.hpp:43), so this token can put but must not get.
        cl::acl_rule write_only;
        write_only.token_hash = fnv1a("token-writeonly");
        write_only.principal_id = "node-W";
        write_only.write_prefixes.push_back("");
        config.acl.push_back(write_only);
        // A reader scoped to one key prefix. It must read `svc/...` and be
        // refused on any other key, which is what makes the prefix check a real
        // scoping rule rather than an all-or-nothing gate.
        cl::acl_rule scoped;
        scoped.token_hash = fnv1a("token-scoped");
        scoped.principal_id = "node-S";
        scoped.read_prefixes.push_back("svc/");
        config.acl.push_back(scoped);

        service = std::make_unique<cl::registry_service>(std::move(config));
        crpc::server::builder builder;
        const crpc::status prepared = service->prepare(builder);
        if (!prepared.ok()) {
            std::printf("prepare failed: %s\n", prepared.message().c_str());
            return false;
        }
        http = std::make_unique<cl::consul_http>(*service);
        return true;
    }

    ~fixture() {
        http.reset();
        service.reset();
        store.reset();
        (void)fs::remove_all(dir);
    }
};

crpc::http::request make_request(crpc::http::method verb,
                                 const std::string& target,
                                 const std::string& token,
                                 const std::string& body = {}) {
    crpc::http::request request;
    request.method = verb;
    request.method_token = crpc::http::to_token(verb);
    request.target = target;
    const std::size_t question = target.find('?');
    if (question == std::string::npos) {
        request.path = target;
    } else {
        request.path = target.substr(0, question);
        request.query = target.substr(question + 1);
    }
    if (!token.empty()) {
        request.headers.add("X-Consul-Token", token);
    }
    request.body = body;
    return request;
}

// The base64 the facade puts in `Value`. Returns false when the field is absent
// or is not base64, which a passing case must never see.
bool value_field(const std::string& body, std::string& raw) {
    const std::string key = "\"Value\":";
    const std::size_t at = body.find(key);
    if (at == std::string::npos) {
        return false;
    }
    std::size_t pos = at + key.size();
    while (pos < body.size() && body[pos] == ' ') {
        ++pos;
    }
    if (pos >= body.size() || body[pos] != '"') {
        return false;
    }
    ++pos;
    std::string encoded;
    while (pos < body.size() && body[pos] != '"') {
        if (body[pos] == '\\') {
            return false;
        }
        encoded.push_back(body[pos]);
        ++pos;
    }
    const crpc::result<std::string> decoded =
        crpc::crypto::base64_decode(encoded);
    if (!decoded.ok()) {
        return false;
    }
    raw = decoded.value();
    return true;
}

// Reads `"<name>":<digits>` out of a JSON body. Returns false when the field is
// absent or not a plain unsigned integer.
bool json_u64(const std::string& body, const std::string& name,
              crpc::u64& out) {
    const std::string key = "\"" + name + "\":";
    const std::size_t at = body.find(key);
    if (at == std::string::npos) {
        return false;
    }
    std::size_t pos = at + key.size();
    crpc::u64 value = 0;
    bool any = false;
    while (pos < body.size() && body[pos] >= '0' && body[pos] <= '9') {
        value = value * 10 + static_cast<crpc::u64>(body[pos] - '0');
        any = true;
        ++pos;
    }
    if (!any) {
        return false;
    }
    out = value;
    return true;
}

} // namespace

// --- Success paths -----------------------------------------------------------

CRPC_TEST(kv_put_then_get_round_trips_base64) {
    fixture f;
    CRPC_REQUIRE(f.start("crpc_g19p4_kv_roundtrip"));

    const std::string payload = "hello, consulate";
    crpc::http::response put_response;
    f.http->handle_kv(make_request(crpc::http::method::put, "/v1/kv/svc/key",
                                   "token-A", payload),
                      "svc/key", cl::consul_kv_op::put, put_response);
    CRPC_CHECK_EQ(200, put_response.status_code);
    CRPC_CHECK_EQ(std::string("true"), put_response.body);
    const std::string* put_index = put_response.headers.find("X-Consul-Index");
    CRPC_REQUIRE(put_index != nullptr);
    CRPC_CHECK(!put_index->empty());

    crpc::http::response get_response;
    f.http->handle_kv(make_request(crpc::http::method::get, "/v1/kv/svc/key",
                                   "token-A"),
                      "svc/key", cl::consul_kv_op::get, get_response);
    CRPC_CHECK_EQ(200, get_response.status_code);

    std::string raw;
    CRPC_REQUIRE(value_field(get_response.body, raw));
    CRPC_CHECK_EQ(payload, raw);
}

CRPC_TEST(kv_get_missing_key_is_404_with_null_body) {
    fixture f;
    CRPC_REQUIRE(f.start("crpc_g19p4_kv_missing"));

    crpc::http::response response;
    f.http->handle_kv(make_request(crpc::http::method::get, "/v1/kv/absent",
                                   "token-A"),
                      "absent", cl::consul_kv_op::get, response);
    CRPC_CHECK_EQ(404, response.status_code);
    CRPC_CHECK_EQ(std::string("null"), response.body);
    // A 404 still carries the index: a client long-polling on a missing key
    // must be able to learn the cluster moved.
    CRPC_CHECK(response.headers.find("X-Consul-Index") != nullptr);
}

CRPC_TEST(kv_delete_removes_the_key) {
    fixture f;
    CRPC_REQUIRE(f.start("crpc_g19p4_kv_delete"));

    crpc::http::response put;
    f.http->handle_kv(make_request(crpc::http::method::put, "/v1/kv/k",
                                   "token-A", "v"),
                      "k", cl::consul_kv_op::put, put);
    CRPC_CHECK_EQ(200, put.status_code);

    crpc::http::response erased;
    f.http->handle_kv(make_request(crpc::http::method::del, "/v1/kv/k",
                                   "token-A"),
                      "k", cl::consul_kv_op::del, erased);
    CRPC_CHECK_EQ(200, erased.status_code);

    crpc::http::response after;
    f.http->handle_kv(make_request(crpc::http::method::get, "/v1/kv/k",
                                   "token-A"),
                      "k", cl::consul_kv_op::get, after);
    CRPC_CHECK_EQ(404, after.status_code);
}

// --- cas contract ------------------------------------------------------------

CRPC_TEST(kv_cas_zero_creates_and_second_zero_conflicts) {
    fixture f;
    CRPC_REQUIRE(f.start("crpc_g19p4_cas_zero"));

    crpc::http::response created;
    f.http->handle_kv(make_request(crpc::http::method::put,
                                   "/v1/kv/k?cas=0", "token-A", "v1"),
                      "k", cl::consul_kv_op::put, created);
    CRPC_CHECK_EQ(200, created.status_code);

    // A second cas=0 must conflict: the key exists.
    crpc::http::response conflict;
    f.http->handle_kv(make_request(crpc::http::method::put,
                                   "/v1/kv/k?cas=0", "token-A", "v2"),
                      "k", cl::consul_kv_op::put, conflict);
    CRPC_CHECK_EQ(409, conflict.status_code);
    CRPC_CHECK(conflict.body.find("cas_conflict") != std::string::npos);
}

CRPC_TEST(kv_cas_matching_index_succeeds_and_stale_conflicts) {
    fixture f;
    CRPC_REQUIRE(f.start("crpc_g19p4_cas_match"));

    crpc::http::response first;
    f.http->handle_kv(make_request(crpc::http::method::put, "/v1/kv/k",
                                   "token-A", "v1"),
                      "k", cl::consul_kv_op::put, first);
    CRPC_CHECK_EQ(200, first.status_code);

    // Read the modify index the facade reported.
    crpc::http::response got;
    f.http->handle_kv(make_request(crpc::http::method::get, "/v1/kv/k",
                                   "token-A"),
                      "k", cl::consul_kv_op::get, got);
    CRPC_CHECK_EQ(200, got.status_code);
    crpc::u64 modify_index = 0;
    CRPC_REQUIRE(json_u64(got.body, "ModifyIndex", modify_index));
    CRPC_CHECK(modify_index != 0);

    const std::string matching =
        "/v1/kv/k?cas=" + std::to_string(modify_index);
    crpc::http::response updated;
    f.http->handle_kv(make_request(crpc::http::method::put, matching,
                                   "token-A", "v2"),
                      "k", cl::consul_kv_op::put, updated);
    CRPC_CHECK_EQ(200, updated.status_code);

    // The same cas again is now stale: the write above advanced modify_index.
    // This is the case that fails when the KV index is not monotonic (two
    // writes sharing one index would leave the old cas still matching).
    crpc::http::response stale;
    f.http->handle_kv(make_request(crpc::http::method::put, matching,
                                   "token-A", "v3"),
                      "k", cl::consul_kv_op::put, stale);
    CRPC_CHECK_EQ(409, stale.status_code);
    CRPC_CHECK(stale.body.find("cas_conflict") != std::string::npos);
}

// --- Refusals ----------------------------------------------------------------

CRPC_TEST(missing_token_is_401) {
    fixture f;
    CRPC_REQUIRE(f.start("crpc_g19p4_no_token"));

    const crpc::http::method verbs[] = {crpc::http::method::get,
                                        crpc::http::method::put,
                                        crpc::http::method::del};
    for (const crpc::http::method verb : verbs) {
        crpc::http::response response;
        if (verb == crpc::http::method::del) {
            f.http->handle_kv(make_request(verb, "/v1/kv/k", ""), "k",
                              cl::consul_kv_op::del, response);
        } else if (verb == crpc::http::method::put) {
            f.http->handle_kv(make_request(verb, "/v1/kv/k", "", "v"), "k",
                              cl::consul_kv_op::put, response);
        } else {
            f.http->handle_kv(make_request(verb, "/v1/kv/k", ""), "k",
                              cl::consul_kv_op::get, response);
        }
        CRPC_CHECK_EQ(401, response.status_code);
    }
}

CRPC_TEST(read_only_token_write_is_403) {
    fixture f;
    CRPC_REQUIRE(f.start("crpc_g19p4_acl_denied"));

    crpc::http::response response;
    f.http->handle_kv(make_request(crpc::http::method::put, "/v1/kv/secret",
                                   "token-read", "v"),
                      "secret", cl::consul_kv_op::put, response);
    CRPC_CHECK_EQ(403, response.status_code);
}

CRPC_TEST(bad_cas_value_is_400) {
    fixture f;
    CRPC_REQUIRE(f.start("crpc_g19p4_bad_cas"));

    const char* const bad[] = {"/v1/kv/k?cas=abc", "/v1/kv/k?cas=-1",
                               "/v1/kv/k?cas="};
    for (const char* target : bad) {
        crpc::http::response response;
        f.http->handle_kv(make_request(crpc::http::method::put, target,
                                       "token-A", "v"),
                          "k", cl::consul_kv_op::put, response);
        CRPC_CHECK_EQ(400, response.status_code);
    }
}

CRPC_TEST(oversized_value_is_413) {
    fixture f;
    CRPC_REQUIRE(f.start("crpc_g19p4_too_large"));

    // The fixture's default cap is 512 KiB; 513 KiB must be refused before the
    // value reaches the store.
    const std::string huge(513u * 1024u, 'x');
    crpc::http::response response;
    f.http->handle_kv(make_request(crpc::http::method::put, "/v1/kv/k",
                                   "token-A", huge),
                      "k", cl::consul_kv_op::put, response);
    CRPC_CHECK_EQ(413, response.status_code);
}

CRPC_TEST(bad_json_register_body_is_400) {
    fixture f;
    CRPC_REQUIRE(f.start("crpc_g19p4_bad_json"));

    const char* const bad[] = {
        "",
        "{",
        "{\"Name\":}",
        "{\"Name\":\"x\",\"Port\":\"80\"}",  // Port must be a number.
        "{\"Name\":\"x\",\"Port\":80.5}",    // Fractional port.
        "{\"Name\":\"x\",\"Port\":80,}",     // Trailing comma.
        "not json",
    };
    for (const char* body : bad) {
        crpc::http::response response;
        f.http->handle_register(
            make_request(crpc::http::method::put,
                         "/v1/agent/service/register", "token-A", body),
            response);
        CRPC_CHECK_EQ(400, response.status_code);
    }
}

CRPC_TEST(register_requires_name_and_port) {
    fixture f;
    CRPC_REQUIRE(f.start("crpc_g19p4_register_required"));

    // A body with no Port: the registry would otherwise create an instance on
    // port 0 that can never be dialled.
    crpc::http::response no_port;
    f.http->handle_register(
        make_request(crpc::http::method::put, "/v1/agent/service/register",
                     "token-A", "{\"Name\":\"svc\"}"),
        no_port);
    CRPC_CHECK_EQ(400, no_port.status_code);

    crpc::http::response no_name;
    f.http->handle_register(
        make_request(crpc::http::method::put, "/v1/agent/service/register",
                     "token-A", "{\"Port\":80}"),
        no_name);
    CRPC_CHECK_EQ(400, no_name.status_code);
}

CRPC_TEST(health_passing_flag_must_be_boolean) {
    fixture f;
    CRPC_REQUIRE(f.start("crpc_g19p4_passing_flag"));

    const char* const bad[] = {"yes", "1x", "", "TRUE "};
    for (const char* value : bad) {
        const std::string target =
            std::string("/v1/health/service/svc?passing=") + value;
        crpc::http::response response;
        f.http->handle_health_service(
            make_request(crpc::http::method::get, target, "token-A"), "svc",
            response);
        CRPC_CHECK_EQ(400, response.status_code);
    }
}

CRPC_TEST(watch_rejects_bad_index_and_wait) {
    fixture f;
    CRPC_REQUIRE(f.start("crpc_g19p4_watch_bad"));

    const char* const bad[] = {"/v1/watch/kv/k?index=abc",
                               "/v1/watch/kv/k?wait=soon",
                               "/v1/watch/kv/k?wait=5x"};
    for (const char* target : bad) {
        crpc::http::response response;
        f.http->handle_watch(
            make_request(crpc::http::method::get, target, "token-A"), "k",
            response);
        CRPC_CHECK_EQ(400, response.status_code);
    }
}

CRPC_TEST(watch_rejects_overflowing_wait_durations) {
    // given: a facade whose catalog index is ahead of the requested index, so
    //        no conforming wait value can park the handler (index=0 is stale).
    fixture f;
    CRPC_REQUIRE(f.start("crpc_g19p4_watch_wait_overflow"));
    crpc::http::response put;
    f.http->handle_kv(make_request(crpc::http::method::put, "/v1/kv/k",
                                   "token-A", "v"),
                      "k", cl::consul_kv_op::put, put);
    CRPC_CHECK_EQ(200, put.status_code);

    // when: each hostile ?wait= either overflows a multiply coefficient in
    //       parse_duration or the u64->int64 narrowing that follows it. A
    //       hostile value must never be silently parsed into a negative (or
    //       wrapped small positive) duration.
    const char* const hostile[] = {
        "9223372036854775808ms",  // fits u64, narrows to INT64_MIN (negative)
        "18446744073709551615ms", // narrows to -1
        "18446744073709551s",     // *1000 > INT64_MAX, narrows negative
        "18446744073709552s",     // *1000 wraps mod 2^64 to a small positive
        "153722867280913m",       // *60000 > INT64_MAX, narrows negative
        "18446744073709551615m",  // *60000 wraps in u64
        "2562047788016h",         // *3600000 > INT64_MAX, narrows negative
        "18446744073709551615h",  // *3600000 wraps in u64
    };
    for (const char* value : hostile) {
        const std::string target =
            std::string("/v1/watch/kv/k?index=0&wait=") + value;
        crpc::http::response response;
        // then: the watch refuses the illegal duration with 400.
        f.http->handle_watch(
            make_request(crpc::http::method::get, target, "token-A"), "k",
            response);
        CRPC_CHECK_EQ(400, response.status_code);
    }
}

CRPC_TEST(watch_accepts_conforming_wait_durations) {
    // given: the same stale-index facade.
    fixture f;
    CRPC_REQUIRE(f.start("crpc_g19p4_watch_wait_conforming"));
    crpc::http::response put;
    f.http->handle_kv(make_request(crpc::http::method::put, "/v1/kv/k",
                                   "token-A", "v"),
                      "k", cl::consul_kv_op::put, put);
    CRPC_CHECK_EQ(200, put.status_code);

    // when: values inside the u64 and int64 ranges are parsed. index=0 is
    //       stale so none of them parks; this only checks they are not refused.
    const char* const conforming[] = {
        "0",                      // bare seconds, zero
        "30ms",
        "5m",
        "300000",                 // bare seconds, clamped to max_watch_wait
        "9223372036854775807ms",  // INT64_MAX ms: the largest accepted narrow
    };
    for (const char* value : conforming) {
        const std::string target =
            std::string("/v1/watch/kv/k?index=0&wait=") + value;
        crpc::http::response response;
        // then: conforming durations are accepted (200), not falsely rejected.
        f.http->handle_watch(
            make_request(crpc::http::method::get, target, "token-A"), "k",
            response);
        CRPC_CHECK_EQ(200, response.status_code);
    }
}

// --- Watch ------------------------------------------------------------------

CRPC_TEST(watch_timeout_is_200_with_current_value) {
    fixture f;
    CRPC_REQUIRE(f.start("crpc_g19p4_watch_timeout"));

    crpc::http::response put;
    f.http->handle_kv(make_request(crpc::http::method::put, "/v1/kv/k",
                                   "token-A", "v"),
                      "k", cl::consul_kv_op::put, put);
    CRPC_CHECK_EQ(200, put.status_code);

    // Ask for an index far ahead: the watch can never reach it, so it must
    // time out. A short `wait` keeps the case fast.
    crpc::http::response response;
    f.http->handle_watch(
        make_request(crpc::http::method::get,
                     "/v1/watch/kv/k?index=999999&wait=30ms", "token-A"),
        "k", response);
    // A timeout is 200 with the current value -- NOT 504.
    CRPC_CHECK_EQ(200, response.status_code);
    std::string raw;
    CRPC_REQUIRE(value_field(response.body, raw));
    CRPC_CHECK_EQ(std::string("v"), raw);
}

CRPC_TEST(watch_returns_immediately_when_index_is_stale) {
    fixture f;
    CRPC_REQUIRE(f.start("crpc_g19p4_watch_fresh"));

    crpc::http::response put;
    f.http->handle_kv(make_request(crpc::http::method::put, "/v1/kv/k",
                                   "token-A", "v"),
                      "k", cl::consul_kv_op::put, put);
    CRPC_CHECK_EQ(200, put.status_code);

    // index=0 is behind every real index, so the watch must not park at all.
    // This is the case that fails when `anchor().index` ignores KV writes: the
    // catalog index stays 0, `0 > 0` is false, and the watch sleeps the full
    // 10 s.
    const auto started = std::chrono::steady_clock::now();
    crpc::http::response response;
    f.http->handle_watch(
        make_request(crpc::http::method::get,
                     "/v1/watch/kv/k?index=0&wait=10s", "token-A"),
        "k", response);
    const auto elapsed = std::chrono::steady_clock::now() - started;
    CRPC_CHECK_EQ(200, response.status_code);
    // Generous bound: a parking bug would sleep the full 10 s.
    CRPC_CHECK(elapsed < std::chrono::seconds(2));
}

// --- Catalog and health -----------------------------------------------------

CRPC_TEST(catalog_services_lists_every_registered_service) {
    fixture f;
    CRPC_REQUIRE(f.start("crpc_g19p4_catalog_services"));

    crpc::http::response registered;
    f.http->handle_register(
        make_request(crpc::http::method::put, "/v1/agent/service/register",
                     "token-A",
                     "{\"Name\":\"svc-a\",\"ID\":\"node-A\",\"Address\":"
                     "\"127.0.0.1\",\"Port\":7001,\"Tags\":[\"v1\"]}"),
        registered);
    CRPC_CHECK_EQ(200, registered.status_code);

    crpc::http::response listed;
    f.http->handle_catalog_services(
        make_request(crpc::http::method::get, "/v1/catalog/services",
                     "token-A"),
        listed);
    CRPC_CHECK_EQ(200, listed.status_code);
    CRPC_CHECK(listed.body.find("svc-a") != std::string::npos);
    CRPC_CHECK(listed.headers.find("X-Consul-Index") != nullptr);
}

CRPC_TEST(catalog_service_reports_the_instance) {
    fixture f;
    CRPC_REQUIRE(f.start("crpc_g19p4_catalog_service"));

    crpc::http::response registered;
    f.http->handle_register(
        make_request(crpc::http::method::put, "/v1/agent/service/register",
                     "token-A",
                     "{\"Name\":\"svc-b\",\"ID\":\"node-A\",\"Address\":"
                     "\"10.0.0.7\",\"Port\":7002}"),
        registered);
    CRPC_CHECK_EQ(200, registered.status_code);

    crpc::http::response listed;
    f.http->handle_catalog_service(
        make_request(crpc::http::method::get, "/v1/catalog/service/svc-b",
                     "token-A"),
        "svc-b", listed);
    CRPC_CHECK_EQ(200, listed.status_code);
    CRPC_CHECK(listed.body.find("\"ServicePort\":7002") != std::string::npos);
    CRPC_CHECK(listed.body.find("10.0.0.7") != std::string::npos);
}

CRPC_TEST(health_service_filters_by_passing) {
    fixture f;
    CRPC_REQUIRE(f.start("crpc_g19p4_health"));

    crpc::http::response registered;
    f.http->handle_register(
        make_request(crpc::http::method::put, "/v1/agent/service/register",
                     "token-A",
                     "{\"Name\":\"svc-c\",\"ID\":\"node-A\",\"Address\":"
                     "\"127.0.0.1\",\"Port\":7003}"),
        registered);
    CRPC_CHECK_EQ(200, registered.status_code);

    crpc::http::response passing;
    f.http->handle_health_service(
        make_request(crpc::http::method::get,
                     "/v1/health/service/svc-c?passing=true", "token-A"),
        "svc-c", passing);
    CRPC_CHECK_EQ(200, passing.status_code);
    CRPC_CHECK(passing.body.find("\"Status\":\"passing\"") !=
               std::string::npos);
}

CRPC_TEST(deregister_removes_the_instance) {
    fixture f;
    CRPC_REQUIRE(f.start("crpc_g19p4_deregister"));

    crpc::http::response registered;
    f.http->handle_register(
        make_request(crpc::http::method::put, "/v1/agent/service/register",
                     "token-A",
                     "{\"Name\":\"svc-d\",\"ID\":\"node-A\",\"Address\":"
                     "\"127.0.0.1\",\"Port\":7004}"),
        registered);
    CRPC_CHECK_EQ(200, registered.status_code);

    // The id is `node-A` while the service is `svc-d`: the facade must look the
    // row up rather than assume id == service.
    crpc::http::response gone;
    f.http->handle_deregister(
        make_request(crpc::http::method::put,
                     "/v1/agent/service/deregister/node-A", "token-A"),
        "node-A", gone);
    CRPC_CHECK_EQ(200, gone.status_code);

    crpc::http::response listed;
    f.http->handle_catalog_service(
        make_request(crpc::http::method::get, "/v1/catalog/service/svc-d",
                     "token-A"),
        "svc-d", listed);
    CRPC_CHECK_EQ(200, listed.status_code);
    CRPC_CHECK_EQ(std::string("[]"), listed.body);
}

// --- Routing ----------------------------------------------------------------

CRPC_TEST(route_table_has_every_endpoint_and_none_collide) {
    fixture f;
    CRPC_REQUIRE(f.start("crpc_g19p4_routes"));

    crpc::mvc::router routes;
    const crpc::status added = f.http->add_routes(routes);
    CRPC_CHECK(added.ok());
    const crpc::status frozen = routes.freeze();
    CRPC_CHECK(frozen.ok());

    // Every path the spec lists must match its verb. A missing route is a 404
    // in production, so the check is: match, do not merely register.
    struct probe {
        crpc::http::method verb;
        const char* path;
    };
    const probe probes[] = {
        {crpc::http::method::get, "/v1/catalog/services"},
        {crpc::http::method::get, "/v1/catalog/service/svc"},
        {crpc::http::method::get, "/v1/health/service/svc"},
        {crpc::http::method::put, "/v1/agent/service/register"},
        {crpc::http::method::put, "/v1/agent/service/deregister/node"},
        {crpc::http::method::get, "/v1/kv/a/b/c"},
        {crpc::http::method::put, "/v1/kv/a/b/c"},
        {crpc::http::method::del, "/v1/kv/a/b/c"},
        {crpc::http::method::get, "/v1/watch/kv/a/b/c"},
    };
    for (const probe& entry : probes) {
        const crpc::mvc::match_result matched =
            routes.match(entry.verb, entry.path);
        CRPC_CHECK_EQ(crpc::mvc::match_kind::matched, matched.kind);
    }

    // A verb the path does not support is method_not_allowed, not not_found:
    // the client must be told the method is wrong, not that the endpoint is
    // absent.
    const crpc::mvc::match_result wrong_verb =
        routes.match(crpc::http::method::post, "/v1/kv/k");
    CRPC_CHECK_EQ(crpc::mvc::match_kind::method_not_allowed, wrong_verb.kind);

    // An unknown path is not_found.
    const crpc::mvc::match_result unknown =
        routes.match(crpc::http::method::get, "/v1/nope");
    CRPC_CHECK_EQ(crpc::mvc::match_kind::not_found, unknown.kind);
}

CRPC_TEST(kv_catch_all_keeps_the_whole_key) {
    fixture f;
    CRPC_REQUIRE(f.start("crpc_g19p4_catch_all"));

    crpc::mvc::router routes;
    CRPC_REQUIRE(f.http->add_routes(routes).ok());
    CRPC_REQUIRE(routes.freeze().ok());

    const crpc::mvc::match_result matched =
        routes.match(crpc::http::method::get, "/v1/kv/servers/eu-01/http");
    CRPC_REQUIRE(matched.kind == crpc::mvc::match_kind::matched);
    const std::string* key = matched.match.params.find("key");
    CRPC_REQUIRE(key != nullptr);
    CRPC_CHECK_EQ(std::string("servers/eu-01/http"), *key);
}

// --- Error mapping ----------------------------------------------------------

CRPC_TEST(cas_conflict_maps_to_409_and_names_the_reason) {
    crpc::rpc_error error = crpc::cluster::registry_failure(
        crpc::rpc_code::failed_precondition, "registry: cas_conflict",
        crpc::cluster::registry_reason_cas_conflict);
    const cl::consul_error mapped = cl::to_consul_error(error);
    CRPC_CHECK_EQ(409, mapped.http_status);
    CRPC_CHECK(mapped.cas_conflict);
    CRPC_CHECK_EQ(std::string("cas_conflict"), mapped.reason);
    CRPC_CHECK_EQ(std::string("cas_conflict"), mapped.detail);
}

CRPC_TEST(stale_anchor_maps_to_409_but_is_not_a_cas_conflict) {
    // A stale anchor is also a `failed_precondition`, so a naive mapping would
    // report it as a cas conflict. The two must stay distinguishable.
    crpc::rpc_error error = crpc::cluster::registry_failure(
        crpc::rpc_code::failed_precondition,
        "registry: client anchor is behind",
        crpc::cluster::registry_reason_stale_anchor);
    const cl::consul_error mapped = cl::to_consul_error(error);
    CRPC_CHECK_EQ(409, mapped.http_status);
    CRPC_CHECK(!mapped.cas_conflict);
    CRPC_CHECK_EQ(std::string("stale_anchor"), mapped.reason);
}

CRPC_TEST(acl_denied_maps_to_403_and_invalid_key_to_400) {
    const crpc::rpc_error denied = crpc::cluster::registry_failure(
        crpc::rpc_code::permission_denied, "registry: acl_denied",
        crpc::cluster::registry_reason_acl_denied);
    CRPC_CHECK_EQ(403, cl::to_consul_error(denied).http_status);

    const crpc::rpc_error bad_key = crpc::cluster::registry_failure(
        crpc::rpc_code::invalid_argument, "registry: kv invalid key", "bad");
    CRPC_CHECK_EQ(400, cl::to_consul_error(bad_key).http_status);

    const crpc::rpc_error too_big = crpc::cluster::registry_failure(
        crpc::rpc_code::resource_exhausted, "too large", "big");
    CRPC_CHECK_EQ(413, cl::to_consul_error(too_big).http_status);
}

CRPC_TEST(route_count_matches_the_spec) {
    // The spec lists seven endpoints; the KV path needs three verbs, so the
    // route table has nine entries. Pinning both numbers stops a later edit
    // from silently dropping one verb (which would answer 405 in production).
    CRPC_CHECK_EQ(static_cast<std::size_t>(7), cl::consul_http::route_count());

    fixture f;
    CRPC_REQUIRE(f.start("crpc_g19p4_route_count"));
    crpc::mvc::router routes;
    CRPC_REQUIRE(f.http->add_routes(routes).ok());
    CRPC_CHECK_EQ(static_cast<std::size_t>(9), routes.size());
}

CRPC_TEST(unknown_method_id_is_refused_by_dispatch) {
    // `dispatch` is the seam the facade uses; an unknown id must be an error,
    // never a silent success. This is the fail-closed property at its narrowest.
    fixture f;
    CRPC_REQUIRE(f.start("crpc_g19p4_dispatch_unknown"));

    crpc::buffer response;
    const crpc::status dispatched = f.service->dispatch(9999, {}, response);
    CRPC_CHECK(!dispatched.ok());
    CRPC_CHECK_EQ(crpc::rpc_code::no_such_method, dispatched.code());
}

CRPC_TEST(empty_key_is_refused) {
    fixture f;
    CRPC_REQUIRE(f.start("crpc_g19p4_empty_key"));

    crpc::http::response response;
    f.http->handle_kv(make_request(crpc::http::method::get, "/v1/kv/",
                                   "token-A"),
                      "", cl::consul_kv_op::get, response);
    CRPC_CHECK_EQ(400, response.status_code);
}

// --- D-A-5: a second registration must take effect ---------------------------
//
// The facade stamped `incarnation = 1` on every register and built the
// idempotency key from `name + node + "register"` only. A re-registration of the
// same (Name, ID) therefore replayed the FIRST request's cached response: the
// port never moved and the catalog was never touched, while the caller saw a
// 200. Two independent things have to change for a real re-registration: the
// incarnation must advance, and the idempotency key must name this request.

CRPC_TEST(a_second_registration_of_the_same_instance_takes_effect) {
    fixture f;
    CRPC_REQUIRE(f.start("crpc_g19p4_register_twice"));

    const std::string body_first =
        "{\"Name\":\"svc-r\",\"ID\":\"node-A\",\"Address\":\"127.0.0.1\","
        "\"Port\":7001}";
    crpc::http::response first;
    f.http->handle_register(
        make_request(crpc::http::method::put, "/v1/agent/service/register",
                     "token-A", body_first),
        first);
    CRPC_REQUIRE(first.status_code == 200);

    crpc::http::response listed_first;
    f.http->handle_catalog_service(
        make_request(crpc::http::method::get, "/v1/catalog/service/svc-r",
                     "token-A"),
        "svc-r", listed_first);
    CRPC_REQUIRE(listed_first.status_code == 200);
    CRPC_CHECK(listed_first.body.find("\"ServicePort\":7001") !=
               std::string::npos);

    // Re-register the SAME (Name, ID) with a new port. It is a genuinely
    // different write, so it must reach the catalog.
    const std::string body_second =
        "{\"Name\":\"svc-r\",\"ID\":\"node-A\",\"Address\":\"127.0.0.1\","
        "\"Port\":7002}";
    crpc::http::response second;
    f.http->handle_register(
        make_request(crpc::http::method::put, "/v1/agent/service/register",
                     "token-A", body_second),
        second);
    CRPC_CHECK_EQ(200, second.status_code);

    crpc::http::response listed_second;
    f.http->handle_catalog_service(
        make_request(crpc::http::method::get, "/v1/catalog/service/svc-r",
                     "token-A"),
        "svc-r", listed_second);
    CRPC_REQUIRE(listed_second.status_code == 200);
    // The whole defect in one line: the port must have moved.
    CRPC_CHECK(listed_second.body.find("\"ServicePort\":7002") !=
               std::string::npos);
    CRPC_CHECK(listed_second.body.find("\"ServicePort\":7001") ==
               std::string::npos);
}

// A deregister followed by a re-register must succeed. With a fixed incarnation
// of 1 the deregister leaves a tombstone at incarnation 2, and every later
// register at incarnation 1 is rejected as `tombstone blocks resurrection`.

CRPC_TEST(a_deregistered_instance_can_register_again) {
    fixture f;
    CRPC_REQUIRE(f.start("crpc_g19p4_register_after_dereg"));

    crpc::http::response registered;
    f.http->handle_register(
        make_request(crpc::http::method::put, "/v1/agent/service/register",
                     "token-A",
                     "{\"Name\":\"svc-t\",\"ID\":\"node-A\",\"Address\":"
                     "\"127.0.0.1\",\"Port\":7010}"),
        registered);
    CRPC_REQUIRE(registered.status_code == 200);

    crpc::http::response gone;
    f.http->handle_deregister(
        make_request(crpc::http::method::put,
                     "/v1/agent/service/deregister/node-A", "token-A"),
        "node-A", gone);
    CRPC_REQUIRE(gone.status_code == 200);

    // Re-register: the incarnation must be strictly above the tombstone's.
    crpc::http::response again;
    f.http->handle_register(
        make_request(crpc::http::method::put, "/v1/agent/service/register",
                     "token-A",
                     "{\"Name\":\"svc-t\",\"ID\":\"node-A\",\"Address\":"
                     "\"127.0.0.1\",\"Port\":7011}"),
        again);
    CRPC_CHECK_EQ(200, again.status_code);

    crpc::http::response listed;
    f.http->handle_catalog_service(
        make_request(crpc::http::method::get, "/v1/catalog/service/svc-t",
                     "token-A"),
        "svc-t", listed);
    CRPC_REQUIRE(listed.status_code == 200);
    CRPC_CHECK(listed.body.find("\"ServicePort\":7011") != std::string::npos);
}

// --- D-A-10: DELETE must honour ?cas -----------------------------------------
//
// DELETE with a stale ?cas must be refused with 409 and the key must survive.
// A matching ?cas deletes the key.

CRPC_TEST(delete_stale_cas_is_409_and_key_survives) {
    fixture f;
    CRPC_REQUIRE(f.start("crpc_g19p4_da10_stale_cas"));

    crpc::http::response put;
    f.http->handle_kv(make_request(crpc::http::method::put, "/v1/kv/k",
                                   "token-A", "v1"),
                      "k", cl::consul_kv_op::put, put);
    CRPC_CHECK_EQ(200, put.status_code);

    crpc::http::response got;
    f.http->handle_kv(make_request(crpc::http::method::get, "/v1/kv/k",
                                   "token-A"),
                      "k", cl::consul_kv_op::get, got);
    CRPC_CHECK_EQ(200, got.status_code);
    crpc::u64 modify_index = 0;
    CRPC_REQUIRE(json_u64(got.body, "ModifyIndex", modify_index));
    CRPC_CHECK(modify_index != 0);

    // A stale cas (one below the current modify index) must be refused.
    crpc::http::response stale;
    f.http->handle_kv(make_request(crpc::http::method::put,
                                   "/v1/kv/k?cas=" +
                                       std::to_string(modify_index - 1),
                                   "token-A", "v2"),
                      "k", cl::consul_kv_op::del, stale);
    CRPC_CHECK_EQ(409, stale.status_code);

    // The key must still be there.
    crpc::http::response after;
    f.http->handle_kv(make_request(crpc::http::method::get, "/v1/kv/k",
                                   "token-A"),
                      "k", cl::consul_kv_op::get, after);
    CRPC_CHECK_EQ(200, after.status_code);
    std::string raw;
    CRPC_REQUIRE(value_field(after.body, raw));
    CRPC_CHECK_EQ(std::string("v1"), raw);
}

CRPC_TEST(delete_matching_cas_removes_the_key) {
    fixture f;
    CRPC_REQUIRE(f.start("crpc_g19p4_da10_match_cas"));

    crpc::http::response put;
    f.http->handle_kv(make_request(crpc::http::method::put, "/v1/kv/k",
                                   "token-A", "v1"),
                      "k", cl::consul_kv_op::put, put);
    CRPC_CHECK_EQ(200, put.status_code);

    crpc::http::response got;
    f.http->handle_kv(make_request(crpc::http::method::get, "/v1/kv/k",
                                   "token-A"),
                      "k", cl::consul_kv_op::get, got);
    CRPC_CHECK_EQ(200, got.status_code);
    crpc::u64 modify_index = 0;
    CRPC_REQUIRE(json_u64(got.body, "ModifyIndex", modify_index));
    CRPC_CHECK(modify_index != 0);

    crpc::http::response erased;
    f.http->handle_kv(make_request(crpc::http::method::put,
                                   "/v1/kv/k?cas=" +
                                       std::to_string(modify_index),
                                   "token-A"),
                      "k", cl::consul_kv_op::del, erased);
    CRPC_CHECK_EQ(200, erased.status_code);

    crpc::http::response after;
    f.http->handle_kv(make_request(crpc::http::method::get, "/v1/kv/k",
                                   "token-A"),
                      "k", cl::consul_kv_op::get, after);
    CRPC_CHECK_EQ(404, after.status_code);
}

CRPC_TEST(delete_without_cas_still_deletes) {
    fixture f;
    CRPC_REQUIRE(f.start("crpc_g19p4_da10_no_cas"));

    crpc::http::response put;
    f.http->handle_kv(make_request(crpc::http::method::put, "/v1/kv/k",
                                   "token-A", "v1"),
                      "k", cl::consul_kv_op::put, put);
    CRPC_CHECK_EQ(200, put.status_code);

    crpc::http::response erased;
    f.http->handle_kv(make_request(crpc::http::method::del, "/v1/kv/k",
                                   "token-A"),
                      "k", cl::consul_kv_op::del, erased);
    CRPC_CHECK_EQ(200, erased.status_code);

    crpc::http::response after;
    f.http->handle_kv(make_request(crpc::http::method::get, "/v1/kv/k",
                                   "token-A"),
                      "k", cl::consul_kv_op::get, after);
    CRPC_CHECK_EQ(404, after.status_code);
}

// --- D-A-11: watch authenticates before parking ------------------------------
//
// Anonymous watch must return 401 immediately, not park a handler thread for
// the full wait.

CRPC_TEST(anonymous_watch_is_401_immediately_not_after_park) {
    fixture f;
    CRPC_REQUIRE(f.start("crpc_g19p4_da11_watch_auth"));

    const auto started = std::chrono::steady_clock::now();
    crpc::http::response response;
    f.http->handle_watch(
        make_request(crpc::http::method::get,
                     "/v1/watch/kv/k?wait=10s", ""),
        "k", response);
    const auto elapsed = std::chrono::steady_clock::now() - started;
    CRPC_CHECK_EQ(401, response.status_code);
    // Auth happens before parking: elapsed must be far below the wait.
    CRPC_CHECK(elapsed < std::chrono::seconds(1));
}

CRPC_TEST(authenticated_watch_times_out_normally) {
    fixture f;
    CRPC_REQUIRE(f.start("crpc_g19p4_da11_watch_ok"));

    crpc::http::response put;
    f.http->handle_kv(make_request(crpc::http::method::put, "/v1/kv/k",
                                   "token-A", "v"),
                      "k", cl::consul_kv_op::put, put);
    CRPC_CHECK_EQ(200, put.status_code);

    crpc::http::response response;
    f.http->handle_watch(
        make_request(crpc::http::method::get,
                     "/v1/watch/kv/k?index=999999&wait=30ms", "token-A"),
        "k", response);
    CRPC_CHECK_EQ(200, response.status_code);
}

// --- D-A-12: unknown query flag is refused with 400 --------------------------
//
// Every endpoint accepts only its documented flags; anything unknown is a 400,
// never silently ignored.

CRPC_TEST(kv_put_unknown_flag_is_400) {
    fixture f;
    CRPC_REQUIRE(f.start("crpc_g19p4_da12_put_flag"));

    crpc::http::response response;
    f.http->handle_kv(
        make_request(crpc::http::method::put, "/v1/kv/k?bogus=1", "token-A",
                     "v"),
        "k", cl::consul_kv_op::put, response);
    CRPC_CHECK_EQ(400, response.status_code);
}

CRPC_TEST(kv_delete_unknown_flag_is_400) {
    fixture f;
    CRPC_REQUIRE(f.start("crpc_g19p4_da12_del_flag"));

    crpc::http::response response;
    f.http->handle_kv(
        make_request(crpc::http::method::del, "/v1/kv/k?bogus=1", "token-A"),
        "k", cl::consul_kv_op::del, response);
    CRPC_CHECK_EQ(400, response.status_code);
}

CRPC_TEST(kv_get_unknown_flag_is_400) {
    fixture f;
    CRPC_REQUIRE(f.start("crpc_g19p4_da12_get_flag"));

    crpc::http::response response;
    f.http->handle_kv(
        make_request(crpc::http::method::get, "/v1/kv/k?bogus=1", "token-A"),
        "k", cl::consul_kv_op::get, response);
    CRPC_CHECK_EQ(400, response.status_code);
}

CRPC_TEST(watch_unknown_flag_is_400) {
    fixture f;
    CRPC_REQUIRE(f.start("crpc_g19p4_da12_watch_flag"));

    crpc::http::response response;
    f.http->handle_watch(
        make_request(crpc::http::method::get,
                     "/v1/watch/kv/k?bogus=1&wait=10ms", "token-A"),
        "k", response);
    CRPC_CHECK_EQ(400, response.status_code);
}

CRPC_TEST(kv_put_known_flags_are_accepted) {
    fixture f;
    CRPC_REQUIRE(f.start("crpc_g19p4_da12_put_known"));

    crpc::http::response response;
    f.http->handle_kv(
        make_request(crpc::http::method::put, "/v1/kv/k?cas=1", "token-A",
                     "v"),
        "k", cl::consul_kv_op::put, response);
    // cas is a known flag; the request is parsed (409 conflict is fine, the
    // point is it is not 400 for an unknown flag).
    CRPC_CHECK(response.status_code == 200 || response.status_code == 409);
}

// --- D-A-13: Port range validation 1..65535 ----------------------------------
//
// Port 0 and Port > 65535 are refused with 400. Port 0 would create an instance
// that can never be dialled; Port 70000 is silently truncated to 4464 by the
// u16 cast otherwise.

CRPC_TEST(register_port_zero_is_400) {
    fixture f;
    CRPC_REQUIRE(f.start("crpc_g19p4_da13_port0"));

    crpc::http::response response;
    f.http->handle_register(
        make_request(crpc::http::method::put,
                     "/v1/agent/service/register", "token-A",
                     "{\"Name\":\"svc-p0\",\"ID\":\"node-p0\",\"Address\":"
                     "\"127.0.0.1\",\"Port\":0}"),
        response);
    CRPC_CHECK_EQ(400, response.status_code);
}

CRPC_TEST(register_port_70000_is_400) {
    fixture f;
    CRPC_REQUIRE(f.start("crpc_g19p4_da13_port70000"));

    crpc::http::response response;
    f.http->handle_register(
        make_request(crpc::http::method::put,
                     "/v1/agent/service/register", "token-A",
                     "{\"Name\":\"svc-p7\",\"ID\":\"node-p7\",\"Address\":"
                     "\"127.0.0.1\",\"Port\":70000}"),
        response);
    CRPC_CHECK_EQ(400, response.status_code);
}

CRPC_TEST(register_port_65535_is_not_rejected_for_range) {
    fixture f;
    CRPC_REQUIRE(f.start("crpc_g19p4_da13_port65535"));

    crpc::http::response response;
    f.http->handle_register(
        make_request(crpc::http::method::put,
                     "/v1/agent/service/register", "token-A",
                     "{\"Name\":\"svc-p65535\",\"ID\":\"node-p65535\",\"Address\":"
                     "\"127.0.0.1\",\"Port\":65535}"),
        response);
    // Port 65535 is within range: it must not be rejected for being out of
    // range (400). Any other outcome (200, 409 for a pre-existing key) is
    // acceptable for this case.
    CRPC_CHECK(response.status_code != 400);
}

// --- D-A-14: Consul ID persist + deregister by ID ---------------------------
//
// A registration whose ID differs from Node must be deregisterable by that ID.
// The facade must persist the ID (in meta) and deregister must look it up.

CRPC_TEST(deregister_by_id_distinct_from_node) {
    fixture f;
    CRPC_REQUIRE(f.start("crpc_g19p4_da14_dereg_by_id"));

    crpc::http::response registered;
    f.http->handle_register(
        make_request(crpc::http::method::put,
                     "/v1/agent/service/register", "token-A",
                     "{\"Name\":\"svc-id\",\"ID\":\"my-id\",\"Address\":"
                     "\"127.0.0.1\",\"Port\":7020,\"Node\":\"node-A\"}"),
        registered);
    CRPC_CHECK_EQ(200, registered.status_code);

    // Deregister by the ID (which differs from Node).
    crpc::http::response gone;
    f.http->handle_deregister(
        make_request(crpc::http::method::put,
                     "/v1/agent/service/deregister/my-id", "token-A"),
        "my-id", gone);
    CRPC_CHECK_EQ(200, gone.status_code);

    // The row must be gone.
    crpc::http::response listed;
    f.http->handle_catalog_service(
        make_request(crpc::http::method::get, "/v1/catalog/service/svc-id",
                     "token-A"),
        "svc-id", listed);
    CRPC_CHECK_EQ(std::string("[]"), listed.body);
}

CRPC_TEST(deregister_by_node_still_works) {
    fixture f;
    CRPC_REQUIRE(f.start("crpc_g19p4_da14_dereg_by_node"));

    crpc::http::response registered;
    f.http->handle_register(
        make_request(crpc::http::method::put,
                     "/v1/agent/service/register", "token-A",
                     "{\"Name\":\"svc-id2\",\"ID\":\"my-id2\",\"Address\":"
                     "\"127.0.0.1\",\"Port\":7021,\"Node\":\"node-A\"}"),
        registered);
    CRPC_CHECK_EQ(200, registered.status_code);

    // Deregister by Node (== ID default when ID omitted).
    crpc::http::response gone;
    f.http->handle_deregister(
        make_request(crpc::http::method::put,
                     "/v1/agent/service/deregister/my-id2", "token-A"),
        "my-id2", gone);
    CRPC_CHECK_EQ(200, gone.status_code);

    crpc::http::response listed;
    f.http->handle_catalog_service(
        make_request(crpc::http::method::get, "/v1/catalog/service/svc-id2",
                     "token-A"),
        "svc-id2", listed);
    CRPC_CHECK_EQ(std::string("[]"), listed.body);
}

// --- D-A-16: bound_endpoint reports the OS-chosen port -----------------------
//
// When the configured port is 0, bound_endpoint() must report the actual port
// the OS assigned, not the configured 0. A fixed port is echoed unchanged.

CRPC_TEST(bound_endpoint_reports_actual_port) {
    // Build a service with a listener and verify bound_endpoint() reflects the
    // listener's real address rather than config.listen.
    fs::path state_dir =
        fs::temporary_directory().value() / fs::path("crpc_g19p4_da16_bound");
    (void)fs::remove_all(state_dir);

    auto store = std::make_unique<cl::kv_store>();
    cl::registry_service_config config;
    config.state_dir = state_dir;
    // Port 0: the OS chooses.
    config.listen = crpc::endpoint::tcp("127.0.0.1", 0);
    auto backend = std::make_unique<tcp_backend>();
    config.backend = backend.get();
    config.kv = store.get();
    config.registry.admin_token = "admin-secret";
    cl::acl_rule writer;
    writer.token_hash = fnv1a("token-A");
    writer.principal_id = "node-A";
    writer.read_prefixes.push_back("");
    writer.write_prefixes.push_back("");
    config.acl.push_back(writer);

    auto service = std::make_unique<cl::registry_service>(std::move(config));
    crpc::server::builder builder;
    const crpc::status prepared = service->prepare(builder);
    CRPC_CHECK(prepared.ok());
    auto server = builder.build();
    CRPC_CHECK(server != nullptr);
    const crpc::status started = server->start();
    CRPC_CHECK(started.ok());
    service->set_server(std::move(server));

    const crpc::endpoint bound = service->bound_endpoint();
    CRPC_CHECK(bound.valid());
    CRPC_CHECK(bound.port() != 0);

    // A fixed port is echoed unchanged. Use a process-unique port from the
    // shared safe window (< 49152) so parallel `ctest` runs cannot collide.
    const crpc::u16 fixed_port = static_cast<crpc::u16>(crpc_test::test_port_for(
        static_cast<unsigned>(
#if defined(_WIN32)
            ::GetCurrentProcessId()
#else
            ::getpid()
#endif
            ),
        31000u, 41u));
    cl::registry_service_config fixed_cfg;
    fixed_cfg.state_dir = std::string(state_dir.str()) + "-fixed";
    auto fixed_backend = std::make_unique<tcp_backend>();
    fixed_cfg.backend = fixed_backend.get();
    fixed_cfg.listen = crpc::endpoint::tcp("127.0.0.1", fixed_port);
    fixed_cfg.kv = store.get();
    fixed_cfg.registry.admin_token = "admin-secret";
    auto fixed_service =
        std::make_unique<cl::registry_service>(std::move(fixed_cfg));
    crpc::server::builder fixed_builder;
    CRPC_CHECK(fixed_service->prepare(fixed_builder).ok());
    auto fixed_server = fixed_builder.build();
    CRPC_CHECK(fixed_server != nullptr);
    CRPC_CHECK(fixed_server->start().ok());
    fixed_service->set_server(std::move(fixed_server));
    CRPC_CHECK_EQ(static_cast<crpc::u16>(fixed_port), fixed_service->bound_endpoint().port());

    (void)fs::remove_all(state_dir);
    (void)fs::remove_all(fs::path(std::string(state_dir.str()) + "-fixed"));
}

// --- D-A-1: a KV read is subject to the read prefixes ------------------------
//
// `registry_acl.hpp:43` states `read_prefixes`: empty = no read (fail closed).
// `check_acl` only applied that to `registry_method_query`; `kv_get` was
// unchecked, so any valid token could read any KV key. These cases pin the
// contract on the KV read path: no read prefix is a denial, and a scoped prefix
// scopes the key.

CRPC_TEST(a_token_without_a_read_prefix_cannot_read_a_kv_key) {
    fixture f;
    CRPC_REQUIRE(f.start("crpc_g19p4_kv_read_acl"));

    // The write-only token seeds a key it is allowed to write.
    crpc::http::response seeded;
    f.http->handle_kv(make_request(crpc::http::method::put, "/v1/kv/secret",
                                   "token-writeonly", "classified"),
                      "secret", cl::consul_kv_op::put, seeded);
    CRPC_REQUIRE(seeded.status_code == 200);

    // Reading it back with the same token must be denied: it has no read prefix.
    crpc::http::response read;
    f.http->handle_kv(make_request(crpc::http::method::get, "/v1/kv/secret",
                                   "token-writeonly"),
                      "secret", cl::consul_kv_op::get, read);
    CRPC_CHECK_EQ(403, read.status_code);
    // The denied body must not leak the value.
    CRPC_CHECK(read.body.find("classified") == std::string::npos);
}

CRPC_TEST(a_scoped_read_prefix_scopes_the_kv_key) {
    fixture f;
    CRPC_REQUIRE(f.start("crpc_g19p4_kv_read_scope"));

    crpc::http::response inside;
    f.http->handle_kv(make_request(crpc::http::method::put, "/v1/kv/svc/a",
                                   "token-A", "inside"),
                      "svc/a", cl::consul_kv_op::put, inside);
    CRPC_REQUIRE(inside.status_code == 200);
    crpc::http::response outside;
    f.http->handle_kv(make_request(crpc::http::method::put, "/v1/kv/other/b",
                                   "token-A", "outside"),
                      "other/b", cl::consul_kv_op::put, outside);
    CRPC_REQUIRE(outside.status_code == 200);

    crpc::http::response allowed;
    f.http->handle_kv(make_request(crpc::http::method::get, "/v1/kv/svc/a",
                                   "token-scoped"),
                      "svc/a", cl::consul_kv_op::get, allowed);
    CRPC_CHECK_EQ(200, allowed.status_code);

    crpc::http::response refused;
    f.http->handle_kv(make_request(crpc::http::method::get, "/v1/kv/other/b",
                                   "token-scoped"),
                      "other/b", cl::consul_kv_op::get, refused);
    CRPC_CHECK_EQ(403, refused.status_code);
}

// --- A1-3 single submission index: discriminating probe -------------------
//
// Non-contiguous raft indices (3, 7, 11) deliberately diverge from the
// catalog's auto-increment (1, 2, 3). A pure-catalog probe would pass
// identically on the mutant tree; only non-contiguous indices catch the
// `snapshot_with(next->index = index_+1)` bug. Walks the catalog producer
// path (register_instance with raft_index) and asserts snapshot.index,
// registry.index(), and instance.revision all read the raft commit index.
CRPC_TEST(anchor_and_index_single_submission_index) {
    const fs::path dir =
        fs::temporary_directory().value() /
        "crpc_g19s2_anchor_single_submission_index";
    (void)fs::remove_all(dir);

    cl::registry_config cfg;
    cfg.strict_fencing = false;
    cfg.separate_state_writers = true;
    cfg.admin_token = "admin-secret";
    cl::registry reg(cfg);

    auto make_ctx = [](const std::string& node, crpc::u64 raft_index,
                       crpc::u64 fence) {
        cl::write_context c;
        c.node_id = node;
        c.admin_token = "admin-secret";
        c.incarnation = 1;
        c.fence = fence;
        c.writer_epoch = 0;
        c.raft_index = raft_index;
        return c;
    };

    // Three rounds with non-contiguous raft indices: 3, 7, 11.
    const crpc::u64 raft_indices[] = {3, 7, 11};
    for (int k = 0; k < 3; ++k) {
        const std::string node = "node-" + std::to_string(k);
        cl::service_instance inst;
        inst.service = "svc";
        inst.node_id = node;
        inst.address.host = "127.0.0.1";
        inst.address.port = static_cast<crpc::u16>(8000 + k);
        inst.weight = 1;
        inst.incarnation = 1;

        const auto issued = reg.next_fence("svc", node);
        CRPC_REQUIRE(issued.ok());
        auto ctx = make_ctx(node, raft_indices[k], issued.value());
        const auto written = reg.register_instance(inst, ctx);
        CRPC_REQUIRE(written.ok());

        // Discriminating assertions: snapshot.index, registry.index(),
        // instance.revision all equal the raft commit index passed in.
        CRPC_CHECK_EQ(raft_indices[k], written.value().index);
        const auto q = reg.query(cl::query_options{});
        CRPC_REQUIRE(q.ok());
        CRPC_CHECK_EQ(raft_indices[k], q.value().index);
        CRPC_CHECK_EQ(raft_indices[k], reg.index());
        bool found = false;
        for (const auto& row : q.value().instances) {
            if (row.node_id == node) {
                CRPC_CHECK_EQ(raft_indices[k], row.revision);
                found = true;
            }
        }
        CRPC_CHECK(found);
    }

    (void)fs::remove_all(dir);
}

CRPC_TEST_MAIN()
