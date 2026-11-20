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

CRPC_TEST_MAIN()
