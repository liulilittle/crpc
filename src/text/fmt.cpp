// CRPC -- formatting renderer and runtime parser.
#include <crpc/text/fmt.hpp>

#include <charconv>
#include <cmath>
#include <cstring>
#include <system_error>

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
        if (arg.kind != fmt_kind::i64 && arg.kind != fmt_kind::u64) {
            return invalid("integer specifier requires an integer value");
        }
        char buffer[64];
        std::to_chars_result result{};
        if (letter == 'X') {
            const std::uint64_t value = static_cast<std::uint64_t>(arg.i64_value);
            result = std::to_chars(buffer, buffer + sizeof(buffer), value, 16);
        } else if (arg.kind == fmt_kind::u64) {
            const auto value = static_cast<std::uint64_t>(arg.i64_value);
            result = std::to_chars(buffer, buffer + sizeof(buffer), value, 10);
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

status render_spec(std::string& out, const fmt_spec& spec, const fmt_arg& arg) {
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
    status rendered;
    if (spec.letter == '\0') {
        rendered = render_default(staged, arg);
    } else {
        rendered = render_numeric(staged, spec.letter, spec.precision, arg);
    }
    if (!rendered.ok()) {
        return rendered;
    }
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

} // namespace detail
} // namespace text
} // namespace crpc
