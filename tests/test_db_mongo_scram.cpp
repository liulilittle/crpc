// CRPC -- MongoDB SCRAM-SHA-1 proof correctness.
//
// The vectors are the MongoDB specification's SCRAM conversation for a pre-4.0
// SHA-1 credential (RFC 5802 §5 shape). They are fixed published constants, not
// values produced by this implementation: a client that computes the wrong
// passphrase, hashes with SHA-256, or emits a 32-byte proof cannot reproduce
// them. The SHA-256 case locks the existing path byte-for-byte.
#include "test_framework.hpp"

#include <cstddef>
#include <string>
#include <string_view>

#include <crpc/db/mongo/auth.hpp>

namespace {

using crpc::db::mongo::auth_mechanism;
using crpc::db::mongo::scram_client;

// The specification's conversation vector.
constexpr std::string_view kNonce = "fyko+d2lbbFgONRv9qkxdawL";
constexpr std::string_view kServerFirst =
    "r=fyko+d2lbbFgONRv9qkxdawLHo+Vgk7qvUOKUwuWLIWg4l/9SraGMHEE,"
    "s=rQ9ZY3MntBeuP3E1TDVC4w==,i=10000";

[[nodiscard]] std::string after(const std::string& text, std::string_view marker) {
    const std::size_t at = text.rfind(marker);
    return at == std::string::npos ? std::string{} : text.substr(at + marker.size());
}

} // namespace

CRPC_TEST(scram_sha1_proof_matches_specification_vector) {
    scram_client client("user", "pencil", auth_mechanism::scram_sha_1, std::string(kNonce));
    const auto final = client.on_server_first(kServerFirst);
    CRPC_REQUIRE(static_cast<bool>(final));
    // 20-byte proof encodes to 28 base64 characters; the SHA-256 path would be 44.
    CRPC_CHECK_EQ(std::string("MC2T8BvbmWRckDw8oWl5IVghwCY="),
                  after(final.value(), ",p="));
    CRPC_CHECK(client.on_server_final("v=UMWeI25JD1yNYZRMpZ4VHvhZ9e0=").ok());
}

CRPC_TEST(scram_sha256_path_is_unchanged) {
    scram_client client("user", "pencil", auth_mechanism::scram_sha_256, std::string(kNonce));
    const auto final = client.on_server_first(kServerFirst);
    CRPC_REQUIRE(static_cast<bool>(final));
    CRPC_CHECK_EQ(std::string("fcxTBTUhhBJxiTawvnusOxnQQJd8zkNnhPs/KqcvcvQ="),
                  after(final.value(), ",p="));
    CRPC_CHECK(client.on_server_final("v=TzqJVW8nNngZ9g1b/YWiO8s/ZlHqBL2op1blR7KqdmE=").ok());
}

CRPC_TEST(scram_sha1_proof_differs_from_sha256) {
    scram_client sha1("user", "pencil", auth_mechanism::scram_sha_1, std::string(kNonce));
    scram_client sha256("user", "pencil", auth_mechanism::scram_sha_256, std::string(kNonce));
    const auto a = sha1.on_server_first(kServerFirst);
    const auto b = sha256.on_server_first(kServerFirst);
    CRPC_REQUIRE(static_cast<bool>(a));
    CRPC_REQUIRE(static_cast<bool>(b));
    CRPC_CHECK(after(a.value(), ",p=") != after(b.value(), ",p="));
}

CRPC_TEST_MAIN()
