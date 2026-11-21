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

CRPC_TEST(runtime_integer_defaults_and_letters) {
    std::string out;
    const crpc::text::fmt_arg iargs[] = {crpc::text::fmt_arg::of_i64(-42)};
    CRPC_CHECK(crpc::text::append_to_runtime(out, {"{0}"}, {iargs, 1}).ok());
    CRPC_CHECK_EQ(std::string("-42"), out);

    out.clear();
    CRPC_CHECK(crpc::text::append_to_runtime(out, {"{0:D}"}, {iargs, 1}).ok());
    CRPC_CHECK_EQ(std::string("-42"), out);

    out.clear();
    const crpc::text::fmt_arg umax[] = {crpc::text::fmt_arg::of_u64(std::numeric_limits<std::uint64_t>::max())};
    CRPC_CHECK(crpc::text::append_to_runtime(out, {"{0}"}, {umax, 1}).ok());
    CRPC_CHECK_EQ(std::string("18446744073709551615"), out);

    out.clear();
    CRPC_CHECK(crpc::text::append_to_runtime(out, {"{0:D}"}, {umax, 1}).ok());
    CRPC_CHECK_EQ(std::string("18446744073709551615"), out);

    out.clear();
    const crpc::text::fmt_arg imin[] = {crpc::text::fmt_arg::of_i64(std::numeric_limits<std::int64_t>::min())};
    CRPC_CHECK(crpc::text::append_to_runtime(out, {"{0}"}, {imin, 1}).ok());
    CRPC_CHECK_EQ(std::string("-9223372036854775808"), out);
}

CRPC_TEST(runtime_hex_letter) {
    std::string out;
    const crpc::text::fmt_arg beef[] = {crpc::text::fmt_arg::of_u64(48879)};
    CRPC_CHECK(crpc::text::append_to_runtime(out, {"{0:X}"}, {beef, 1}).ok());
    CRPC_CHECK_EQ(std::string("BEEF"), out);

    out.clear();
    const crpc::text::fmt_arg minusone[] = {crpc::text::fmt_arg::of_i64(-1)};
    CRPC_CHECK(crpc::text::append_to_runtime(out, {"{0:X}"}, {minusone, 1}).ok());
    CRPC_CHECK_EQ(std::string("FFFFFFFFFFFFFFFF"), out);

    out.clear();
    const crpc::text::fmt_arg umax[] = {crpc::text::fmt_arg::of_u64(std::numeric_limits<std::uint64_t>::max())};
    CRPC_CHECK(crpc::text::append_to_runtime(out, {"{0:X}"}, {umax, 1}).ok());
    CRPC_CHECK_EQ(std::string("FFFFFFFFFFFFFFFF"), out);
}

CRPC_TEST(runtime_float_defaults_and_fixed) {
    std::string out;
    const crpc::text::fmt_arg twofive[] = {crpc::text::fmt_arg::of_f64(2.5)};
    CRPC_CHECK(crpc::text::append_to_runtime(out, {"{0}"}, {twofive, 1}).ok());
    CRPC_CHECK_EQ(std::string("2.5"), out);

    out.clear();
    CRPC_CHECK(crpc::text::append_to_runtime(out, {"{0:F}"}, {twofive, 1}).ok());
    CRPC_CHECK_EQ(std::string("2"), out);

    out.clear();
    const crpc::text::fmt_arg threefive[] = {crpc::text::fmt_arg::of_f64(3.5)};
    CRPC_CHECK(crpc::text::append_to_runtime(out, {"{0:F}"}, {threefive, 1}).ok());
    CRPC_CHECK_EQ(std::string("4"), out);

    out.clear();
    CRPC_CHECK(crpc::text::append_to_runtime(out, {"{0:F2}"}, {twofive, 1}).ok());
    CRPC_CHECK_EQ(std::string("2.50"), out);

    out.clear();
    const crpc::text::fmt_arg negzero[] = {crpc::text::fmt_arg::of_f64(-0.0)};
    CRPC_CHECK(crpc::text::append_to_runtime(out, {"{0:F2}"}, {negzero, 1}).ok());
    CRPC_CHECK_EQ(std::string("-0.00"), out);
}

