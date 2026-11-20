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
    CRPC_CHECK_EQ(std::numeric_limits<std::uint64_t>::max(), u.u64_value);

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

CRPC_TEST(runtime_renders_positional) {
    const crpc::text::fmt_arg args[] = {crpc::text::fmt_arg::of_str("world"),
                                        crpc::text::fmt_arg::of_f64(1.239)};
    const auto out = crpc::text::format_runtime(
        crpc::text::runtime_format{"hi {0}, v={1:F2}"},
        crpc::span<const crpc::text::fmt_arg>(args, 2));
    CRPC_CHECK(out.ok());
    CRPC_CHECK_EQ(std::string("hi world, v=1.24"), out.value());
}

CRPC_TEST(runtime_empty_and_plain_text) {
    const auto empty = crpc::text::format_runtime(
        crpc::text::runtime_format{""}, crpc::span<const crpc::text::fmt_arg>());
    CRPC_CHECK(empty.ok());
    CRPC_CHECK_EQ(std::string(""), empty.value());

    const auto plain = crpc::text::format_runtime(
        crpc::text::runtime_format{"plain text"}, crpc::span<const crpc::text::fmt_arg>());
    CRPC_CHECK(plain.ok());
    CRPC_CHECK_EQ(std::string("plain text"), plain.value());
}

CRPC_TEST(runtime_braces_escapes) {
    auto out = crpc::text::format_runtime(crpc::text::runtime_format{"{{}}"},
                                          crpc::span<const crpc::text::fmt_arg>());
    CRPC_CHECK(out.ok());
    CRPC_CHECK_EQ(std::string("{}"), out.value());

    const crpc::text::fmt_arg args[] = {crpc::text::fmt_arg::of_i64(7)};
    out = crpc::text::format_runtime(
        crpc::text::runtime_format{"{{{0}}}"},
        crpc::span<const crpc::text::fmt_arg>(args, 1));
    CRPC_CHECK(out.ok());
    CRPC_CHECK_EQ(std::string("{7}"), out.value());

    out = crpc::text::format_runtime(crpc::text::runtime_format{"{{0}}"},
                                     crpc::span<const crpc::text::fmt_arg>(args, 1));
    CRPC_CHECK(out.ok());
    CRPC_CHECK_EQ(std::string("{0}"), out.value());
}

CRPC_TEST(runtime_width_forms) {
    const crpc::text::fmt_arg args[] = {crpc::text::fmt_arg::of_str("ab")};

    auto out = crpc::text::format_runtime(
        crpc::text::runtime_format{"[{0,6}]"},
        crpc::span<const crpc::text::fmt_arg>(args, 1));
    CRPC_CHECK(out.ok());
    CRPC_CHECK_EQ(std::string("[    ab]"), out.value());

    out = crpc::text::format_runtime(
        crpc::text::runtime_format{"[{0,-6}]"},
        crpc::span<const crpc::text::fmt_arg>(args, 1));
    CRPC_CHECK(out.ok());
    CRPC_CHECK_EQ(std::string("[ab    ]"), out.value());

    out = crpc::text::format_runtime(
        crpc::text::runtime_format{"[{0,0}]"},
        crpc::span<const crpc::text::fmt_arg>(args, 1));
    CRPC_CHECK(out.ok());
    CRPC_CHECK_EQ(std::string("[ab]"), out.value());

    out = crpc::text::format_runtime(
        crpc::text::runtime_format{"[{0,-0}]"},
        crpc::span<const crpc::text::fmt_arg>(args, 1));
    CRPC_CHECK(out.ok());
    CRPC_CHECK_EQ(std::string("[ab]"), out.value());
}

CRPC_TEST(runtime_rejects_malformed_without_output) {
    const crpc::text::fmt_arg args[] = {crpc::text::fmt_arg::of_i64(1),
                                        crpc::text::fmt_arg::of_i64(2)};
    const char* const bad[] = {
        "ok {0} {1",        "ok {0} }",         "ok {0} {5}",
        "ok {0} {1:Q}",     "ok {0} {1:C}",     "ok {0} {1:D2}",
        "ok {0} {1:X2}",   "ok {0} {}",
        "ok {0} {1:}",      "ok {0} {1:,-6}",   "ok {0} {1,-6:F2}",
        "ok {0} {1:F2,6}",  "ok {0} {1:F400}",  "ok {0} {1,40000}",
    };

    {
        std::string out = "sentinel";
        const auto result = crpc::text::append_to_runtime(
            out, crpc::text::runtime_format{"ok {0} {5}"},
            crpc::span<const crpc::text::fmt_arg>(args, 2));
        CRPC_CHECK_FALSE(result.ok());
        CRPC_CHECK_EQ(std::string("sentinel"), out);
    }

    for (const char* text : bad) {
        std::string out = "sentinel";
        const auto result = crpc::text::append_to_runtime(
            out, crpc::text::runtime_format{text},
            crpc::span<const crpc::text::fmt_arg>(args, 2));
        CRPC_CHECK_FALSE(result.ok());
        CRPC_CHECK_EQ(crpc::rpc_code::invalid_argument, result.code());
        CRPC_CHECK_EQ(std::string("sentinel"), out);
    }
}

CRPC_TEST(runtime_with_args_but_no_placeholder_is_ok) {
    const crpc::text::fmt_arg args[] = {crpc::text::fmt_arg::of_i64(1)};
    const auto out = crpc::text::format_runtime(
        crpc::text::runtime_format{"nothing"},
        crpc::span<const crpc::text::fmt_arg>(args, 1));
    CRPC_CHECK(out.ok());
    CRPC_CHECK_EQ(std::string("nothing"), out.value());
}

