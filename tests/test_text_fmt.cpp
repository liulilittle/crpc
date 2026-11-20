// CRPC -- tests for crpc/text/fmt: C#-style formatted output, checked at
// compile time for literals and at run time for external text.
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>

#include <crpc/error.hpp>
#include <crpc/text/fmt.hpp>

#include "test_framework.hpp"

CRPC_TEST(fmt_arg_factories_carry_kind_and_value) {
    const auto i = crpc::text::fmt_arg::of_i64(-7);
    CRPC_CHECK(crpc::text::fmt_kind::i64 == i.kind);
    CRPC_CHECK_EQ(std::int64_t(-7), i.i64_value);

    const auto u = crpc::text::fmt_arg::of_u64(std::numeric_limits<std::uint64_t>::max());
    CRPC_CHECK(crpc::text::fmt_kind::u64 == u.kind);
    CRPC_CHECK_EQ(static_cast<std::int64_t>(-1), u.i64_value);

    const auto f = crpc::text::fmt_arg::of_f64(1.5);
    CRPC_CHECK(crpc::text::fmt_kind::f64 == f.kind);
    CRPC_CHECK_EQ(1.5, f.f64_value);

    const auto s = crpc::text::fmt_arg::of_str("xy");
    CRPC_CHECK(crpc::text::fmt_kind::str == s.kind);
    CRPC_CHECK_EQ(std::string_view("xy"), s.str_value);

    const auto b = crpc::text::fmt_arg::of_bool(true);
    CRPC_CHECK(crpc::text::fmt_kind::boolean == b.kind);
    CRPC_CHECK(b.bool_value);

    const auto c = crpc::text::fmt_arg::of_char('z');
    CRPC_CHECK(crpc::text::fmt_kind::chr == c.kind);
    CRPC_CHECK_EQ('z', c.char_value);

    const auto m = crpc::text::fmt_arg::of_currency(crpc::text::currency_value{1.5, "$"});
    CRPC_CHECK(crpc::text::fmt_kind::currency == m.kind);
    CRPC_CHECK_EQ(1.5, m.f64_value);
    CRPC_CHECK_EQ(std::string_view("$"), m.str_value);
}

CRPC_TEST(fmt_spec_fields_are_wide_enough) {
    // A 256th argument and a 40000-wide field must not silently narrow.
    crpc::text::detail::fmt_spec spec{};
    spec.arg_index = 256;
    CRPC_CHECK_EQ(std::uint16_t(256), spec.arg_index);
    spec.width = 40000;
    CRPC_CHECK_EQ(std::int32_t(40000), spec.width);
    spec.precision = 17;
    CRPC_CHECK_EQ(std::int32_t(17), spec.precision);
}

CRPC_TEST(runtime_format_wrapper_is_explicit) {
    const crpc::text::runtime_format f{"x"};
    CRPC_CHECK_EQ(std::string_view("x"), f.text);
}

namespace {

crpc::text::detail::fmt_spec make_spec(char letter, std::int32_t precision,
                                       std::int32_t width = 0,
                                       bool left_align = false) {
    crpc::text::detail::fmt_spec spec;
    spec.kind = crpc::text::detail::spec_kind::placeholder;
    spec.arg_index = 0;
    spec.letter = letter;
    spec.precision = precision;
    spec.width = width;
    spec.left_align = left_align;
    return spec;
}

} // namespace