CRPC_TEST(runtime_scientific_letter) {
    std::string out;
    const crpc::text::fmt_arg onefive[] = {crpc::text::fmt_arg::of_f64(1.5)};
    CRPC_CHECK(crpc::text::append_to_runtime(out, {"{0:E}"}, {onefive, 1}).ok());
    CRPC_CHECK_EQ(std::string("2e+00"), out);

    out.clear();
    CRPC_CHECK(crpc::text::append_to_runtime(out, {"{0:E4}"}, {onefive, 1}).ok());
    CRPC_CHECK_EQ(std::string("1.5000e+00"), out);
}

CRPC_TEST(runtime_thousands_letter) {
    std::string out;
    const crpc::text::fmt_arg big[] = {crpc::text::fmt_arg::of_f64(1234567.891)};
    CRPC_CHECK(crpc::text::append_to_runtime(out, {"{0:N2}"}, {big, 1}).ok());
    CRPC_CHECK_EQ(std::string("1,234,567.89"), out);

    out.clear();
    const crpc::text::fmt_arg negative[] = {crpc::text::fmt_arg::of_f64(-123456.5)};
    CRPC_CHECK(crpc::text::append_to_runtime(out, {"{0:N2}"}, {negative, 1}).ok());
    CRPC_CHECK_EQ(std::string("-123,456.50"), out);

    out.clear();
    const crpc::text::fmt_arg number[] = {crpc::text::fmt_arg::of_f64(1234.5)};
    CRPC_CHECK(crpc::text::append_to_runtime(out, {"{0:N}"}, {number, 1}).ok());
    CRPC_CHECK_EQ(std::string("1,234"), out);

    out.clear();
    const crpc::text::fmt_arg zero[] = {crpc::text::fmt_arg::of_f64(0.0)};
    CRPC_CHECK(crpc::text::append_to_runtime(out, {"{0:N2}"}, {zero, 1}).ok());
    CRPC_CHECK_EQ(std::string("0.00"), out);

    out.clear();
    const double inf = std::numeric_limits<double>::infinity();
    const crpc::text::fmt_arg infinity[] = {crpc::text::fmt_arg::of_f64(inf)};
    CRPC_CHECK(crpc::text::append_to_runtime(out, {"{0:N2}"}, {infinity, 1}).ok());
    CRPC_CHECK_EQ(std::string("inf"), out);
}

CRPC_TEST(runtime_percent_letter) {
    std::string out;
    const crpc::text::fmt_arg value[] = {crpc::text::fmt_arg::of_f64(0.1234)};
    CRPC_CHECK(crpc::text::append_to_runtime(out, {"{0:P1}"}, {value, 1}).ok());
    CRPC_CHECK_EQ(std::string("12.3%"), out);

    out.clear();
    CRPC_CHECK(crpc::text::append_to_runtime(out, {"{0:P}"}, {value, 1}).ok());
    CRPC_CHECK_EQ(std::string("12%"), out);

    out.clear();
    const crpc::text::fmt_arg half[] = {crpc::text::fmt_arg::of_f64(0.5)};
    CRPC_CHECK(crpc::text::append_to_runtime(out, {"{0:P}"}, {half, 1}).ok());
    CRPC_CHECK_EQ(std::string("50%"), out);

    out.clear();
    const double inf = std::numeric_limits<double>::infinity();
    const crpc::text::fmt_arg infinity[] = {crpc::text::fmt_arg::of_f64(inf)};
    CRPC_CHECK(crpc::text::append_to_runtime(out, {"{0:P1}"}, {infinity, 1}).ok());
    CRPC_CHECK_EQ(std::string("inf%"), out);
}

CRPC_TEST(runtime_currency_letter) {
    const crpc::text::fmt_arg money[] = {crpc::text::fmt_arg::of_currency(crpc::text::currency_value{1234.5, "$"})};

    std::string out;
    CRPC_CHECK(crpc::text::append_to_runtime(out, {"{0:C2}"}, {money, 1}).ok());
    CRPC_CHECK_EQ(std::string("$1,234.50"), out);

    out.clear();
    CRPC_CHECK(crpc::text::append_to_runtime(out, {"{0:C}"}, {money, 1}).ok());
    CRPC_CHECK_EQ(std::string("$1,234"), out);

    out.clear();
    CRPC_CHECK(crpc::text::append_to_runtime(out, {"{0}"}, {money, 1}).ok());
    CRPC_CHECK_EQ(std::string("$1,234"), out);
}

