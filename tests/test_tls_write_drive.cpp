// CRPC -- C1 regression: a multi-record TLS write must self-drive to
// completion from its own successful transport completions, with no later
// on_data()/resume_read()/other external drive event.
//
// TDD note: on the unfixed product (write_drive_again_ absent) the first
// deferred transport completion does not re-drive try_write_locked(), so the
// write stalls after the first 16 KiB record and the completion never fires.
// The tests below are RED on stock and GREEN with the Plan B fix.
#include <crpc/io/tls.hpp>

#include "test_framework.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <new>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#if !defined(CRPC_HAVE_OPENSSL)

CRPC_TEST(tls_write_drive_openssl_not_available) {
    std::printf("SKIP test_tls_write_drive: OpenSSL not available\n");
}

#else

#include <atomic>
#include <fstream>

namespace {

using namespace crpc;
using namespace crpc::io;

// Self-signed CN=localhost pair, identical to the other TLS test fixtures.
const char* const k_certificate_pem = R"PEM(-----BEGIN CERTIFICATE-----
MIIDJTCCAg2gAwIBAgIUSVax/lUOko/4wf8wfSFXnkmnYMcwDQYJKoZIhvcNAQEL
BQAwFDESMBAGA1UEAwwJbG9jYWxob3N0MB4XDTI2MTAxODE5NDgyNloXDTM2MTAx
NTE5NDgyNlowFDESMBAGA1UEAwwJbG9jYWxob3N0MIIBIjANBgkqhkiG9w0BAQEF
AAOCAQ8AMIIBCgKCAQEAwtVMZ5c03tzrbfYVTVlVPL5VCgiYExGbDYTiCo2gWJDW
+saByjshliss/ClsVoFhpXnfN/V2kR+Qnyt0UJSdqop8RZNMjMwX1QXwavnWwnm+
pKZimBv4iBhDAsNfzTLSLPOMnhD4ftc/yUuAJuyHp0noeZgp3BAz5ADbpmpy79fK
AsWngKpRvOVfM7U1TWkaQ9drveB+k/JRAB5AefsQ/RNQeTtNmKJzn4EJtNvJHWR3
U1bsRSDZTi60dikGTUK6K7uSzcLwAaBKNZ8mMSBq4GCbXluWzQtrfv5qZgqwIpmM
uN4v/b1ckWBTowRKWqz2BUfHmCtKlFXGWGwFIBXLMwIDAQABo28wbTAdBgNVHQ4E
FgQUqSLZfJ8oNw8+Yx88UUDrLksbV/kwHwYDVR0jBBgwFoAUqSLZfJ8oNw8+Yx88
UUDrLksbV/kwDwYDVR0TAQH/BAUwAwEB/zAaBgNVHREEEzARgglsb2NhbGhvc3SH
BH8AAAEwDQYJKoZIhvcNAQELBQADggEBAFVk6BxPdMobMgtr0XIp032H5UnbIUIg
e4GxqsDeI+OCiGsMxNgwFcRHa0InLV8cA9wtQsVteTnPPkB8A979F43p+tFFwo01
yFbsfHxbOOdj8WRqtnJKF2xHL5aJWrqSuKLaRlNpqF8y3S0WonetjV8DqrGgDoO9
IqtsMlZvtQIt5ZwoQpYfw1zY+fYMte/F95o0hvFZPvtALif9EsWmjZ0zDUYVhQLY
cMNxmeN4Auxql8tNAX40nOv2specsbXqGV6UM/qyZXUarWVSDLn/mOHu8uFSSora
ZRqZd8mEpodmtGRWyup61t1rBtcBeAR8Q5PijHwuLfsrPjQX0bU8Qs0=
-----END CERTIFICATE-----
)PEM";

