// CRPC -- C#-style formatted output.
//
// Two entry points over one renderer:
//
//   * `crpc::text::format(CRPC_FMT("x={0:F2}"), value)` -- the format string
//     goes through a macro that wraps the literal in a local type with a
//     `static constexpr std::string_view str()`. C++17 cannot put a function
//     parameter into a `static_assert` (the parameter is never a constant
//     expression: MSVC C2131 / GCC "'text' is not a constant expression"),
//     and the two shapes that look like they should work -- `const char(&)[N]`
//     and a wrapper struct by value -- both accept a runtime `char buf[16]`
//     and let it through. The macro is the only shape that is checked at
//     compile time AND refuses a runtime buffer (C2326 / C3493).
//   * `crpc::text::format_runtime(runtime_format{"..."}, args)` for text that
//     is only known at run time (config, network). Errors are reported, never
//     printed half-way: the result is built off to the side and appended only
//     when every segment succeeded.
//
// Specifiers (one meaning in both paths; both end in detail::render_spec):
//   {n}        default rendering for the argument's type
//   {n:D}      decimal integer          (i64, u64)
//   {n:X}      uppercase hex            (i64 two's complement, u64)
//   {n:F<p>}   fixed, <p> decimals      (f64, currency; p defaults to 0)
//   {n:E<p>}   scientific, <p> decimals (f64, currency; p defaults to 0)
//   {n:N<p>}   fixed with ',' grouping  (f64, currency; p defaults to 0)
//   {n:P<p>}   value*100 + '%'          (f64, currency; p defaults to 0)
//   {n:C<p>}   currency symbol + N<p>   (currency ONLY; p defaults to 0)
//   {n,w}      right-aligned in width w
//   {n,-w}     left-aligned in width w
//
// Deliberate differences from .NET, so a caller does not have to discover
// them:
//   * `E` follows std::to_chars: the exponent has at least two digits
//     ("2e+00"), where .NET always uses three ("2.000E+000").
//   * `N` groups with ',' and splits with '.' unconditionally; there is no
//     locale database here.
//   * `C` REQUIRES the symbol: pass `currency_value{amount, "$"}`. A bare
//     number through `C` is an error rather than a guess.
//   * A width and a format letter cannot be combined (`{0,-6:F2}` is not
//     accepted); write the width and the letter separately or format first.
//   * `F` is decimals, not significant digits: `F6` is not `printf("%.6g")`.
//   * Precision defaults to 0 when no digits follow the letter (`{0:F}` on 2.5
//     prints "2", not "2.5" and not "2.500000").
//   * `crpc::text::format` here is the multi-argument formatter; the
//     single-value `crpc::text::format(int64_t|uint64_t|double)` in
//     text/number.hpp is a different overload set and still exists.
#ifndef CRPC_TEXT_FMT_HPP
#define CRPC_TEXT_FMT_HPP

#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

#include <crpc/config.hpp>
#include <crpc/error.hpp>
#include <crpc/span.hpp>

namespace crpc {
namespace text {

enum class fmt_kind : std::uint8_t {
    none,
    i64,
    u64,
    f64,
    str,
    boolean,
    chr,
    currency
};

// Decimal digits plus an explicit symbol: this library has no locale database,
// so `{0:C}` must not choose one.
struct currency_value {
    double amount;
    std::string_view symbol;
};

struct fmt_arg {
    fmt_kind kind = fmt_kind::none;
    std::int64_t i64_value = 0;
    std::uint64_t u64_value = 0;
    double f64_value = 0.0;
    std::string_view str_value{};
    bool bool_value = false;
    char char_value = '\0';

