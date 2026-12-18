// CRPC -- HTTP/1.1 client request CRLF-injection regression tests.
//
// W11(3)/TDD red-green-mutation. These cases pin the contract that the H1 client
// rejects CRLF/NUL/control bytes in the request target, Host, and every header
// name/value *before* a single byte is written to the link (encode_error, zero
// bytes on the wire). Legal obs-text >= 0x80, SP, HTAB and full tchar token names
// must still pass byte-for-byte unchanged ("must not change when it must not").
//
// The capture_channel records exactly what client::send writes; read_some returns
// EOF so an accepted request ends in unknown_side_effect (18) -- a rejected one
// ends in encode_error (16) with an empty write buffer, which is the distinction
// these tests assert.
//
// NOTE (separate issue, deliberately NOT fixed here): to_token(method::extension)
// returns an empty string (message.cpp:581-595), so an extension method yields an
// empty request-line method. It has no causal relation to CRLF injection and is
// out of scope for this change; it is recorded in the execution report only.
#include <crpc/db/channel.hpp>
#include <crpc/error.hpp>
#include <crpc/http/client.hpp>
#include <crpc/http/message.hpp>
#include <crpc/span.hpp>

#include "test_framework.hpp"

#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <memory>
#include <string>
#include <vector>

namespace {

using crpc::db::channel;
using crpc::http::header;
using crpc::http::header_list;
using crpc::http::method;
using crpc::rpc_code;
using crpc::span;
using crpc::status;

class capture_channel final : public channel {
public:
    status write(span<const std::byte> data) override {
        written_.append(reinterpret_cast<const char*>(data.data()), data.size());
        return status{};
    }
    crpc::result<std::vector<std::byte>> read_exact(std::size_t) override {
        return crpc::rpc_error{rpc_code::eof, "no scripted response"};
    }
    crpc::result<std::size_t> read_some(span<std::byte>) override {
        return crpc::rpc_error{rpc_code::eof, "no scripted response"};
    }
    void close() noexcept override { closed_ = true; }
    [[nodiscard]] bool is_open() const noexcept override { return !closed_; }
    [[nodiscard]] const std::string& bytes() const noexcept { return written_; }

private:
    std::string written_;
    bool closed_ = false;
};

struct observation {
    std::string written;
    rpc_code code = rpc_code::ok;
};

std::vector<header> hdrs(std::initializer_list<header> list) {
    return std::vector<header>(list);
}

observation run_case(const std::string& host, const std::string& target,
                     const std::vector<header>& defaults,
                     const std::vector<header>& extras,
                     method verb = method::get) {
    auto link = std::unique_ptr<capture_channel>(new capture_channel());
    capture_channel* const raw = link.get();
    crpc::http::client_options options;
    options.host = host;
    header_list default_list;
    for (const header& item : defaults) {
        default_list.add(item.name, item.value);
    }
    options.default_headers = default_list;
    options.keep_alive = false;
    crpc::http::client client(std::move(options), std::move(link));
    const std::vector<std::byte> no_body;
    const auto result = client.send(verb, target,
                                     span<const std::byte>(no_body.data(), no_body.size()),
                                     span<const header>(extras.data(), extras.size()));
    return observation{raw->bytes(), result.code()};
}

observation run_text_case(method verb, const std::string& host, const std::string& target) {
    auto link = std::unique_ptr<capture_channel>(new capture_channel());
    capture_channel* const raw = link.get();
    crpc::http::client_options options;
    options.host = host;
    options.keep_alive = false;
    crpc::http::client client(std::move(options), std::move(link));
    const auto result = client.send_text(verb, target, "hello", "text/plain");
    return observation{raw->bytes(), result.code()};
}

std::string esc(const std::string& bytes) {
    std::string out;
    for (unsigned char c : bytes) {
        if (c == '\r') {
            out += "\\r";
        } else if (c == '\n') {
            out += "\\n";
        } else if (c == '\0') {
            out += "\\0";
        } else if (c >= 0x20 && c < 0x7f) {
            out += static_cast<char>(c);
        } else {
            char buffer[8];
            std::snprintf(buffer, sizeof buffer, "\\x%02x", c);
            out += buffer;
        }
    }
    return out;
}

void expect_rejected(const char* label, const observation& observed) {
    const std::string readable = esc(observed.written);
    std::printf("[CASE] %s CODE=%d WRITTEN_LEN=%zu RAW=[%s]\n", label,
                static_cast<int>(observed.code), observed.written.size(), readable.c_str());
    CRPC_CHECK(observed.code == rpc_code::encode_error);
    CRPC_CHECK(observed.written.empty());
}

void expect_passthrough(const char* label, const observation& observed,
                        const std::string& value) {
    const std::string readable = esc(observed.written);
    std::printf("[CTRL] %s CODE=%d WRITTEN_LEN=%zu CONTAINS_VALUE=%d RAW=[%s]\n",
                label, static_cast<int>(observed.code), observed.written.size(),
                observed.written.find(value) != std::string::npos ? 1 : 0, readable.c_str());
    CRPC_CHECK(observed.code != rpc_code::encode_error);
    CRPC_CHECK(observed.written.find(value) != std::string::npos);
}

} // namespace