const char* const k_private_key_pem = R"PEM(-----BEGIN PRIVATE KEY-----
MIIEvQIBADANBgkqhkiG9w0BAQEFAASCBKcwggSjAgEAAoIBAQDC1UxnlzTe3Ott
9hVNWVU8vlUKCJgTEZsNhOIKjaBYkNb6xoHKOyGWKyz8KWxWgWGled839XaRH5Cf
K3RQlJ2qinxFk0yMzBfVBfBq+dbCeb6kpmKYG/iIGEMCw1/NMtIs84yeEPh+1z/J
S4Am7IenSeh5mCncEDPkANumanLv18oCxaeAqlG85V8ztTVNaRpD12u94H6T8lEA
HkB5+xD9E1B5O02YonOfgQm028kdZHdTVuxFINlOLrR2KQZNQroru5LNwvABoEo1
nyYxIGrgYJteW5bNC2t+/mpmCrAimYy43i/9vVyRYFOjBEparPYFR8eYK0qUVcZY
bAUgFcszAgMBAAECggEADpIPZo3cfTBDW760ECFL/8DHhk+8jmyEzn7aEr+jDAyP
me3fhfq5w8u9z6vfYhwcloNQlL7thjk4l8FoWksK/Cvi0vyK6dqs4O2n8bAhMKZp
11FpfTEA+1iT0QXrHmLxwefYOSKmxYGeemou5CT7Q3ZXsERCGSbjDTxH26BesR4D
ZdhnmTmI2IibmhFghQ3RmEnDkSQUsJQH/sichLloh7T7JQw7hc78X3gMFbrN1un7
ztYHKBAdHzAEfPsYOA70iE+ZEk/CswXDHVGoLm5ob4ralaz2BAAPSnMnRC3uVrMB
vQbd/r6/oynsxVYbXqJTCoMCiVIJK34Wo/EQmC2q9QKBgQD7fhw+ZR2fKfZfdbYH
69EFDkuMSAATNiMSwA//DzSPqZyUHjKDp67i9gblZv1inB+Ijq+0cXID23k2gOee
MPdNb9dU64Rua3M1uUrJUO1W8nbBXOc0gwbpVixVDDhhaWxrNnYSSUVeLQdUT+sL
qZltBsTUTEKTfNyPNhTFzNPmfQKBgQDGUzmwMqxEtUdi+77QR8y3ePE80EQSA7bj
6kaUx6y3FanclxlwSDSPFHq/leT4KURNkiB54zMECoYmynSTSkJA0ZQhyZTxD+E2
w2mWKVZ0cuZNRcFAXb15eJCrGfLE4ATqR9BTzZ+THHANffhuoOZ1RIAXrTSk8H6d
TtdCL3A3bwKBgQCXAY8F7AMQScr0YKKPOQpFZeL49VaOMoh2vrocJU4jIO2yhjtA
kBPTlXRolCF671GD1mEsEJ4sMMEkd9wbQT2M0qXSCKR5BK2lyX9dR+lqtqWVzynI
fxBMVQDDhFXqL7n42jelHTe4p4LqHh583zYPn+vZqXykQGnS1987MZTepQKBgGyE
lYhH8eMWnh0XSu2EnAu4baes/dItniFPy5cVOvhjLjK5qv25RKkVt6SlTEhNrEYV
sxd+rieD6qvHE8qUU3RMORXTy1+sJLtmaZv0uo21YTbe+ENUB50zz1UQObpoKchX
yzJPzQUeBmIbj5hZCkEYXk6WQ7wMq/s/bKGWe3yZAoGAY5cSINXJh9m3HJkjwHJr
h58rfZGiCy23Gl3QQ/veFaXF+DiTjzOajwrfj6Y3YczUjXuDboZtW2jNoAzVzQ7j
+HK7wJJuL+WYGbJDyEQeqP/c+05xPjR2fAMViIYXsvjrcyN2TNribUuPWQh8hX6k
EuiE3CkD964BIkYwKf5Ia9U=
-----END PRIVATE KEY-----
)PEM";

struct pem_files {
    std::string certificate;
    std::string private_key;
    pem_files() {
        std::string dir = ".";
#if defined(_MSC_VER)
        char* value = nullptr;
        std::size_t value_size = 0;
        if (_dupenv_s(&value, &value_size, "CRPC_TEST_CERT_DIR") == 0 &&
            value != nullptr) {
            dir = value;
            std::free(value);
        }
#else
        const char* value = std::getenv("CRPC_TEST_CERT_DIR");
        if (value != nullptr) {
            dir = value;
        }
#endif
        certificate = dir + "/crpc_test_tls_write_drive_cert.pem";
        private_key = dir + "/crpc_test_tls_write_drive_key.pem";
        write(certificate, k_certificate_pem);
        write(private_key, k_private_key_pem);
    }
    static void write(const std::string& path, const char* data) {
        std::ofstream file(path, std::ios::binary | std::ios::trunc);
        file.write(data, static_cast<std::streamsize>(std::strlen(data)));
    }
};

