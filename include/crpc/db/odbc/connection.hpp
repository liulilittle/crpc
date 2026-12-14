// CRPC -- an ODBC bridge: the driver-backed adapter for engines without a usable public
// wire protocol.
//
// Microsoft Access is the reason this exists. Jet/ACE has no published wire protocol, and
// reverse-engineering its page format would be both enormous and version-fragile; every
// maintained client goes through ODBC or OLE DB. So this adapter drives the ODBC API and
// stays honest about what it is: a bridge, not a protocol implementation.
//
// Two consequences follow from that, and both are visible in the API:
//
//   * the driver decides which SQL dialect is accepted, so nothing here rewrites or
//     validates SQL text beyond refusing to splice parameters into it;
//   * a driver reports errors as SQLSTATE plus a native code plus a message, and those are
//     what a caller needs, so they are carried through instead of being collapsed into a
//     single "query failed".
//
// Parameter binding uses ODBC's own parameter arrays, so a value never appears in the SQL
// text. `?` is ODBC's placeholder, which is also what this API documents.
#ifndef CRPC_DB_ODBC_CONNECTION_HPP
#define CRPC_DB_ODBC_CONNECTION_HPP

#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include <crpc/config.hpp>
#include <crpc/db/connection.hpp>
#include <crpc/db/types.hpp>
#include <crpc/error.hpp>
#include <crpc/span.hpp>

#if defined(CRPC_HAVE_ODBC)
// The ODBC types stay out of this header: callers only see the shapes below, and a build
// without ODBC still compiles everything that includes it.
#endif