CRPC_TEST(runtime_append_extends_existing_text) {
    std::string out = "pre:";
    const crpc::text::fmt_arg args[] = {crpc::text::fmt_arg::of_i64(7)};
    CRPC_CHECK(crpc::text::append_to_runtime(
                   out, crpc::text::runtime_format{"v={0}"},
                   crpc::span<const crpc::text::fmt_arg>(args, 1)).ok());
    CRPC_CHECK_EQ(std::string("pre:v=7"), out);
}

CRPC_TEST(static_format_all_specifiers) {
    namespace fmt = crpc::text;
    CRPC_CHECK_EQ(std::string("n=42"), fmt::format(CRPC_FMT("n={0}"), 42));
    CRPC_CHECK_EQ(std::string("h=BEEF"), fmt::format(CRPC_FMT("h={0:X}"), std::uint64_t(48879)));
    CRPC_CHECK_EQ(std::string("f=2.50"), fmt::format(CRPC_FMT("f={0:F2}"), 2.5));
    CRPC_CHECK_EQ(std::string("e=1.5000e+00"), fmt::format(CRPC_FMT("e={0:E4}"), 1.5));
    CRPC_CHECK_EQ(std::string("t=1,234,567.89"), fmt::format(CRPC_FMT("t={0:N2}"), 1234567.891));
    CRPC_CHECK_EQ(std::string("p=12.3%"), fmt::format(CRPC_FMT("p={0:P1}"), 0.1234));
    CRPC_CHECK_EQ(std::string("s=ab"), fmt::format(CRPC_FMT("s={0}"), std::string_view("ab")));
    CRPC_CHECK_EQ(std::string("b=true"), fmt::format(CRPC_FMT("b={0}"), true));
    CRPC_CHECK_EQ(std::string("c=z"), fmt::format(CRPC_FMT("c={0}"), 'z'));
    CRPC_CHECK_EQ(std::string("u=18446744073709551615"),
                  fmt::format(CRPC_FMT("u={0}"), std::numeric_limits<std::uint64_t>::max()));
}

CRPC_TEST(static_format_default_precision_is_zero) {
    namespace fmt = crpc::text;
    CRPC_CHECK_EQ(std::string("2"), fmt::format(CRPC_FMT("{0:F}"), 2.5));
    CRPC_CHECK_EQ(std::string("10"), fmt::format(CRPC_FMT("{0:N}"), 10.5));
    CRPC_CHECK_EQ(std::string("12%"), fmt::format(CRPC_FMT("{0:P}"), 0.1234));
    CRPC_CHECK_EQ(std::string("2e+00"), fmt::format(CRPC_FMT("{0:E}"), 1.5));
    CRPC_CHECK_EQ(std::string("$1,234"),
                  fmt::format(CRPC_FMT("{0:C}"), crpc::text::currency_value{1234.5, "$"}));
    CRPC_CHECK_EQ(std::string("$1,234"),
                  fmt::format(CRPC_FMT("{0}"), crpc::text::currency_value{1234.5, "$"}));
}

CRPC_TEST(static_format_currency) {
    CRPC_CHECK_EQ(std::string("m=$1,234.50"),
                  crpc::text::format(CRPC_FMT("m={0:C2}"),
                                     crpc::text::currency_value{1234.5, "$"}));
}

CRPC_TEST(static_format_width_and_escapes) {
    namespace fmt = crpc::text;
    CRPC_CHECK_EQ(std::string("[[ab    ]]") , fmt::format(CRPC_FMT("[[{0,-6}]]"), std::string_view("ab")));
    CRPC_CHECK_EQ(std::string("[[    ab]]"), fmt::format(CRPC_FMT("[[{0,6}]]"), std::string_view("ab")));
    CRPC_CHECK_EQ(std::string("{x}"), fmt::format(CRPC_FMT("{{x}}")));
    CRPC_CHECK_EQ(std::string("{}"), fmt::format(CRPC_FMT("{{}}")));
    CRPC_CHECK_EQ(std::string("{7}"), fmt::format(CRPC_FMT("{{{0}}}"), 7));
    CRPC_CHECK_EQ(std::string("{0}"), fmt::format(CRPC_FMT("{{0}}")));
    CRPC_CHECK_EQ(std::string(""), fmt::format(CRPC_FMT("")));
}

CRPC_TEST(static_format_multi_arg) {
    CRPC_CHECK_EQ(std::string("1 2.50 255"),
                  crpc::text::format(CRPC_FMT("{0} {1:F2} {2:D}"), 1, 2.5, 255));
    CRPC_CHECK_EQ(std::string("255 2.5 1"),
                  crpc::text::format(CRPC_FMT("{2:D} {1} {0}"), 1, 2.5, 255));
}

CRPC_TEST(static_append_to_matches_format) {
    std::string out = "pre:";
    CRPC_CHECK(crpc::text::append_to(out, CRPC_FMT("{0}-{1:F1}"), 7, 1.25).ok());
    CRPC_CHECK_EQ(std::string("pre:7-1.2"), out);
}

CRPC_TEST(static_format_comma_inside_text) {
    CRPC_CHECK_EQ(std::string("a,b=1"), crpc::text::format(CRPC_FMT("a,b={0}"), 1));
    CRPC_CHECK_EQ(std::string("f(x)=x"), crpc::text::format(CRPC_FMT("f(x)={0}"), std::string_view("x")));
}

CRPC_TEST_MAIN()