CRPC_TEST(h1_rejects_target_crlf_smuggle) {
    expect_rejected("T1_target_crlf_smuggle",
                    run_case("victim.example",
                             "/a HTTP/1.1\r\nHost: evil.example\r\n\r\nGET /b",
                             hdrs({}), hdrs({})));
}

CRPC_TEST(h1_rejects_target_bare_lf) {
    expect_rejected("T2_target_bare_lf",
                    run_case("victim.example", "/a\nX-Smuggled: yes", hdrs({}), hdrs({})));
}

CRPC_TEST(h1_rejects_target_bare_cr) {
    expect_rejected("T3_target_bare_cr",
                    run_case("victim.example", "/a\rX-Smuggled: yes", hdrs({}), hdrs({})));
}

CRPC_TEST(h1_rejects_host_crlf) {
    expect_rejected("T4_host_crlf",
                    run_case("victim\r\nX-Injected: 1", "/", hdrs({}), hdrs({})));
}

CRPC_TEST(h1_rejects_extra_value_crlf) {
    expect_rejected("T5_extra_value_crlf",
                    run_case("victim.example", "/", hdrs({}),
                             hdrs({header{"X-Test", "a\r\nX-Smuggled: b"}})));
}

CRPC_TEST(h1_rejects_extra_name_crlf) {
    expect_rejected("T6_extra_name_crlf",
                    run_case("victim.example", "/", hdrs({}),
                             hdrs({header{"X\r\nX-Smuggled: b", "v"}})));
}

CRPC_TEST(h1_rejects_default_value_crlf) {
    expect_rejected("T7_default_value_crlf",
                    run_case("victim.example", "/",
                             hdrs({header{"X-Default", "a\r\nX-Smuggled: b"}}), hdrs({})));
}

CRPC_TEST(h1_rejects_extra_value_nul) {
    expect_rejected("T8_extra_value_nul",
                    run_case("victim.example", "/", hdrs({}),
                             hdrs({header{"X-Test", std::string("a\0b", 3)}})));
}

CRPC_TEST(h1_rejects_extra_value_obs_fold) {
    expect_rejected("T9_extra_value_obs_fold",
                    run_case("victim.example", "/", hdrs({}),
                             hdrs({header{"X-Test", "a\r\n\tb"}})));
}

CRPC_TEST(h1_keeps_legal_space_utf8_value) {
    expect_passthrough("C1_legit_space_utf8",
                       run_case("victim.example", "/p?q=a%20b", hdrs({}),
                                hdrs({header{"X-Note", "hello world \xC3\xA9"}})),
                       "hello world \xC3\xA9");
}

CRPC_TEST(h1_keeps_legal_htab_value) {
    expect_passthrough("C2_legit_htab",
                       run_case("victim.example", "/", hdrs({}),
                                hdrs({header{"X-Note", "a\tb"}})),
                       "a\tb");
}

CRPC_TEST(h1_keeps_legal_tchar_name) {
    const std::string token = "X!#$%&'*+-.^_`|~";
    expect_passthrough("C3_legit_token_name",
                       run_case("victim.example", "/", hdrs({}),
                                hdrs({header{token, "v"}})),
                       token + ": v");
}

CRPC_TEST(h1_keeps_legal_u2028_obs_text) {
    const std::string u2028 = "a\xE2\x80\xA8" "b";
    expect_passthrough("T10_legit_u2028",
                       run_case("victim.example", "/", hdrs({}),
                                hdrs({header{"X-Test", u2028}})),
                       u2028);
}

CRPC_TEST(h1_rejects_extension_method) {
    // method::extension maps to an empty token; sending it must be rejected
    // before any byte is written, not emitted as an empty-method request line.
    expect_rejected("M1_extension_send",
                    run_case("victim.example", "/target?x=1", hdrs({}), hdrs({}),
                             method::extension));
}

CRPC_TEST(h1_rejects_extension_method_via_send_text) {
    expect_rejected("M2_extension_send_text",
                    run_text_case(method::extension, "victim.example", "/target?x=1"));
}

CRPC_TEST(h1_keeps_known_methods_passthrough) {
    // The guard must not reject a legal token method: same path, method token
    // must appear verbatim at the start of the request line.
    expect_passthrough("M3_put",
                       run_case("victim.example", "/target?x=1", hdrs({}), hdrs({}),
                                method::put),
                       "PUT ");
    expect_passthrough("M4_post",
                       run_case("victim.example", "/target?x=1", hdrs({}), hdrs({}),
                                method::post),
                       "POST ");
    expect_passthrough("M5_get",
                       run_case("victim.example", "/target?x=1", hdrs({}), hdrs({}),
                                method::get),
                       "GET ");
}