const pem_files& certificates() {
    static const pem_files files;
    return files;
}

struct wire {
    std::vector<std::byte> inbox;
};

// Forwards every ciphertext record to the peer but defers each completion until
// flush() is called from OUTSIDE the transport push / pump_tx stack. This models
// a server that has not sent a response yet: no on_data()/drive() event arrives
// on the client after the write is pushed.
class deferred_sink final : public sink {
public:
    explicit deferred_sink(wire& peer) noexcept : peer_(peer) {}
    void push(span<const std::byte> data, completion* c) noexcept override {
        if (!data.empty()) {
            peer_.inbox.insert(peer_.inbox.end(), data.begin(), data.end());
        }
        ++push_count_;
        if (c != nullptr) {
            pending_.push_back(c);
            pending_bytes_.push_back(data.size());
        }
    }
    std::size_t flush() noexcept {
        std::vector<completion*> cs = std::move(pending_);
        std::vector<std::size_t> bs = std::move(pending_bytes_);
        pending_.clear();
        pending_bytes_.clear();
        for (std::size_t i = 0; i < cs.size(); ++i) {
            cs[i]->complete(io_result{{}, bs[i]});
        }
        return cs.size();
    }
    [[nodiscard]] bool has_pending() const noexcept { return !pending_.empty(); }
    [[nodiscard]] int push_count() const noexcept { return push_count_; }

private:
    wire& peer_;
    int push_count_ = 0;
    std::vector<completion*> pending_;
    std::vector<std::size_t> pending_bytes_;
};

class inline_sink final : public sink {
public:
    explicit inline_sink(wire& peer) noexcept : peer_(peer) {}
    void push(span<const std::byte> data, completion* c) noexcept override {
        if (!data.empty()) {
            peer_.inbox.insert(peer_.inbox.end(), data.begin(), data.end());
        }
        if (c != nullptr) {
            c->complete(io_result{{}, data.size()});
        }
    }
private:
    wire& peer_;
};

class recording_source final : public source {
public:
    std::size_t on_data(span<const std::byte> data) noexcept override {
        bytes.insert(bytes.end(), data.begin(), data.end());
        return data.size();
    }
    void on_eof() noexcept override {}
    void on_error(std::error_code) noexcept override {}
    std::vector<std::byte> bytes;
};

class counting_completion final : public completion {
public:
    void complete(io_result r) noexcept override {
        ++calls;
        result = r;
    }
    int calls = 0;
    io_result result{};
};

void deliver(wire& incoming, source& target) {
    std::vector<std::byte> data;
    data.swap(incoming.inbox);
    std::size_t offset = 0;
    while (offset < data.size()) {
        const std::size_t used = target.on_data(
            span<const std::byte>(data.data() + offset, data.size() - offset));
        if (used == 0) {
            incoming.inbox.assign(data.begin() + static_cast<std::ptrdiff_t>(offset),
                                  data.end());
            return;
        }
        offset += (std::min)(used, data.size() - offset);
    }
}

std::unique_ptr<tls_context> make_context(tls_role role, tls_verify_mode verify) {
    tls_config config;
    config.role = role;
    config.verify = verify;
    config.certificate_chain = certificates().certificate;
    config.private_key = certificates().private_key;
    if (verify == tls_verify_mode::peer) {
        config.ca_bundle = certificates().certificate;
    }
    config.min_version = tls_version::tls_1_2;
    config.max_version = tls_version::tls_1_3;
    std::error_code ec;
    auto context = tls_context::create(config, ec);
    CRPC_CHECK(!ec);
    return context;
}

// Fully connected client/server pair. The client's transport is `deferred`,
// the server's is inline. No thread is started; every pump is explicit.
struct fixture {
    wire client_wire;
    wire server_wire;
    deferred_sink client_transport{server_wire};
    inline_sink server_transport{client_wire};
    std::unique_ptr<tls_context> client_context;
    std::unique_ptr<tls_context> server_context;
    std::unique_ptr<tls_stream> client;
    std::unique_ptr<tls_stream> server;
    recording_source client_app;
    recording_source server_app;

