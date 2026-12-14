// CRPC -- ODBC parameter binding and credential propagation regressions.
//
// These cases pin two defects without needing a live ODBC driver:
//   * C1: a uint64 parameter must bind the caller's number, not the untouched int_value;
//         a value above INT64_MAX must be rejected rather than silently truncated.
//   * C4: a non-empty options.user/password must reach the connection string as UID/PWD
//         keywords when those keywords are not already present.
// The decisions are expressed as pure functions in crpc::db::odbc::detail (declared in the
// public ODBC header, defined in connection.cpp) so they are testable in either build form.
#include "test_framework.hpp"

#include <cstdint>
#include <limits>
#include <string>
#include <string_view>

#include <crpc/db/odbc/connection.hpp>
#include <crpc/db/types.hpp>

namespace {

using crpc::db::parameter;
using crpc::db::db_type;

[[nodiscard]] parameter boolean_parameter(std::int64_t value) {
    parameter p;
    p.type = db_type::boolean;
    p.is_null = false;
    p.int_value = value;
    return p;
}

} // namespace

// --- C1: uint64 value selection -------------------------------------------------

CRPC_TEST(odbc_params_uint64_binds_the_supplied_number) {
    // given: a uint64 parameter produced by the public factory
    const parameter big = parameter::from_uint64(3000000000ULL);
    // and: the factory stores the number in uint_value, leaving int_value at zero
    CRPC_CHECK_EQ(std::uint64_t{3000000000ULL}, big.uint_value);
    CRPC_CHECK_EQ(std::int64_t{0}, big.int_value);
    // when: the ODBC binding value is selected
    // then: it is the caller's number, not the untouched int_value (the old defect bound 0)
    CRPC_CHECK_EQ(std::int64_t{3000000000LL},
                  crpc::db::odbc::detail::odbc_integer_value(big));

    // Boundary values must survive the signed conversion exactly.
    CRPC_CHECK_EQ(std::int64_t{0},
                  crpc::db::odbc::detail::odbc_integer_value(parameter::from_uint64(0)));
    CRPC_CHECK_EQ(std::int64_t{1},
                  crpc::db::odbc::detail::odbc_integer_value(parameter::from_uint64(1)));
    CRPC_CHECK_EQ(std::numeric_limits<std::int64_t>::max(),
                  crpc::db::odbc::detail::odbc_integer_value(
                      parameter::from_uint64(static_cast<std::uint64_t>(
                          std::numeric_limits<std::int64_t>::max()))));
}

CRPC_TEST(odbc_params_uint64_beyond_int64_is_rejected) {
    // given/when/then: anything above INT64_MAX cannot be represented by the signed 64-bit
    // C type ODBC binds, so the binding loop must reject it instead of truncating silently.
    CRPC_CHECK(crpc::db::odbc::detail::odbc_uint64_exceeds_int64(
        parameter::from_uint64(std::numeric_limits<std::uint64_t>::max())));
    CRPC_CHECK(crpc::db::odbc::detail::odbc_uint64_exceeds_int64(
        parameter::from_uint64(static_cast<std::uint64_t>(
            std::numeric_limits<std::int64_t>::max()) + 1ULL)));

    // Values at or below INT64_MAX are in range.
    CRPC_CHECK_FALSE(crpc::db::odbc::detail::odbc_uint64_exceeds_int64(
        parameter::from_uint64(static_cast<std::uint64_t>(
            std::numeric_limits<std::int64_t>::max()))));
    CRPC_CHECK_FALSE(crpc::db::odbc::detail::odbc_uint64_exceeds_int64(
        parameter::from_uint64(0)));
}

CRPC_TEST(odbc_params_signed_and_other_types_do_not_regress) {
    // Signed integers still come from int_value, including negatives.
    CRPC_CHECK_EQ(std::int64_t{-42},
                  crpc::db::odbc::detail::odbc_integer_value(parameter::from_int64(-42)));
    CRPC_CHECK_EQ(std::numeric_limits<std::int64_t>::min(),
                  crpc::db::odbc::detail::odbc_integer_value(
                      parameter::from_int64(std::numeric_limits<std::int64_t>::min())));
    // Booleans still collapse to 0/1 from int_value.
    CRPC_CHECK_EQ(std::int64_t{1},
                  crpc::db::odbc::detail::odbc_integer_value(boolean_parameter(7)));
    CRPC_CHECK_EQ(std::int64_t{0},
                  crpc::db::odbc::detail::odbc_integer_value(boolean_parameter(0)));
    // Only uint64 can be out of the signed range.
    CRPC_CHECK_FALSE(crpc::db::odbc::detail::odbc_uint64_exceeds_int64(
        parameter::from_int64(std::numeric_limits<std::int64_t>::min())));
    CRPC_CHECK_FALSE(crpc::db::odbc::detail::odbc_uint64_exceeds_int64(
        parameter::from_double(2.5)));
    CRPC_CHECK_FALSE(crpc::db::odbc::detail::odbc_uint64_exceeds_int64(
        parameter::from_text("text")));
    CRPC_CHECK_FALSE(crpc::db::odbc::detail::odbc_uint64_exceeds_int64(boolean_parameter(1)));
}

// --- C4: credential propagation -------------------------------------------------

CRPC_TEST(odbc_params_credentials_are_appended_when_fields_are_set) {
    // given: a DSN-less connection string with no credentials, and both fields set
    const std::string source = "Driver={Example};Dbq=C:\\data\\app.mdb;";
    // when: credentials are merged into the connection string
    const std::string result = crpc::db::odbc::detail::append_credentials(source, "ada", "s3cret");
    // then: standard UID/PWD keywords are present, and the original text is preserved
    CRPC_CHECK(result.find(source) != std::string::npos);
    CRPC_CHECK(result.find("UID=ada;") != std::string::npos);
    CRPC_CHECK(result.find("PWD=s3cret;") != std::string::npos);
}