CRPC_TEST(h1_rejects_empty_target) {
    // RFC 9112 request-line = method SP request-target SP HTTP-version; an
    // empty target would emit "GET  HTTP/1.1" (double SP), which is illegal.
    expect_rejected("E1_empty_target",
                    run_case("victim.example", "", hdrs({}), hdrs({})));
}

CRPC_TEST(h1_rejects_empty_target_via_send_text) {
    expect_rejected("E2_empty_target_send_text",
                    run_text_case(method::get, "victim.example", ""));
}

CRPC_TEST(h1_rejects_fragment_in_target) {
    // RFC 9110: a '#' fragment is not part of a request-target.
    expect_rejected("E3_fragment_path",
                    run_case("victim.example", "/doc#section-2", hdrs({}), hdrs({})));
}

CRPC_TEST(h1_rejects_fragment_only_target) {
    expect_rejected("E4_fragment_only",
                    run_case("victim.example", "#only-fragment", hdrs({}), hdrs({})));
}

CRPC_TEST(h1_keeps_asterisk_form_passthrough) {
    // asterisk-form "*" (OPTIONS *) is a legal request-target; the guard must
    // not over-reject by demanding a leading '/'.
    expect_passthrough("E5_asterisk",
                       run_case("victim.example", "*", hdrs({}), hdrs({}),
                                method::options),
                       "OPTIONS * HTTP/1.1");
}

CRPC_TEST(h1_keeps_legal_origin_form_passthrough) {
    // Normal origin-form targets still pass byte-for-byte ("must not change").
    expect_passthrough("E6_legal_origin",
                       run_case("victim.example", "/a/b?c=1", hdrs({}), hdrs({})),
                       "GET /a/b?c=1 HTTP/1.1");
}

// Serves a scripted reply in caller-sized chunks. Each read_some returns at most
// one chunk, so a terminator CR at the end of a chunk and its LF in the next
// chunk reaches the client's line_reader exactly as a real TCP split would.
class scripted_reply_channel final : public channel {
public:
    scripted_reply_channel(std::string reply, std::size_t chunk)
        : reply_(std::move(reply)), chunk_(chunk) {}

    status write(span<const std::byte>) override { return status{}; }

    crpc::result<std::vector<std::byte>> read_exact(std::size_t count) override {
        std::vector<std::byte> out;
        while (out.size() < count) {
            std::byte one[1];
            const auto got = read_some(span<std::byte>(one, 1));
            if (!got) {
                return got.error();
            }
            if (got.value() == 0) {
                return crpc::rpc_error{rpc_code::eof, "scripted reply ran dry"};
            }
            out.push_back(one[0]);
        }
        return out;
    }

    crpc::result<std::size_t> read_some(span<std::byte> buffer) override {
        if (offset_ >= reply_.size() || buffer.empty()) {
            return crpc::rpc_error{rpc_code::eof, "scripted reply ran dry"};
        }
        const std::size_t take =
            std::min(buffer.size(), std::min(chunk_, reply_.size() - offset_));
        std::memcpy(buffer.data(), reply_.data() + offset_, take);
        offset_ += take;
        return take;
    }

    void close() noexcept override {}

private:
    std::string reply_;
    std::size_t chunk_;
    std::size_t offset_ = 0;
};

// Drives the production line_reader::line() through a scripted channel. The
// status line content is exactly 8192 bytes (the client's hard-coded line
// limit): "HTTP/1.1 200 " plus 8179 reason bytes. The reply is delivered in
// `chunk`-sized reads. With a chunk boundary just after the status line's CR,
// the no-newline branch of line() sees 8193 buffered bytes; only a correct
// "subtract the pending terminator CR" guard lets it wait for the LF. A whole
// reply in one read takes the newline branch and is the control that must pass
// on both stock and fixed code.
static bool client_accepts_status_line(std::size_t chunk) {
    std::string status = "HTTP/1.1 200 ";
    status.append(8179, 'X');
    CRPC_CHECK(status.size() == 8192);
    const std::string reply = status + "\r\n"
                              "Content-Length: 0\r\n"
                              "\r\n";
    auto link = std::unique_ptr<scripted_reply_channel>(
        new scripted_reply_channel(reply, chunk));
    crpc::http::client_options options;
    options.host = "victim.example";
    crpc::http::client client(std::move(options), std::move(link));
    const auto result = client.send_text(method::get, "/", "", "");
    return result.ok() && result.value().status_code == 200;
}

CRPC_TEST(h1_status_line_crlf_split_across_reads_is_accepted) {
    // Control: the whole reply in one read takes the newline branch.
    CRPC_CHECK(client_accepts_status_line(std::size_t(1) << 20));
    // CR is the last byte of the first read (8192 content + CR), LF in the next.
    CRPC_CHECK(client_accepts_status_line(8193));
    // One byte per read: the CR is again seen with no LF following yet.
    CRPC_CHECK(client_accepts_status_line(1));
}

CRPC_TEST_MAIN()