    static fmt_arg of_i64(std::int64_t value) noexcept {
        fmt_arg arg;
        arg.kind = fmt_kind::i64;
        arg.i64_value = value;
        return arg;
    }
    static fmt_arg of_u64(std::uint64_t value) noexcept {
        fmt_arg arg;
        arg.kind = fmt_kind::u64;
        arg.u64_value = value;
        return arg;
    }
    static fmt_arg of_f64(double value) noexcept {
        fmt_arg arg;
        arg.kind = fmt_kind::f64;
        arg.f64_value = value;
        return arg;
    }
    static fmt_arg of_str(std::string_view value) noexcept {
        fmt_arg arg;
        arg.kind = fmt_kind::str;
        arg.str_value = value;
        return arg;
    }
    static fmt_arg of_bool(bool value) noexcept {
        fmt_arg arg;
        arg.kind = fmt_kind::boolean;
        arg.bool_value = value;
        return arg;
    }
    static fmt_arg of_char(char value) noexcept {
        fmt_arg arg;
        arg.kind = fmt_kind::chr;
        arg.char_value = value;
        return arg;
    }
    static fmt_arg of_currency(currency_value value) noexcept {
        fmt_arg arg;
        arg.kind = fmt_kind::currency;
        arg.f64_value = value.amount;
        arg.str_value = value.symbol;
        return arg;
    }
};

// Reaching the runtime parser requires naming this type, which is what keeps a
// runtime string out of the checked path.
struct runtime_format {
    std::string_view text;
};

namespace detail {

enum class spec_kind : std::uint8_t { literal, placeholder };

// Wide enough that `{256}` and `{0,40000}` are representable; both are
// rejected by the parser, but a narrower field would have silently wrapped
// them into a value that renders.
struct fmt_spec {
    spec_kind kind = spec_kind::literal;
    std::uint16_t arg_index = 0;
    char letter = '\0';
    std::int32_t precision = 0;
    std::int32_t width = 0;
    bool left_align = false;
    const char* literal = nullptr;
    std::uint32_t literal_len = 0;
};

// Upper bounds. A width or precision beyond these is an error rather than a
// clamp: a clamp would make a typo look like a deliberate formatting choice.
constexpr std::int32_t k_max_precision = 17;
constexpr std::int32_t k_max_width = 1024;
constexpr std::size_t k_max_args = 8;

[[nodiscard]] CRPC_API status render_spec(std::string& out, const fmt_spec& spec,
                                          const fmt_arg& arg);
[[nodiscard]] CRPC_API result<std::size_t> parse_runtime_size(
    std::string_view text, span<detail::fmt_spec> out);
[[nodiscard]] CRPC_API status mark_literals(std::string_view text,
                                           span<fmt_spec> specs);

template <class T>
constexpr fmt_kind kind_of() {
    using raw = std::remove_cv_t<std::remove_reference_t<T>>;
    if (std::is_same<raw, bool>::value) {
        return fmt_kind::boolean;
    } else if (std::is_same<raw, char>::value) {
        return fmt_kind::chr;
    } else if (std::is_same<raw, currency_value>::value) {
        return fmt_kind::currency;
    } else if (std::is_floating_point<raw>::value) {
        return fmt_kind::f64;
    } else if (std::is_integral<raw>::value) {
        if constexpr (std::is_signed<raw>::value) {
            return fmt_kind::i64;
        } else {
            return fmt_kind::u64;
        }
    } else {
        return fmt_kind::str;
    }
}

constexpr bool is_digit(char ch) { return ch >= '0' && ch <= '9'; }

constexpr bool letter_accepts(char letter, fmt_kind kind) {
    switch (letter) {
    case '\0':
        return true;
    case 'D':
    case 'X':
        return kind == fmt_kind::i64 || kind == fmt_kind::u64;
    case 'F':
    case 'E':
    case 'N':
    case 'P':
        return kind == fmt_kind::f64 || kind == fmt_kind::currency;
    case 'C':
        return kind == fmt_kind::currency;
    default:
        return false;
    }
}

template <class T>
fmt_arg fmt_arg_from(const T& value) {
    using raw = std::remove_cv_t<std::remove_reference_t<T>>;
    if constexpr (std::is_same<raw, bool>::value) {
        return fmt_arg::of_bool(value);
    } else if constexpr (std::is_same<raw, char>::value) {
        return fmt_arg::of_char(value);
    } else if constexpr (std::is_same<raw, currency_value>::value) {
        return fmt_arg::of_currency(value);
    } else if constexpr (std::is_floating_point<raw>::value) {
        return fmt_arg::of_f64(value);
    } else if constexpr (std::is_integral<raw>::value && std::is_signed<raw>::value) {
        return fmt_arg::of_i64(static_cast<std::int64_t>(value));
    } else if constexpr (std::is_integral<raw>::value) {
        return fmt_arg::of_u64(static_cast<std::uint64_t>(value));
    } else if constexpr (std::is_same<raw, std::string>::value) {
        return fmt_arg::of_str(value);
    } else if constexpr (std::is_same<raw, std::string_view>::value) {
        return fmt_arg::of_str(value);
    } else if constexpr (std::is_same<raw, const char*>::value) {
        return fmt_arg::of_str(value);
    } else {
        return fmt_arg::of_str(value);
    }
}

// ONE constexpr predicate. A `for` loop of static_asserts cannot be used: the
// loop variable is not a constant expression (MSVC C2131).
template <std::size_t ArgCount>
constexpr bool validate(std::string_view text,
                        const std::array<fmt_kind, ArgCount>& kinds) {
    std::size_t i = 0;
    std::size_t seen = 0;
    while (i < text.size()) {
        const char ch = text[i];
        if (ch == '}') {
            if (i + 1 < text.size() && text[i + 1] == '}') {
                i += 2;
                continue;
            }
            return false;
        }
        if (ch != '{') {
            ++i;
            continue;
        }
        if (i + 1 < text.size() && text[i + 1] == '{') {
            i += 2;
            continue;
        }
        ++i;
        if (i >= text.size() || !is_digit(text[i])) {
            return false;
        }
        std::uint32_t index = 0;
        while (i < text.size() && is_digit(text[i])) {
            index = index * 10u + static_cast<std::uint32_t>(text[i] - '0');
            if (index > k_max_width) {
                return false;
            }
            ++i;
        }
        char letter = '\0';
        std::int32_t precision = 0;
        std::int32_t width = 0;
        if (i < text.size() && text[i] == ':') {
            ++i;
            if (i >= text.size()) {
                return false;
            }
            letter = text[i];
            ++i;
            if ((letter == 'D' || letter == 'X') && i < text.size() && is_digit(text[i])) {
                return false;
            }
            while (i < text.size() && is_digit(text[i])) {
                precision = precision * 10 + (text[i] - '0');
                if (precision > k_max_precision) {
                    return false;
                }
                ++i;
            }
        } else if (i < text.size() && text[i] == ',') {
            ++i;
            if (i < text.size() && text[i] == '-') {
                ++i;
            }
            if (i >= text.size() || !is_digit(text[i])) {
                return false;
            }
            while (i < text.size() && is_digit(text[i])) {
                width = width * 10 + (text[i] - '0');
                if (width > k_max_width) {
                    return false;
                }
                ++i;
            }
        }
        if (i >= text.size() || text[i] != '}') {
            return false;
        }
        ++i;
        if (index >= ArgCount) {
            return false;
        }
        if (!letter_accepts(letter, kinds[index])) {
            return false;
        }
        ++seen;
    }
    return seen <= ArgCount;
}

// Compile-time parse of one format string into a fixed spec list. The spec is
// padded with zeroed entries; `parse_runtime_size` is the runtime equivalent
// that reports how many are meaningful.
template <std::size_t Cap>
constexpr std::array<fmt_spec, Cap> parse_literal(std::string_view text) {
    std::array<fmt_spec, Cap> specs{};
    std::size_t used = 0;
    std::size_t i = 0;
    std::size_t literal_start = 0;
    bool ended_with_placeholder = false;
    while (i < text.size()) {
        const char ch = text[i];
        if (ch == '}') {
            i += (i + 1 < text.size() && text[i + 1] == '}') ? 2 : 1;
            continue;
        }
        if (ch != '{') {
            ++i;
            continue;
        }
        if (i + 1 < text.size() && text[i + 1] == '{') {
            i += 2;
            continue;
        }
        if (literal_start < i && used < Cap) {
            fmt_spec lit;
            lit.kind = spec_kind::literal;
            lit.literal = text.data() + literal_start;
            lit.literal_len = static_cast<std::uint32_t>(i - literal_start);
            specs[used++] = lit;
        }
        ended_with_placeholder = false;
        ++i;
        std::uint32_t index = 0;
        while (i < text.size() && is_digit(text[i])) {
            index = index * 10u + static_cast<std::uint32_t>(text[i] - '0');
            ++i;
        }
        fmt_spec spec;
        spec.kind = spec_kind::placeholder;
        spec.arg_index = static_cast<std::uint16_t>(index);
        if (i < text.size() && text[i] == ':') {
            ++i;
            spec.letter = text[i];
            ++i;
            while (i < text.size() && is_digit(text[i])) {
                spec.precision = spec.precision * 10 + (text[i] - '0');
                ++i;
            }
        } else if (i < text.size() && text[i] == ',') {
            ++i;
            if (i < text.size() && text[i] == '-') {
                spec.left_align = true;
                ++i;
            }
            while (i < text.size() && is_digit(text[i])) {
                spec.width = spec.width * 10 + (text[i] - '0');
                ++i;
            }
        }
        while (i < text.size() && text[i] != '}') {
            ++i;
        }
        if (i < text.size()) {
            ++i;
        }
        if (used < Cap) {
            specs[used++] = spec;
        }
        literal_start = i;
        ended_with_placeholder = true;
    }
    if (literal_start < text.size() && used < Cap) {
        fmt_spec lit;
        lit.kind = spec_kind::literal;
        lit.literal = text.data() + literal_start;
        lit.literal_len = static_cast<std::uint32_t>(text.size() - literal_start);
        specs[used++] = lit;
    } else if (!text.empty() && ended_with_placeholder && used < Cap) {
        specs[used++] = fmt_spec{};
    }
    return specs;
}

} // namespace detail

template <class S, class... Args>
std::string format(S, Args&&... args) {
    static_assert(sizeof...(Args) <= detail::k_max_args,
                  "too many arguments: use format_runtime for this call");
    constexpr std::string_view text = S::str();
    constexpr std::array<fmt_kind, sizeof...(Args)> kinds = {detail::kind_of<Args>()...};
    static_assert(detail::validate(text, kinds),
                  "format string does not match the argument list");
    constexpr auto specs = detail::parse_literal<2 * (text.size() + 2)>(text);
    const std::array<fmt_arg, sizeof...(Args)> argv = {detail::fmt_arg_from(args)...};
    std::string out;
    std::size_t used_specs = specs.size();
    for (std::size_t i = 0; i < specs.size(); ++i) {
        if (specs[i].kind == detail::spec_kind::literal && specs[i].literal_len == 0) {
            used_specs = i;
            break;
        }
    }
    for (std::size_t spec_index = 0; spec_index < used_specs; ++spec_index) {
        const auto& entry = specs[spec_index];
        const auto& spec = entry;
        if (spec.kind == detail::spec_kind::literal) {
            for (std::uint32_t i = 0; i < spec.literal_len; ++i) {
                const char ch = spec.literal[i];
                if ((ch == '{' || ch == '}') && i + 1 < spec.literal_len &&
                    spec.literal[i + 1] == ch) {
                    out.push_back(ch);
                    ++i;
                } else {
                    out.push_back(ch);
                }
            }
            continue;
        }
        const fmt_arg& arg = argv[spec.arg_index];
        if ((spec.letter == '\0' || spec.letter == 'D') && spec.width == 0 &&
            (arg.kind == fmt_kind::i64 || arg.kind == fmt_kind::u64)) {
            char buffer[32];
            const std::to_chars_result converted =
                arg.kind == fmt_kind::u64
                    ? std::to_chars(buffer, buffer + sizeof(buffer), arg.u64_value, 10)
                    : std::to_chars(buffer, buffer + sizeof(buffer), arg.i64_value, 10);
            if (converted.ec != std::errc() ||
                static_cast<std::size_t>(converted.ptr - buffer) > out.max_size() - out.size()) {
                return std::string();
            }
            out.append(buffer, static_cast<std::size_t>(converted.ptr - buffer));
            continue;
        }
        if (!detail::render_spec(out, spec, argv[spec.arg_index]).ok()) {
            return std::string();
        }
    }
    return out;
}

template <class S, class T,
          std::enable_if_t<(std::is_integral<std::remove_cv_t<std::remove_reference_t<T>>>::value &&
                            !std::is_same<std::remove_cv_t<std::remove_reference_t<T>>, bool>::value &&
                            !std::is_same<std::remove_cv_t<std::remove_reference_t<T>>, char>::value), int> = 0>
std::string format(S, T&& value) {
    static_assert(detail::kind_of<T>() == fmt_kind::i64 || detail::kind_of<T>() == fmt_kind::u64,
                  "integer format overload requires an integer");
    constexpr std::string_view text = S::str();
    constexpr std::array<fmt_kind, 1> kinds = {detail::kind_of<T>()};
    static_assert(detail::validate(text, kinds),
                  "format string does not match the argument list");
    constexpr auto specs = detail::parse_literal<2 * (text.size() + 2)>(text);
    std::string out;
    std::size_t used_specs = specs.size();
    for (std::size_t i = 0; i < specs.size(); ++i) {
        if (specs[i].kind == detail::spec_kind::literal && specs[i].literal_len == 0) {
            used_specs = i;
            break;
        }
    }
    for (std::size_t spec_index = 0; spec_index < used_specs; ++spec_index) {
        const auto& spec = specs[spec_index];
        if (spec.kind == detail::spec_kind::literal) {
            for (std::uint32_t i = 0; i < spec.literal_len; ++i) {
                const char ch = spec.literal[i];
                if ((ch == '{' || ch == '}') && i + 1 < spec.literal_len && spec.literal[i + 1] == ch) {
                    out.push_back(ch);
                    ++i;
                } else out.push_back(ch);
            }
            continue;
        }
        if (spec.width == 0 && (spec.letter == '\0' || spec.letter == 'D')) {
            char buffer[32];
            const auto converted = [&]() {
                if constexpr (std::is_signed<std::remove_cv_t<std::remove_reference_t<T>>>::value) {
                    return std::to_chars(buffer, buffer + sizeof(buffer), static_cast<std::int64_t>(value), 10);
                } else {
                    return std::to_chars(buffer, buffer + sizeof(buffer), static_cast<std::uint64_t>(value), 10);
                }
            }();
            if (converted.ec != std::errc()) return std::string();
            out.append(buffer, static_cast<std::size_t>(converted.ptr - buffer));
        } else {
            const std::array<fmt_arg, 1> argv = {detail::fmt_arg_from(value)};
            if (!detail::render_spec(out, spec, argv[0]).ok()) return std::string();
        }
    }
    return out;
}

template <class S, class... Args>
status append_to(std::string& out, S spec_string, Args&&... args) {
    const std::string rendered = format(spec_string, std::forward<Args>(args)...);
    if (rendered.size() > out.max_size() - out.size()) {
        return status{rpc_code::resource_exhausted};
    }
    out.append(rendered);
    return status{};
}

[[nodiscard]] CRPC_API result<std::string> format_runtime(
    runtime_format format_string, span<const fmt_arg> args);
[[nodiscard]] CRPC_API status append_to_runtime(
    std::string& out, runtime_format format_string, span<const fmt_arg> args);

} // namespace text
} // namespace crpc

// The literal wrapper. `__VA_ARGS__` (not `s`) so a comma inside the format
// text does not split the macro arguments.
#define CRPC_FMT(...)                                                          \
    [] {                                                                       \
        struct crpc_fmt_literal {                                              \
            static constexpr std::string_view str() { return __VA_ARGS__; }    \
        };                                                                     \
        return crpc_fmt_literal{};                                             \
    }()

#endif // CRPC_TEXT_FMT_HPP
