// CRPC -- formatting renderer and runtime parser.
#include <crpc/text/fmt.hpp>

#include <charconv>
#include <cmath>
#include <cstring>
#include <system_error>
#include <array>
#include <limits>

namespace {

crpc::status parse_error(std::size_t offset, const char* reason) {
    std::string message = reason;
    message += " at offset ";
    message += std::to_string(offset);
    return crpc::status{crpc::rpc_code::invalid_argument, std::move(message)};
}

bool digit(char ch) noexcept { return ch >= '0' && ch <= '9'; }

} // namespace

namespace crpc {
namespace text {
namespace detail {
namespace {

status invalid(const char* message) {
    return status{rpc_code::invalid_argument, message};
}

bool can_append(const std::string& out, std::size_t count) noexcept {
    return count <= out.max_size() - out.size();
}

bool append_checked(std::string& out, std::string_view text) {
    if (!can_append(out, text.size())) {
        return false;
    }
    out.append(text.data(), text.size());
    return true;
}

status to_chars_checked(std::string& out, double value, std::chars_format format,
                        std::int32_t precision, bool use_precision) {
    char buffer[512];
    std::to_chars_result result{};
    if (use_precision) {
        result = std::to_chars(buffer, buffer + sizeof(buffer), value, format, precision);
    } else {
        result = std::to_chars(buffer, buffer + sizeof(buffer), value, format);
    }
    if (result.ec != std::errc()) {
        return invalid("floating-point conversion failed");
    }
    const std::string_view rendered(buffer, static_cast<std::size_t>(result.ptr - buffer));
    if (!append_checked(out, rendered)) {
        return invalid("formatted output too large");
    }
    return status{};
}

status render_numeric(std::string& out, char letter, std::int32_t precision,
                      const fmt_arg& arg) {
    if (letter == 'C' && arg.kind != fmt_kind::currency) {
        return invalid("C requires a currency value");
    }
    if (letter == 'D' || letter == 'X') {
        if (precision != 0) {
            return invalid("integer specifier cannot have precision");
        }
        if (arg.kind != fmt_kind::i64 && arg.kind != fmt_kind::u64) {
            return invalid("integer specifier requires an integer value");
        }
        char buffer[64];
        std::to_chars_result result{};
        if (letter == 'X') {
            const std::uint64_t value = arg.kind == fmt_kind::u64
                                            ? arg.u64_value
                                            : static_cast<std::uint64_t>(arg.i64_value);
            result = std::to_chars(buffer, buffer + sizeof(buffer), value, 16);
        } else if (arg.kind == fmt_kind::u64) {
            result = std::to_chars(buffer, buffer + sizeof(buffer), arg.u64_value, 10);
        } else {
            result = std::to_chars(buffer, buffer + sizeof(buffer), arg.i64_value, 10);
        }
        if (result.ec != std::errc()) {
            return invalid("integer conversion failed");
        }
        for (char* p = buffer; p != result.ptr; ++p) {
            if (*p >= 'a' && *p <= 'f') {
                *p = static_cast<char>(*p - 'a' + 'A');
            }
        }
        const std::string_view rendered(buffer, static_cast<std::size_t>(result.ptr - buffer));
        return append_checked(out, rendered) ? status{} : invalid("formatted output too large");
    }

    if (letter == 'F' || letter == 'E' || letter == 'N' || letter == 'P' ||
        letter == 'C') {
        if (arg.kind != fmt_kind::f64 && arg.kind != fmt_kind::currency) {
            return invalid("floating-point specifier requires a numeric value");
        }
        if (letter == 'C') {
            if (!append_checked(out, arg.str_value)) {
                return invalid("formatted output too large");
            }
            return render_numeric(out, 'N', precision, fmt_arg::of_f64(arg.f64_value));
        }
        const double value = letter == 'P' ? arg.f64_value * 100.0 : arg.f64_value;
        if (letter == 'E') {
            return to_chars_checked(out, value, std::chars_format::scientific, precision, true);
        }
        if (letter == 'F' || letter == 'P') {
            const status converted = to_chars_checked(out, value, std::chars_format::fixed,
                                                       precision, true);
            if (!converted.ok() || letter != 'P') {
                return converted;
            }
            return append_checked(out, "%") ? status{} : invalid("formatted output too large");
        }

        std::string fixed;
        const status converted = to_chars_checked(fixed, value, std::chars_format::fixed,
                                                   precision, true);
        if (!converted.ok()) {
            return converted;
        }
        std::size_t decimal = fixed.find('.');
        if (decimal == std::string::npos) {
            if (!std::isfinite(value)) {
                return append_checked(out, fixed) ? status{} : invalid("formatted output too large");
            }
            decimal = fixed.size();
        }
        std::size_t integer_start = 0;
        if (!fixed.empty() && (fixed[0] == '-' || fixed[0] == '+')) {
            integer_start = 1;
        }
        const std::size_t digits = decimal + integer_start;
        const std::size_t separators = digits > 0 ? (digits - 1) / 3 : 0;
        const std::size_t total = fixed.size() + separators;
        if (!can_append(out, total)) {
            return invalid("formatted output too large");
        }
        out.append(fixed.data(), integer_start);
        for (std::size_t i = integer_start; i < decimal; ++i) {
            if (i != integer_start && ((decimal - i) % 3) == 0) {
                out.push_back(',');
            }
            out.push_back(fixed[i]);
        }
        if (decimal < fixed.size()) {
            out.append(fixed.data() + decimal, fixed.size() - decimal);
        }
        return status{};
    }

    return invalid("unsupported format specifier");
}

status render_default(std::string& out, const fmt_arg& arg) {
    switch (arg.kind) {
    case fmt_kind::i64:
        return render_numeric(out, 'D', 0, arg);
    case fmt_kind::u64:
        return render_numeric(out, 'D', 0, arg);
    case fmt_kind::f64:
        return to_chars_checked(out, arg.f64_value, std::chars_format::general, 0, false);
    case fmt_kind::str:
        return append_checked(out, arg.str_value) ? status{} : invalid("formatted output too large");
    case fmt_kind::boolean:
        return append_checked(out, arg.bool_value ? "true" : "false")
                   ? status{}
                   : invalid("formatted output too large");
    case fmt_kind::chr:
        return append_checked(out, std::string_view(&arg.char_value, 1))
                   ? status{}
                   : invalid("formatted output too large");
    case fmt_kind::currency:
        return render_numeric(out, 'C', 0, arg);
    default:
        return invalid("unsupported argument type");
    }
}

} // namespace

static status render_segment_impl(std::string& out, const fmt_spec& spec, const fmt_arg& arg) {
    if (spec.precision < 0 || spec.precision > k_max_precision) {
        return invalid("precision out of range");
    }
    if (spec.width < 0 || spec.width > k_max_width) {
        return invalid("width out of range");
    }
    if (spec.kind != spec_kind::placeholder) {
        return invalid("expected a placeholder specifier");
    }

    std::string staged;
    if (spec.width == 0 && (spec.letter == '\0' || spec.letter == 'D') &&
        (arg.kind == fmt_kind::i64 || arg.kind == fmt_kind::u64)) {
        char buffer[32];
        const std::to_chars_result converted = arg.kind == fmt_kind::u64
            ? std::to_chars(buffer, buffer + sizeof(buffer), arg.u64_value, 10)
            : std::to_chars(buffer, buffer + sizeof(buffer), arg.i64_value, 10);
        if (converted.ec != std::errc()) {
            return invalid("integer conversion failed");
        }
        const std::size_t count = static_cast<std::size_t>(converted.ptr - buffer);
        if (count > out.max_size() - out.size()) {
            return invalid("formatted output too large");
        }
        out.append(buffer, count);
        return status{};
    }
    status rendered;
    if (spec.letter == '\0') rendered = render_default(staged, arg);
    else rendered = render_numeric(staged, spec.letter, spec.precision, arg);
    if (!rendered.ok()) return rendered;
    if (staged.size() < static_cast<std::size_t>(spec.width)) {
        const std::size_t padding = static_cast<std::size_t>(spec.width) - staged.size();
        if (!can_append(staged, padding)) {
            return invalid("formatted output too large");
        }
            if (spec.left_align) {
                staged.append(padding, ' ');
            } else {
                staged.insert(0, padding, ' ');
        }
    }
    if (!append_checked(out, staged)) {
        return invalid("formatted output too large");
    }
    return status{};
}
#if defined(CRPC_TESTING)
status render_spec(std::string& out, const fmt_spec& spec, const fmt_arg& arg) {
    return render_segment_impl(out, spec, arg);
}
#endif

static result<std::size_t> parse_runtime_size_impl(std::string_view text, span<fmt_spec> out) {
    std::size_t i = 0;
    std::size_t used = 0;
    std::size_t literal_start = 0;
    auto emit_literal = [&](std::size_t start, std::size_t end) -> status {
        if (start == end) {
            return status{};
        }
        if (used < out.size()) {
            fmt_spec spec;
            spec.kind = spec_kind::literal;
            spec.literal = text.data() + start;
            spec.literal_len = static_cast<std::uint32_t>(end - start);
            out[used] = spec;
        }
        ++used;
        return status{};
    };
    while (i < text.size()) {
        if (text[i] == '}') {
            if (i + 1 < text.size() && text[i + 1] == '}') {
                const status emitted = emit_literal(literal_start, i);
                if (!emitted.ok()) return emitted.code();
                const std::size_t escaped_start = i;
                if (used < out.size()) {
                    fmt_spec escaped;
                    escaped.kind = spec_kind::literal;
                    escaped.literal = text.data() + escaped_start;
                    escaped.literal_len = 1;
                    out[used] = escaped;
                }
                ++used;
                i += 2;
                literal_start = i;
                continue;
            }
            return parse_error(i, "stray '}'").error();
        }
        if (text[i] != '{') {
            ++i;
            continue;
        }
        if (i + 1 < text.size() && text[i + 1] == '{') {
            const status emitted = emit_literal(literal_start, i);
            if (!emitted.ok()) return emitted.code();
            if (used < out.size()) {
                fmt_spec escaped;
                escaped.kind = spec_kind::literal;
                    escaped.literal = text.data() + i;
                escaped.literal_len = 1;
                out[used] = escaped;
            }
            ++used;
            i += 2;
            literal_start = i;
            continue;
        }
        const std::size_t open = i;
        const status emitted = emit_literal(literal_start, open);
        if (!emitted.ok()) return emitted.code();
        ++i;
        if (i >= text.size() || !digit(text[i])) {
            return parse_error(open, "placeholder requires an index").error();
        }
        std::uint32_t index = 0;
        while (i < text.size() && digit(text[i])) {
            const std::uint32_t value = static_cast<std::uint32_t>(text[i] - '0');
            if (index > 6553u || (index == 6553u && value > 5u)) {
                return parse_error(open, "argument index out of range").error();
            }
            index = index * 10u + value;
            ++i;
        }
        fmt_spec spec;
        spec.kind = spec_kind::placeholder;
        spec.arg_index = static_cast<std::uint16_t>(index);
        if (i < text.size() && text[i] == ':') {
            ++i;
            if (i >= text.size() || text[i] == '}') {
                return parse_error(i, "empty format specifier").error();
            }
            spec.letter = text[i++];
            if (spec.letter == 'D' || spec.letter == 'X') {
                if (i < text.size() && digit(text[i])) {
                    return parse_error(i, "integer specifier cannot have precision").error();
                }
            }
            while (i < text.size() && digit(text[i])) {
                spec.precision = spec.precision * 10 + (text[i] - '0');
                if (spec.precision > k_max_precision) {
                    return parse_error(i, "precision out of range").error();
                }
                ++i;
            }
        } else if (i < text.size() && text[i] == ',') {
            ++i;
            if (i < text.size() && text[i] == '-') {
                spec.left_align = true;
                ++i;
            }
            if (i >= text.size() || !digit(text[i])) {
                return parse_error(i, "width requires digits").error();
            }
            while (i < text.size() && digit(text[i])) {
                spec.width = spec.width * 10 + (text[i] - '0');
                if (spec.width > k_max_width) {
                    return parse_error(i, "width out of range").error();
                }
                ++i;
            }
        }
        if (i >= text.size()) {
            return parse_error(open, "unclosed '{'").error();
        }
        if (text[i] != '}') {
            return parse_error(i, "unsupported placeholder syntax").error();
        }
        ++i;
        if (used < out.size()) {
            out[used] = spec;
        }
        ++used;
        literal_start = i;
    }
    const status emitted = emit_literal(literal_start, text.size());
    if (!emitted.ok()) return emitted.code();
    return used;
}

#if defined(CRPC_TESTING)
static status mark_literals_impl(std::string_view text, span<fmt_spec> specs) {
    std::size_t literal_index = 0;
    for (std::size_t i = 0; i < specs.size(); ++i) {
        if (specs[i].kind == spec_kind::literal) {
            if (specs[i].literal == nullptr || specs[i].literal_len == 0) {
                return parse_error(literal_index, "invalid literal segment");
            }
            ++literal_index;
        }
    }
    (void)text;
    return status{};
}
#endif

#if defined(CRPC_TESTING)
result<std::size_t> parse_runtime_size(std::string_view text, span<fmt_spec> out) {
    return parse_runtime_size_impl(text, out);
}

status mark_literals(std::string_view text, span<fmt_spec> specs) {
    return mark_literals_impl(text, specs);
}
#endif

} // namespace detail

status append_to_runtime(std::string& out, runtime_format format_string,
                         span<const fmt_arg> args) {
    std::array<detail::fmt_spec, 64> specs{};
    const auto parsed = detail::parse_runtime_size_impl(format_string.text,
                                                   span<detail::fmt_spec>(specs.data(), specs.size()));
    if (!parsed.ok()) {
        // `code()` alone would drop the offset the parser attached to the
        // failure ("argument index out of range at offset 5"), leaving the caller
        // with a bare code and nothing to act on.
        return parsed.error();
    }
    if (parsed.value() > specs.size()) {
        return status{rpc_code::invalid_argument, "format has too many segments"};
    }
    std::string staged;
    for (std::size_t i = 0; i < parsed.value(); ++i) {
        const auto& spec = specs[i];
        if (spec.kind == detail::spec_kind::literal) {
            if (spec.literal_len > staged.max_size() - staged.size()) {
                return status{rpc_code::resource_exhausted};
            }
            staged.append(spec.literal, spec.literal_len);
        } else {
            if (spec.arg_index >= args.size()) {
                return status{rpc_code::invalid_argument, "argument index out of range"};
            }
            if (!detail::letter_accepts(spec.letter, args[spec.arg_index].kind)) {
                return status{rpc_code::invalid_argument, "specifier does not accept argument"};
            }
            const status rendered = detail::render_segment_impl(staged, spec, args[spec.arg_index]);
            if (!rendered.ok()) {
                return rendered;
            }
        }
    }
    if (staged.size() > out.max_size() - out.size()) {
        return status{rpc_code::resource_exhausted};
    }
    out.append(staged);
    return status{};
}

result<std::string> format_runtime(runtime_format format_string,
                                   span<const fmt_arg> args) {
    std::string out;
    const status result = append_to_runtime(out, format_string, args);
    if (!result.ok()) {
        return result.error();
    }
    return out;
}

} // namespace text
} // namespace crpc