CRPC_TEST(runtime_string_bool_char) {
    std::string out;
    const crpc::text::fmt_arg string[] = {crpc::text::fmt_arg::of_str("ab")};
    CRPC_CHECK(crpc::text::append_to_runtime(out, {"{0}"}, {string, 1}).ok());
    CRPC_CHECK_EQ(std::string("ab"), out);

    out.clear();
    const crpc::text::fmt_arg yes[] = {crpc::text::fmt_arg::of_bool(true)};
    CRPC_CHECK(crpc::text::append_to_runtime(out, {"{0}"}, {yes, 1}).ok());
    CRPC_CHECK_EQ(std::string("true"), out);

    out.clear();
    const crpc::text::fmt_arg no[] = {crpc::text::fmt_arg::of_bool(false)};
    CRPC_CHECK(crpc::text::append_to_runtime(out, {"{0}"}, {no, 1}).ok());
    CRPC_CHECK_EQ(std::string("false"), out);

    out.clear();
    const crpc::text::fmt_arg character[] = {crpc::text::fmt_arg::of_char('z')};
    CRPC_CHECK(crpc::text::append_to_runtime(out, {"{0}"}, {character, 1}).ok());
    CRPC_CHECK_EQ(std::string("z"), out);
}

CRPC_TEST(runtime_width_and_alignment_renderer) {
    std::string out;
    const crpc::text::fmt_arg string[] = {crpc::text::fmt_arg::of_str("ab")};
    CRPC_CHECK(crpc::text::append_to_runtime(out, {"{0,6}"}, {string, 1}).ok());
    CRPC_CHECK_EQ(std::string("    ab"), out);

    out.clear();
    CRPC_CHECK(crpc::text::append_to_runtime(out, {"{0,-6}"}, {string, 1}).ok());
    CRPC_CHECK_EQ(std::string("ab    "), out);

    out.clear();
    const crpc::text::fmt_arg long_string[] = {crpc::text::fmt_arg::of_str("abcdef")};
    CRPC_CHECK(crpc::text::append_to_runtime(out, {"{0,2}"}, {long_string, 1}).ok());
    CRPC_CHECK_EQ(std::string("abcdef"), out);

    out.clear();
    CRPC_CHECK(crpc::text::append_to_runtime(out, {"{0,0}"}, {string, 1}).ok());
    CRPC_CHECK_EQ(std::string("ab"), out);

    out.clear();
    const crpc::text::fmt_arg f[] = {crpc::text::fmt_arg::of_f64(1.5)};
    CRPC_CHECK(crpc::text::append_to_runtime(out, {"{0,8}"}, {f, 1}).ok());
    CRPC_CHECK_EQ(std::string("     1.5"), out);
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

CRPC_TEST(runtime_index_boundary_is_rejected_with_message) {
    // `{65536}` is the first index that no uint16 arg_index can hold: without
    // the parser's range check it would narrow to 0 and render args[0] as if it
    // were a legal index. `{6553}`/`{65535}` are legal indices that are still
    // out of range for a one-argument call, so the check must also fire there.
    const crpc::text::fmt_arg args[] = {crpc::text::fmt_arg::of_i64(11)};
    const char* const specs[] = {"{65536}", "{65535}", "{6553}"};
    for (const char* spec : specs) {
        std::string out = "sentinel";
        const auto result = crpc::text::append_to_runtime(
            out, crpc::text::runtime_format{spec},
            crpc::span<const crpc::text::fmt_arg>(args, 1));
        CRPC_CHECK_FALSE(result.ok());
        CRPC_CHECK_EQ(crpc::rpc_code::invalid_argument, result.code());
        CRPC_CHECK_FALSE(result.message().empty());
        CRPC_CHECK_EQ(std::string("sentinel"), out);
    }

    // `format_runtime` reports the same failure on the error object, not just
    // as a bare code.
    const auto rendered = crpc::text::format_runtime(
        crpc::text::runtime_format{"{65536}"},
        crpc::span<const crpc::text::fmt_arg>(args, 1));
    CRPC_CHECK_FALSE(rendered.ok());
    CRPC_CHECK_EQ(crpc::rpc_code::invalid_argument, rendered.code());
    CRPC_CHECK_FALSE(rendered.error().message.empty());
}

CRPC_TEST(runtime_currency_accepts_numeric_letters) {
    // `letter_accepts` deliberately lets a currency value through F/E/N/P, so
    // the rendered text must match the same specifier applied to a bare double.
    const crpc::text::fmt_arg money[] = {
        crpc::text::fmt_arg::of_currency(crpc::text::currency_value{1234.5, "$"})};
    const crpc::text::fmt_arg plain[] = {crpc::text::fmt_arg::of_f64(1234.5)};
    const char* const specs[] = {"{0:F2}", "{0:E2}", "{0:N1}", "{0:P}"};
    for (const char* spec : specs) {
        std::string from_currency;
        CRPC_CHECK(crpc::text::append_to_runtime(
                       from_currency, crpc::text::runtime_format{spec},
                       crpc::span<const crpc::text::fmt_arg>(money, 1)).ok());
        std::string from_double;
        CRPC_CHECK(crpc::text::append_to_runtime(
                       from_double, crpc::text::runtime_format{spec},
                       crpc::span<const crpc::text::fmt_arg>(plain, 1)).ok());
        CRPC_CHECK_EQ(from_double, from_currency);
    }

    std::string out;
    CRPC_CHECK(crpc::text::append_to_runtime(
                   out, crpc::text::runtime_format{"{0:F2}"},
                   crpc::span<const crpc::text::fmt_arg>(money, 1)).ok());
    CRPC_CHECK_EQ(std::string("1234.50"), out);

    out.clear();
    CRPC_CHECK(crpc::text::append_to_runtime(
                   out, crpc::text::runtime_format{"{0:E2}"},
                   crpc::span<const crpc::text::fmt_arg>(money, 1)).ok());
    CRPC_CHECK_EQ(std::string("1.23e+03"), out);

    out.clear();
    CRPC_CHECK(crpc::text::append_to_runtime(
                   out, crpc::text::runtime_format{"{0:N1}"},
                   crpc::span<const crpc::text::fmt_arg>(money, 1)).ok());
    CRPC_CHECK_EQ(std::string("1,234.5"), out);

    out.clear();
    CRPC_CHECK(crpc::text::append_to_runtime(
                   out, crpc::text::runtime_format{"{0:P}"},
                   crpc::span<const crpc::text::fmt_arg>(money, 1)).ok());
    CRPC_CHECK_EQ(std::string("123450%"), out);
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

CRPC_TEST(static_currency_accepts_numeric_letters) {
    // Same four combinations as the runtime case: a currency value is a plain
    // number for F/E/N/P, so the static path must render the identical text.
    const crpc::text::currency_value money{1234.5, "$"};
    CRPC_CHECK_EQ(std::string("1234.50"), crpc::text::format(CRPC_FMT("{0:F2}"), money));
    CRPC_CHECK_EQ(std::string("1.23e+03"), crpc::text::format(CRPC_FMT("{0:E2}"), money));
    CRPC_CHECK_EQ(std::string("1,234.5"), crpc::text::format(CRPC_FMT("{0:N1}"), money));
    CRPC_CHECK_EQ(std::string("123450%"), crpc::text::format(CRPC_FMT("{0:P}"), money));
}

CRPC_TEST(static_long_literal_is_not_silently_truncated) {
    // The runtime path has a fixed 64-segment capacity; the static path must not
    // inherit it. 10 pairs are the ordinary case, 63 pairs (126 characters) are
    // past that limit, and 65 pairs are the case the runtime path answers with
    // an empty string. Every literal below has exactly twice as many '{' as
    // the pair count in the label.
    {
        // Ten `{{` pairs (20 characters) collapse to ten `{` characters.
        const std::string rendered = crpc::text::format(CRPC_FMT("{{{{{{{{{{{{{{{{{{{{"), 0);
        CRPC_CHECK_EQ(std::string(10, '{'), rendered);
    }
    CRPC_CHECK_EQ(63u, crpc::text::format(CRPC_FMT(
        "{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{"), 0).size());
    CRPC_CHECK_EQ(65u, crpc::text::format(CRPC_FMT(
        "{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{"), 0).size());
    CRPC_CHECK_EQ(66u, crpc::text::format(CRPC_FMT(
        "{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{"), 0).size());
}

CRPC_TEST(static_append_to_long_literal_is_not_silently_truncated) {
    std::string out = "sentinel:";
    CRPC_CHECK(crpc::text::append_to(out, CRPC_FMT(
        "{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{{"), 0).ok());
    CRPC_CHECK_EQ(std::string("sentinel:") + std::string(65, '{'), out);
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

// Padding is written at the placeholder's own position. This pins the output
// byte-for-byte so a "render into a temporary then splice" rewrite cannot
// silently move the padding to the end of the segment.
CRPC_TEST(static_padding_stays_at_placeholder_position) {
    namespace fmt = crpc::text;
    CRPC_CHECK_EQ(std::string("[[ab    ]]"), fmt::format(CRPC_FMT("[[{0,-6}]]"), std::string_view("ab")));
    CRPC_CHECK_EQ(std::string("[[    ab]]"), fmt::format(CRPC_FMT("[[{0,6}]]"), std::string_view("ab")));
    CRPC_CHECK_EQ(std::string("[[ab]]"), fmt::format(CRPC_FMT("[[{0,0}]]"), std::string_view("ab")));
    CRPC_CHECK_EQ(std::string("[[12345]]"), fmt::format(CRPC_FMT("[[{0,3}]]"), std::string_view("12345")));
}

// `{{`/`}}` are folded per literal segment, not across a placeholder. A
// whole-segment append that ignores the boundary would turn the leading `{`
// and the trailing `{` of `a{{{0}}}` into a single `{`.
CRPC_TEST(static_brace_folding_is_per_literal_segment) {
    namespace fmt = crpc::text;
    CRPC_CHECK_EQ(std::string("a{7}"), fmt::format(CRPC_FMT("a{{{0}}}"), 7));
    CRPC_CHECK_EQ(std::string("{7}b"), fmt::format(CRPC_FMT("{{{0}}}b"), 7));
    CRPC_CHECK_EQ(std::string("{{7}}"), fmt::format(CRPC_FMT("{{{{{0}}}}}"), 7));
    CRPC_CHECK_EQ(std::string("a{b7c}d"), fmt::format(CRPC_FMT("a{{b{0}c}}d"), 7));
    CRPC_CHECK_EQ(std::string("a{7}b"), fmt::format(CRPC_FMT("a{{{0}}}b"), 7));
    CRPC_CHECK_EQ(std::string("a{{7}}b"), fmt::format(CRPC_FMT("a{{{{{0}}}}}b"), 7));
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

// A single placeholder surrounded by literals is the common shape. This pins
// that the rendered text is identical whether the literal runs are folded at
// compile time or copied at run time.
CRPC_TEST(static_single_placeholder_with_literals) {
    namespace fmt = crpc::text;
    CRPC_CHECK_EQ(std::string("n=12345"), fmt::format(CRPC_FMT("n={0}"), 12345));
    CRPC_CHECK_EQ(std::string("n=12345,tail"), fmt::format(CRPC_FMT("n={0},tail"), 12345));
    CRPC_CHECK_EQ(std::string("head;n=12345"), fmt::format(CRPC_FMT("head;n={0}"), 12345));
    CRPC_CHECK_EQ(std::string("=12345="), fmt::format(CRPC_FMT("={0}="), 12345));
    CRPC_CHECK_EQ(std::string("12345"), fmt::format(CRPC_FMT("{0}"), 12345));
    CRPC_CHECK_EQ(std::string("n=1234.50"), fmt::format(CRPC_FMT("n={0:F2}"), 1234.5));
    CRPC_CHECK_EQ(std::string("n=12345"), fmt::format(CRPC_FMT("n={0}"), 12345u));
    CRPC_CHECK_EQ(std::string("n=true"), fmt::format(CRPC_FMT("n={0}"), true));
    CRPC_CHECK_EQ(std::string("n=ab"), fmt::format(CRPC_FMT("n={0}"), std::string_view("ab")));
    CRPC_CHECK_EQ(std::string("n=$1,234.50"),
                  fmt::format(CRPC_FMT("n={0:C2}"), crpc::text::currency_value{1234.5, "$"}));
}

CRPC_TEST_MAIN()