CRPC_TEST(render_integer_defaults_and_letters) {
    std::string out;
    CRPC_CHECK(crpc::text::detail::render_spec(out, make_spec('\0', 0),
                                               crpc::text::fmt_arg::of_i64(-42)).ok());
    CRPC_CHECK_EQ(std::string("-42"), out);

    out.clear();
    CRPC_CHECK(crpc::text::detail::render_spec(out, make_spec('D', 0),
                                               crpc::text::fmt_arg::of_i64(-42)).ok());
    CRPC_CHECK_EQ(std::string("-42"), out);

    out.clear();
    CRPC_CHECK(crpc::text::detail::render_spec(
                   out, make_spec('\0', 0),
                   crpc::text::fmt_arg::of_u64(std::numeric_limits<std::uint64_t>::max())).ok());
    CRPC_CHECK_EQ(std::string("18446744073709551615"), out);

    out.clear();
    CRPC_CHECK(crpc::text::detail::render_spec(
                   out, make_spec('D', 0),
                   crpc::text::fmt_arg::of_u64(std::numeric_limits<std::uint64_t>::max())).ok());
    CRPC_CHECK_EQ(std::string("18446744073709551615"), out);

    out.clear();
    CRPC_CHECK(crpc::text::detail::render_spec(
                   out, make_spec('\0', 0),
                   crpc::text::fmt_arg::of_i64(std::numeric_limits<std::int64_t>::min())).ok());
    CRPC_CHECK_EQ(std::string("-9223372036854775808"), out);
}

CRPC_TEST(render_hex_letter) {
    std::string out;
    CRPC_CHECK(crpc::text::detail::render_spec(out, make_spec('X', 0),
                                               crpc::text::fmt_arg::of_u64(48879)).ok());
    CRPC_CHECK_EQ(std::string("BEEF"), out);

    out.clear();
    CRPC_CHECK(crpc::text::detail::render_spec(out, make_spec('X', 0),
                                               crpc::text::fmt_arg::of_i64(-1)).ok());
    CRPC_CHECK_EQ(std::string("FFFFFFFFFFFFFFFF"), out);

    out.clear();
    CRPC_CHECK(crpc::text::detail::render_spec(
                   out, make_spec('X', 0),
                   crpc::text::fmt_arg::of_u64(std::numeric_limits<std::uint64_t>::max())).ok());
    CRPC_CHECK_EQ(std::string("FFFFFFFFFFFFFFFF"), out);
}

CRPC_TEST(render_float_defaults_and_fixed) {
    std::string out;
    CRPC_CHECK(crpc::text::detail::render_spec(out, make_spec('\0', 0),
                                               crpc::text::fmt_arg::of_f64(2.5)).ok());
    CRPC_CHECK_EQ(std::string("2.5"), out);

    out.clear();
    CRPC_CHECK(crpc::text::detail::render_spec(out, make_spec('F', 0),
                                               crpc::text::fmt_arg::of_f64(2.5)).ok());
    CRPC_CHECK_EQ(std::string("2"), out);

    out.clear();
    CRPC_CHECK(crpc::text::detail::render_spec(out, make_spec('F', 0),
                                               crpc::text::fmt_arg::of_f64(3.5)).ok());
    CRPC_CHECK_EQ(std::string("4"), out);

    out.clear();
    CRPC_CHECK(crpc::text::detail::render_spec(out, make_spec('F', 2),
                                               crpc::text::fmt_arg::of_f64(2.5)).ok());
    CRPC_CHECK_EQ(std::string("2.50"), out);

    out.clear();
    CRPC_CHECK(crpc::text::detail::render_spec(out, make_spec('F', 2),
                                               crpc::text::fmt_arg::of_f64(-0.0)).ok());
    CRPC_CHECK_EQ(std::string("-0.00"), out);
}

CRPC_TEST(render_scientific_letter) {
    std::string out;
    CRPC_CHECK(crpc::text::detail::render_spec(out, make_spec('E', 0),
                                               crpc::text::fmt_arg::of_f64(1.5)).ok());
    CRPC_CHECK_EQ(std::string("2e+00"), out);

    out.clear();
    CRPC_CHECK(crpc::text::detail::render_spec(out, make_spec('E', 4),
                                               crpc::text::fmt_arg::of_f64(1.5)).ok());
    CRPC_CHECK_EQ(std::string("1.5000e+00"), out);
}