namespace crpc {
namespace db {
namespace odbc {

// The binding decisions the adapter makes, kept as pure functions so a case can pin them
// without a live driver. `map_sqlstate` and these helpers are the parts of the bridge that
// answer "what value goes on the wire" and "what connection string is handed over"; the
// driver call that consumes the answer lives in connection.cpp. Keeping the decision apart
// from the call is what lets a test catch a wrong-field read or a dropped credential in
// either build form (with or without CRPC_HAVE_ODBC).
namespace detail {

// The integer ODBC binds for `value`. int64/boolean come from int_value; uint64 comes
// from uint_value (the two are separate fields in `parameter`, not a union). A uint64
// above INT64_MAX must be rejected by the caller before binding -- see
// `odbc_uint64_exceeds_int64` -- because the C type ODBC binds is signed and there is no
// unsigned 64-bit C type to preserve it.
[[nodiscard]] inline std::int64_t odbc_integer_value(const parameter& value) noexcept {
    if (value.type == db_type::uint64) {
        return static_cast<std::int64_t>(value.uint_value);
    }
    if (value.type == db_type::boolean) {
        return value.int_value != 0 ? 1 : 0;
    }
    return value.int_value;
}

// True when `value` is a uint64 that cannot be represented by the signed 64-bit bind.
[[nodiscard]] inline bool odbc_uint64_exceeds_int64(const parameter& value) noexcept {
    return value.type == db_type::uint64 &&
           value.uint_value > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max());
}

// True when `connection_string` already declares the given keyword. ODBC keywords are
// case-insensitive and may be embedded in a braced value, so this checks keyword tokens.
[[nodiscard]] inline bool has_connection_keyword(std::string_view connection_string,
                                                 std::string_view keyword) noexcept {
    // ODBC keywords are case-insensitive. Compare with a fold rather than a locale (the
    // keyword alphabet is ASCII, and a locale would make the result depend on the machine).
    const auto equal_fold = [](char a, char b) noexcept {
        const auto upper = [](char c) noexcept {
            return c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c;
        };
        return upper(a) == upper(b);
    };
    // A keyword starts at the beginning of the string or just after a ';', optionally
    // preceded by whitespace, and ends at '=' (again optionally with whitespace).
    for (std::size_t pos = 0; pos <= connection_string.size();) {
        while (pos < connection_string.size() &&
               (connection_string[pos] == ' ' || connection_string[pos] == '\t')) {
            ++pos;
        }
        bool matched = pos + keyword.size() <= connection_string.size();
        for (std::size_t i = 0; matched && i < keyword.size(); ++i) {
            matched = equal_fold(connection_string[pos + i], keyword[i]);
        }
        if (matched) {
            std::size_t end = pos + keyword.size();
            while (end < connection_string.size() &&
                   (connection_string[end] == ' ' || connection_string[end] == '\t')) {
                ++end;
            }
            if (end < connection_string.size() && connection_string[end] == '=') {
                return true;
            }
        }
        // Split at the next ';' outside a braced value. ODBC braced values do not nest:
        // inside a value '{' is literal, the first unescaped '}' closes it, and '}}' is one
        // literal '}'. A ';' inside a value belongs to the value, not to the keyword list.
        const std::size_t next = [&]() {
            bool in_value = false;
            for (std::size_t i = pos; i < connection_string.size(); ++i) {
                const char c = connection_string[i];
                if (c == '{') {
                    if (!in_value) {
                        in_value = true;
                    }
                } else if (c == '}') {
                    if (in_value) {
                        if (i + 1 < connection_string.size() && connection_string[i + 1] == '}') {
                            ++i;
                        } else {
                            in_value = false;
                        }
                    }
                } else if (c == ';' && !in_value) {
                    return i;
                }
            }
            return std::string_view::npos;
        }();
        if (next == std::string_view::npos) {
            break;
        }
        pos = next + 1;
    }
    return false;
}

// Escapes one UID/PWD value per the ODBC connection-string grammar: a value containing a
// special character is wrapped in braces, and an embedded '}' is doubled.
[[nodiscard]] inline std::string escape_connection_value(std::string_view value) {
    bool needs_braces = false;
    for (const char c : value) {
        if (c == ';' || c == '{' || c == '}' || c == '(' || c == ')' || c == ',' || c == '?' ||
            c == '*' || c == '=' || c == '!' || c == '@' || c == '[' || c == ']') {
            needs_braces = true;
            break;
        }
    }
    if (!needs_braces) {
        return std::string(value);
    }
    std::string out;
    out.reserve(value.size() + 2);
    out.push_back('{');
    for (const char c : value) {
        out.push_back(c);
        if (c == '}') {
            out.push_back('}');
        }
    }
    out.push_back('}');
    return out;
}

// Adds UID/PWD keywords to `connection_string` for the non-empty credentials, unless the
// corresponding keyword is already present (first occurrence wins; do not duplicate).
// Both fields empty leaves the string untouched, preserving pass-through behaviour.
[[nodiscard]] inline std::string append_credentials(std::string_view connection_string,
                                                    std::string_view user,
                                                    std::string_view password) {
    std::string out(connection_string);
    const auto append = [&out](std::string_view keyword, std::string_view value) {
        const bool needs_separator = !out.empty() && out.back() != ';';
        if (needs_separator) {
            out.push_back(';');
        }
        out.append(keyword);
        out.push_back('=');
        out.append(escape_connection_value(value));
        out.push_back(';');
    };
    if (!user.empty() && !has_connection_keyword(connection_string, "UID")) {
        append("UID", user);
    }
    if (!password.empty() && !has_connection_keyword(connection_string, "PWD")) {
        append("PWD", password);
    }
    return out;
}

} // namespace detail

struct connection_options {
    // The connection string handed to the driver verbatim, for example
    //   "Driver={Microsoft Access Driver (*.mdb)};Dbq=C:\\data\\app.mdb;"
    // It is passed through rather than assembled from parts: every driver has its own
    // keywords, and guessing them would break the ones that differ.
    std::string connection_string;

    // Optional credentials. When non-empty and the connection string does not already
    // carry the corresponding keyword, they are appended as UID=/PWD= before the string is
    // handed to the driver. If the connection string already contains a UID= or PWD=
    // keyword, that value wins and the field is ignored (the driver uses the first
    // occurrence), so values embedded in the string take priority over these fields.
    std::string user;
    std::string password;

    // Login timeout in seconds; 0 waits indefinitely, which is never what a caller wants
    // in a service, so the default is finite.
    std::uint32_t login_timeout_seconds = 15;

    // How long a single statement may run, in seconds. 0 means the driver's default.
    std::uint32_t query_timeout_seconds = 0;