    fixture() {
        client_context = make_context(tls_role::client, tls_verify_mode::peer);
        server_context = make_context(tls_role::server, tls_verify_mode::none);
        if (!client_context || !server_context) {
            return;
        }
        std::error_code ec;
        client = tls_stream::create(client_transport, *client_context, "localhost", ec);
        if (ec || !client) {
            return;
        }
        server = tls_stream::create(server_transport, *server_context, "", ec);
        if (ec || !server) {
            return;
        }
        client->bind_source(&client_app);
        server->bind_source(&server_app);
        for (int i = 0; i < 1000 &&
             !(client->handshake_complete() && server->handshake_complete()); ++i) {
            if (!client_wire.inbox.empty()) {
                deliver(client_wire, *client);
            }
            if (!server_wire.inbox.empty()) {
                deliver(server_wire, *server);
            }
            if (client_transport.has_pending()) {
                client_transport.flush();
            }
        }
    }

    [[nodiscard]] bool ready() const noexcept {
        return client != nullptr && server != nullptr &&
               client->handshake_complete() && server->handshake_complete();
    }

    // Pumps ciphertext to the peer and drains deferred completions, but never
    // calls resume_read()/on_data() on the client: this is the "server is
    // waiting for the full request" window that exposes C1.
    void pump_no_client_drive(int rounds) {
        for (int i = 0; i < rounds; ++i) {
            if (!server_wire.inbox.empty()) {
                deliver(server_wire, *server);
            }
            if (client_transport.has_pending()) {
                client_transport.flush();
            }
        }
    }
};

std::vector<std::byte> make_payload(std::size_t n, unsigned mult, unsigned add) {
    std::vector<std::byte> payload(n);
    for (std::size_t i = 0; i < n; ++i) {
        payload[i] = static_cast<std::byte>(i * mult + add);
    }
    return payload;
}

} // namespace

// C1 core: a 96 KiB (6-record) write with a deferred-completion sink must
// complete on its own, with NO resume_read()/on_data() on the client after the
// push. On stock the completion never fires and only the first record arrives.
CRPC_TEST(tls_write_drive_multi_record_self_drives) {
    fixture f;
    CRPC_REQUIRE(f.ready());

    constexpr std::size_t k_payload = 96 * 1024;
    std::vector<std::byte> payload = make_payload(k_payload, 29u, 11u);
    counting_completion written;
    f.client->push(span<const std::byte>(payload.data(), payload.size()), &written);

    f.pump_no_client_drive(120);

    CRPC_CHECK_EQ(written.calls, 1);
    CRPC_CHECK(written.result.ok());
    CRPC_CHECK_EQ(written.result.bytes, k_payload);
    CRPC_CHECK_EQ(f.server_app.bytes.size(), k_payload);
    if (f.server_app.bytes.size() == k_payload) {
        bool same = true;
        for (std::size_t i = 0; i < k_payload; ++i) {
            if (f.server_app.bytes[i] != static_cast<std::byte>(i * 29u + 11u)) {
                same = false;
                break;
            }
        }
        CRPC_CHECK(same);
    }
}

// Conforming control: a single small write (<= one 16 KiB record) completes
// synchronously inside push(), independent of the multi-record fix.
CRPC_TEST(tls_write_drive_small_write_completes_inline) {
    fixture f;
    CRPC_REQUIRE(f.ready());

    const char text[] = "a single short record";
    counting_completion written;
    f.client->push(span<const std::byte>(
                       reinterpret_cast<const std::byte*>(text), sizeof(text) - 1),
                   &written);
    CRPC_CHECK_EQ(written.calls, 1);
    CRPC_CHECK(written.result.ok());
    CRPC_CHECK_EQ(written.result.bytes, sizeof(text) - 1);

    for (int i = 0; i < 4000 && f.server_app.bytes.size() < sizeof(text) - 1; ++i) {
        if (!f.server_wire.inbox.empty()) {
            deliver(f.server_wire, *f.server);
        }
    }
    CRPC_CHECK_EQ(f.server_app.bytes.size(), sizeof(text) - 1);
    if (f.server_app.bytes.size() == sizeof(text) - 1) {
        CRPC_CHECK(std::memcmp(f.server_app.bytes.data(), text,
                               sizeof(text) - 1) == 0);
    }
}