CRPC_TEST(render_thousands_letter) {
    std::string out;
    CRPC_CHECK(crpc::text::detail::render_spec(out, make_spec('N', 2),
                                               crpc::text::fmt_arg::of_f64(1234567.891)).ok());
    CRPC_CHECK_EQ(std::string("1,234,567.89"), out);

    out.clear();
    CRPC_CHECK(crpc::text::detail::render_spec(out, make_spec('N', 2),
                                               crpc::text::fmt_arg::of_f64(-123456.5)).ok());
    CRPC_CHECK_EQ(std::string("-123,456.50"), out);

    out.clear();
    CRPC_CHECK(crpc::text::detail::render_spec(out, make_spec('N', 0),
                                               crpc::text::fmt_arg::of_f64(1234.5)).ok());
    CRPC_CHECK_EQ(std::string("1,234"), out);

    out.clear();
    CRPC_CHECK(crpc::text::detail::render_spec(out, make_spec('N', 2),
                                               crpc::text::fmt_arg::of_f64(0.0)).ok());
    CRPC_CHECK_EQ(std::string("0.00"), out);

    out.clear();
    const double inf = std::numeric_limits<double>::infinity();
    CRPC_CHECK(crpc::text::detail::render_spec(out, make_spec('N', 2),
                                               crpc::text::fmt_arg::of_f64(inf)).ok());
    CRPC_CHECK_EQ(std::string("inf"), out);
}

CRPC_TEST(render_percent_letter) {
    std::string out;
    CRPC_CHECK(crpc::text::detail::render_spec(out, make_spec('P', 1),
                                               crpc::text::fmt_arg::of_f64(0.1234)).ok());
    CRPC_CHECK_EQ(std::string("12.3%"), out);

    out.clear();
    CRPC_CHECK(crpc::text::detail::render_spec(out, make_spec('P', 0),
                                               crpc::text::fmt_arg::of_f64(0.1234)).ok());
    CRPC_CHECK_EQ(std::string("12%"), out);

    out.clear();
    CRPC_CHECK(crpc::text::detail::render_spec(out, make_spec('P', 0),
                                               crpc::text::fmt_arg::of_f64(0.5)).ok());
    CRPC_CHECK_EQ(std::string("50%"), out);

    out.clear();
    const double inf = std::numeric_limits<double>::infinity();
    CRPC_CHECK(crpc::text::detail::render_spec(out, make_spec('P', 1),
                                               crpc::text::fmt_arg::of_f64(inf)).ok());
    CRPC_CHECK_EQ(std::string("inf%"), out);
}

CRPC_TEST(render_currency_letter) {
    const auto money = crpc::text::fmt_arg::of_currency(crpc::text::currency_value{1234.5, "$"});

    std::string out;
    CRPC_CHECK(crpc::text::detail::render_spec(out, make_spec('C', 2), money).ok());
    CRPC_CHECK_EQ(std::string("$1,234.50"), out);

    out.clear();
    CRPC_CHECK(crpc::text::detail::render_spec(out, make_spec('C', 0), money).ok());
    CRPC_CHECK_EQ(std::string("$1,234"), out);

    out.clear();
    CRPC_CHECK(crpc::text::detail::render_spec(out, make_spec('\0', 0), money).ok());
    CRPC_CHECK_EQ(std::string("$1,234"), out);
}

CRPC_TEST(render_string_bool_char) {
    std::string out;
    CRPC_CHECK(crpc::text::detail::render_spec(out, make_spec('\0', 0),
                                               crpc::text::fmt_arg::of_str("ab")).ok());
    CRPC_CHECK_EQ(std::string("ab"), out);

    out.clear();
    CRPC_CHECK(crpc::text::detail::render_spec(out, make_spec('\0', 0),
                                               crpc::text::fmt_arg::of_bool(true)).ok());
    CRPC_CHECK_EQ(std::string("true"), out);

    out.clear();
    CRPC_CHECK(crpc::text::detail::render_spec(out, make_spec('\0', 0),
                                               crpc::text::fmt_arg::of_bool(false)).ok());
    CRPC_CHECK_EQ(std::string("false"), out);

    out.clear();
    CRPC_CHECK(crpc::text::detail::render_spec(out, make_spec('\0', 0),
                                               crpc::text::fmt_arg::of_char('z')).ok());
    CRPC_CHECK_EQ(std::string("z"), out);
}