CRPC_TEST(odbc_params_existing_credentials_are_not_duplicated) {
    // given: the connection string already carries UID/PWD in mixed case
    const std::string source = "DRIVER={Example};uid=existing;PWD={already};";
    // when: the fields are set to different values
    const std::string result = crpc::db::odbc::detail::append_credentials(source, "ada", "new");
    // then: the string is untouched (keyword match is case-insensitive, first value wins)
    CRPC_CHECK_EQ(source, result);

    // A connection string missing the trailing semicolon still gets a valid separator.
    const std::string no_semi = "Driver={Example}";
    const std::string added = crpc::db::odbc::detail::append_credentials(no_semi, "ada", "");
    CRPC_CHECK_EQ(std::string("Driver={Example};UID=ada;"), added);
}

CRPC_TEST(odbc_params_empty_credentials_do_not_change_the_string) {
    // given/when/then: both fields empty is a no-op, preserving pass-through behaviour
    const std::string source = "Driver={Example};";
    CRPC_CHECK_EQ(source, crpc::db::odbc::detail::append_credentials(source, "", ""));
    // Empty user with only a password appends only PWD.
    CRPC_CHECK_EQ(std::string("Driver={Example};PWD=only;"),
                  crpc::db::odbc::detail::append_credentials(source, "", "only"));
}

CRPC_TEST(odbc_params_credentials_with_special_characters_are_escaped) {
    // given: a password containing a semicolon and a closing brace
    // when: it is merged
    const std::string result = crpc::db::odbc::detail::append_credentials(
        "Driver={Example};", "user;name", "p;a}w");
    // then: values with ODBC special characters are braced and inner braces doubled
    CRPC_CHECK(result.find("UID={user;name};") != std::string::npos);
    CRPC_CHECK(result.find("PWD={p;a}}w};") != std::string::npos);
}

// --- Credential keyword detection inside braced values -------------------------

CRPC_TEST(odbc_params_keyword_inside_braced_value_is_not_a_keyword) {
    // given: UID/PWD appear as text inside a brace-enclosed value (ODBC treats a braced
    //        value as one value, so the ';' inside it is a literal part of the value)
    const std::string uid_in_value = "DRIVER={MyTDS;UID=inbrace};SERVER=host;";
    const std::string pwd_in_value = "DRIVER={MyTDS;PWD=inbrace};SERVER=host;";
    // when/then: they are NOT detected as connection keywords, so credentials are appended
    CRPC_CHECK_FALSE(crpc::db::odbc::detail::has_connection_keyword(uid_in_value, "UID"));
    CRPC_CHECK_FALSE(crpc::db::odbc::detail::has_connection_keyword(pwd_in_value, "PWD"));
    const std::string uid_out =
        crpc::db::odbc::detail::append_credentials(uid_in_value, "alice", "wonderland");
    CRPC_CHECK(uid_out.find("UID=alice;") != std::string::npos);
    CRPC_CHECK(uid_out.find("PWD=wonderland;") != std::string::npos);
    const std::string pwd_out =
        crpc::db::odbc::detail::append_credentials(pwd_in_value, "alice", "wonderland");
    CRPC_CHECK(pwd_out.find("UID=alice;") != std::string::npos);
    CRPC_CHECK(pwd_out.find("PWD=wonderland;") != std::string::npos);
}

CRPC_TEST(odbc_params_top_level_keywords_are_still_detected) {
    // given/when/then: real top-level keywords are detected and first-occurrence wins
    // (the "should not change when it should not" control case)
    const std::string source = "DRIVER={MyTDS};UID=bob;PWD=charlie;SERVER=host;";
    CRPC_CHECK(crpc::db::odbc::detail::has_connection_keyword(source, "UID"));
    CRPC_CHECK(crpc::db::odbc::detail::has_connection_keyword(source, "PWD"));
    CRPC_CHECK_EQ(source, crpc::db::odbc::detail::append_credentials(source, "alice", "wonderland"));
}

CRPC_TEST(odbc_params_doubled_closing_brace_inside_value_is_literal) {
    // given: '}}' inside a braced value is an escaped literal '}', so the value continues
    //        through it; the 'UID=' after the escape is still inside the value
    const std::string source = "DRIVER={MyTDS;A=}};UID=deep};SERVER=host;";
    // when/then: UID inside the value is not a keyword
    CRPC_CHECK_FALSE(crpc::db::odbc::detail::has_connection_keyword(source, "UID"));
    const std::string out = crpc::db::odbc::detail::append_credentials(source, "alice", "");
    CRPC_CHECK(out.find("UID=alice;") != std::string::npos);
}

CRPC_TEST(odbc_params_inner_open_brace_is_literal_not_nesting) {
    // given: a '{' inside an already-open braced value is a literal character, not a nested
    //        value. The first '}' closes the value; ';PWD=real;' after it is a real keyword.
    const std::string source = "SERVER={a{b;UID=zz};PWD=real;";
    // when/then: the real top-level PWD is detected, the UID inside the value is not
    CRPC_CHECK(crpc::db::odbc::detail::has_connection_keyword(source, "PWD"));
    CRPC_CHECK_FALSE(crpc::db::odbc::detail::has_connection_keyword(source, "UID"));
    const std::string out = crpc::db::odbc::detail::append_credentials(source, "", "wonderland");
    CRPC_CHECK_EQ(source, out);
}

CRPC_TEST_MAIN()