    // A result set is materialised before `query()` returns, so these bound it. Exceeding
    // either fails with `resource_exhausted` instead of growing memory.
    std::size_t max_result_rows = 1'000'000;
    std::size_t max_result_bytes = 256u * 1024u * 1024u;
};

// True when this build has the ODBC bridge at all.
[[nodiscard]] CRPC_API bool available() noexcept;

// The drivers this machine offers, by name. Useful for building a connection string
// without guessing which driver is installed, which is the usual reason an ODBC
// connection fails on a machine that looks correctly configured.
[[nodiscard]] CRPC_API result<std::vector<std::string>> list_drivers();

// One ODBC session. Transactions use ODBC's own model rather than a driver's SQL dialect:
// `begin()` puts the connection into manual commit, `commit()` and `rollback()` end the
// transaction with `SQLEndTran` and restore autocommit, and `in_transaction()` reads the
// commit mode back from the driver. Sending `BEGIN TRANSACTION` as text instead would be
// one dialect among many, and the connection's state would be a local guess rather than
// something the driver reports. A driver that refuses manual commit reports its own error
// through `last_sqlstate()`.
//
// The scope of that state is the one this class controls: a transaction started with
// `begin()`. A `BEGIN TRANSACTION` sent through `query()` is invisible here, because the
// driver's commit mode does not change, so `in_transaction()` will keep answering false
// and the pool will treat the session as clean. Start transactions with `begin()`.
//
// One consequence of the manual-commit model is worth stating: when the *server* aborts a
// transaction on its own (a deadlock victim, `XACT_ABORT ON`, a batched error that rolls
// back), the work done earlier in that transaction is gone, and `SQLEndTran` answers
// success anyway -- it succeeds on a connection with no transaction to end. So `commit()`
// reports success, while the rows are not there. A successful `commit()` means the driver
// ended whatever transaction it had; it does not mean the data survived. The statement
// that caused the abort is what reports it, so treat a failed statement inside a
// transaction as possibly ending it rather than trusting the final `commit()`.
class CRPC_API connection final : public db::connection {
public:
    // Connects with `options`. On failure the driver's SQLSTATE and message are in
    // `connect_error()`.
    explicit connection(connection_options options);
    ~connection() override;

    [[nodiscard]] status ping() override;
    [[nodiscard]] bool in_transaction() const noexcept override;

    [[nodiscard]] status begin() override;
    [[nodiscard]] status commit() override;
    [[nodiscard]] status rollback() override;

    // Runs `sql`. `?` placeholders are bound from `params` in order; a value is never
    // spliced into the text. `*out` receives the first result set, or a cursor with an
    // affected-row count and no columns.
    [[nodiscard]] status query(std::string_view sql, span<const parameter> params,
                               result_set** out) override;

    void close() noexcept override;
    [[nodiscard]] bool is_open() const noexcept override;

    // Diagnostics.
    [[nodiscard]] const rpc_error& connect_error() const noexcept { return connect_error_; }
    [[nodiscard]] std::string_view driver_name() const noexcept { return driver_name_; }
    [[nodiscard]] std::string_view driver_version() const noexcept { return driver_version_; }
    [[nodiscard]] std::string_view dbms_name() const noexcept { return dbms_name_; }

    // The SQLSTATE of the last failure. ODBC's own classification, kept separate from the
    // library code because "the driver said 23000" is more actionable than "constraint
    // violation" when the driver is the only source of truth.
    [[nodiscard]] std::string_view last_sqlstate() const noexcept { return last_sqlstate_; }

private:
    struct impl;
    std::unique_ptr<impl> impl_;
    rpc_error connect_error_;
    std::string driver_name_;
    std::string driver_version_;
    std::string dbms_name_;
    std::string last_sqlstate_;
};

// Opens connections with one connection string. A pool owns the result.
class CRPC_API connection_factory final : public db::connection_factory {
public:
    explicit connection_factory(connection_options options);
    ~connection_factory() override;

    [[nodiscard]] result<db::connection*> open() override;
    [[nodiscard]] std::string_view name() const noexcept override;

private:
    connection_options options_;
};

// Maps a SQLSTATE to the library code. The five-character class prefix is what carries the
// meaning: 23xxx is an integrity constraint, 42xxx a syntax or access error, 08xxx a
// connection failure, 40xxx a deadlock or serialisation failure.
[[nodiscard]] CRPC_API rpc_code map_sqlstate(std::string_view sqlstate) noexcept;

} // namespace odbc
} // namespace db
} // namespace crpc

#endif // CRPC_DB_ODBC_CONNECTION_HPP