CRPC_TEST(render_width_and_alignment) {
    std::string out;
    CRPC_CHECK(crpc::text::detail::render_spec(out, make_spec('\0', 0, 6),
                                               crpc::text::fmt_arg::of_str("ab")).ok());
    CRPC_CHECK_EQ(std::string("    ab"), out);

    out.clear();
    CRPC_CHECK(crpc::text::detail::render_spec(out, make_spec('\0', 0, 6, true),
                                               crpc::text::fmt_arg::of_str("ab")).ok());
    CRPC_CHECK_EQ(std::string("ab    "), out);

    out.clear();
    CRPC_CHECK(crpc::text::detail::render_spec(out, make_spec('\0', 0, 2),
                                               crpc::text::fmt_arg::of_str("abcdef")).ok());
    CRPC_CHECK_EQ(std::string("abcdef"), out);

    out.clear();
    CRPC_CHECK(crpc::text::detail::render_spec(out, make_spec('\0', 0, 0),
                                               crpc::text::fmt_arg::of_str("ab")).ok());
    CRPC_CHECK_EQ(std::string("ab"), out);

    out.clear();
    CRPC_CHECK(crpc::text::detail::render_spec(out, make_spec('F', 2, 8),
                                               crpc::text::fmt_arg::of_f64(1.5)).ok());
    CRPC_CHECK_EQ(std::string("    1.50"), out);
}

CRPC_TEST(render_rejects_mismatch_and_leaves_out_untouched) {
    std::string out = "sentinel";
    CRPC_CHECK_FALSE(crpc::text::detail::render_spec(out, make_spec('D', 0),
                                                     crpc::text::fmt_arg::of_f64(1.5)).ok());
    CRPC_CHECK_EQ(std::string("sentinel"), out);

    CRPC_CHECK_FALSE(crpc::text::detail::render_spec(out, make_spec('C', 2),
                                                     crpc::text::fmt_arg::of_f64(1.5)).ok());
    CRPC_CHECK_EQ(std::string("sentinel"), out);

    CRPC_CHECK_FALSE(crpc::text::detail::render_spec(out, make_spec('Q', 0),
                                                     crpc::text::fmt_arg::of_i64(1)).ok());
    CRPC_CHECK_EQ(std::string("sentinel"), out);

    CRPC_CHECK_FALSE(crpc::text::detail::render_spec(out, make_spec('F', 2),
                                                     crpc::text::fmt_arg::of_i64(1)).ok());
    CRPC_CHECK_EQ(std::string("sentinel"), out);

    CRPC_CHECK_FALSE(crpc::text::detail::render_spec(out, make_spec('X', 0),
                                                     crpc::text::fmt_arg::of_str("ab")).ok());
    CRPC_CHECK_EQ(std::string("sentinel"), out);

    CRPC_CHECK_FALSE(crpc::text::detail::render_spec(
                         out, make_spec('F', crpc::text::detail::k_max_precision + 1),
                         crpc::text::fmt_arg::of_f64(1.5)).ok());
    CRPC_CHECK_EQ(std::string("sentinel"), out);

    CRPC_CHECK_FALSE(crpc::text::detail::render_spec(
                         out, make_spec('\0', 0, crpc::text::detail::k_max_width + 1),
                         crpc::text::fmt_arg::of_str("ab")).ok());
    CRPC_CHECK_EQ(std::string("sentinel"), out);

    CRPC_CHECK_FALSE(crpc::text::detail::render_spec(
                         out, make_spec('\0', 0, -1),
                         crpc::text::fmt_arg::of_str("ab")).ok());
    CRPC_CHECK_EQ(std::string("sentinel"), out);
}

CRPC_TEST_MAIN()