// Conforming control: even on the stock build, an explicit resume_read() drives
// the remaining records to completion. This proves the only missing piece is the
// self-drive event and must stay green before and after the fix.
CRPC_TEST(tls_write_drive_explicit_resume_recovers) {
    fixture f;
    CRPC_REQUIRE(f.ready());

    constexpr std::size_t k_payload = 128 * 1024;
    std::vector<std::byte> payload = make_payload(k_payload, 7u, 3u);
    counting_completion written;
    f.client->push(span<const std::byte>(payload.data(), payload.size()), &written);

    for (int i = 0; i < 8000 && written.calls == 0; ++i) {
        f.client->resume_read();
        if (!f.server_wire.inbox.empty()) {
            deliver(f.server_wire, *f.server);
        }
        if (f.client_transport.has_pending()) {
            f.client_transport.flush();
        }
    }
    CRPC_CHECK_EQ(written.calls, 1);
    CRPC_CHECK(written.result.ok());
    CRPC_CHECK_EQ(written.result.bytes, k_payload);
    // The completion runs before drive_once()'s trailing pump_tx(), so the
    // final record can still be in the wire inbox when the loop above stops.
    for (int i = 0; i < 200 && f.server_app.bytes.size() < k_payload; ++i) {
        if (!f.server_wire.inbox.empty()) {
            deliver(f.server_wire, *f.server);
        }
        if (f.client_transport.has_pending()) {
            f.client_transport.flush();
        }
    }
    CRPC_CHECK_EQ(f.server_app.bytes.size(), k_payload);
}

// V7 same-type: the paired decorator entry points forward push()/resume() to
// the same impl stream. A multi-record write through make_tls_sink() must also
// self-drive from its own transport completions, with no read-side event on the
// source half after the push.
CRPC_TEST(tls_write_drive_paired_decorator_self_drives) {
    wire client_wire;
    wire server_wire;
    deferred_sink client_transport(server_wire);
    inline_sink server_transport(client_wire);

    auto client_context = make_context(tls_role::client, tls_verify_mode::peer);
    auto server_context = make_context(tls_role::server, tls_verify_mode::none);
    CRPC_REQUIRE(client_context != nullptr && server_context != nullptr);

    std::error_code ec;
    auto server = tls_stream::create(server_transport, *server_context, "", ec);
    CRPC_REQUIRE(server != nullptr && !ec);

    auto client_source =
        make_tls_source(client_transport, *client_context, "localhost");
    auto client_sink =
        make_tls_sink(client_transport, *client_context, "localhost");
    CRPC_REQUIRE(client_source != nullptr && client_sink != nullptr);

    recording_source client_app;
    recording_source server_app;
    bind_tls_source(*client_source, &client_app);
    server->bind_source(&server_app);

    for (int i = 0; i < 1000 && !server->handshake_complete(); ++i) {
        if (!client_wire.inbox.empty()) {
            deliver(client_wire, *client_source);
        }
        if (!server_wire.inbox.empty()) {
            deliver(server_wire, *server);
        }
        if (client_transport.has_pending()) {
            client_transport.flush();
        }
        tls_resume_read(*client_source);
    }
    CRPC_REQUIRE(server->handshake_complete());

    constexpr std::size_t k_payload = 96 * 1024;
    std::vector<std::byte> payload = make_payload(k_payload, 13u, 5u);
    counting_completion written;
    client_sink->push(span<const std::byte>(payload.data(), payload.size()),
                      &written);

    // No tls_resume_read()/on_data() on the source half after the push.
    for (int i = 0; i < 120; ++i) {
        if (!server_wire.inbox.empty()) {
            deliver(server_wire, *server);
        }
        if (client_transport.has_pending()) {
            client_transport.flush();
        }
    }
    CRPC_CHECK_EQ(written.calls, 1);
    CRPC_CHECK(written.result.ok());
    CRPC_CHECK_EQ(written.result.bytes, k_payload);
    CRPC_CHECK_EQ(server_app.bytes.size(), k_payload);
}

#endif // CRPC_HAVE_OPENSSL

CRPC_TEST_MAIN()
