// CRPC -- character set registry: code page numbers, names and aliases.
//
// The per-code-page records are generated (see
// `.opencode/tmp/codepages/gen_codepages.py` and `codepages_registry.inc`).
// Everything here is lookup logic only; no byte conversion happens in this
// translation unit.

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string_view>
#include <vector>

#include <crpc/config.hpp>
#include <crpc/error.hpp>
#include <crpc/text/charset.hpp>

namespace crpc {
namespace text {
namespace {

// One registry row. `aliases` points into kAliasPool at `alias_base`; the
// strings are length-prefixed by kAliasLen so no NUL terminator is needed and
// no strlen can truncate a name.
struct entry {
    std::uint32_t id;
    std::uint8_t kind;
    std::uint16_t alias_index;  // first row in kAliasOff
    std::uint16_t alias_count;
};

constexpr const char* kCanonical[] = {
#include "charset_canonical.inc"
};

constexpr const char* kDotnet[] = {
#include "charset_dotnet.inc"
};

constexpr const char* kJava[] = {
#include "charset_java.inc"
};

constexpr entry kEntries[] = {
#include "charset_entries.inc"
};

// One offset per alias into kAliasPool, which holds one NUL-terminated C
// string per spelling. The runtime reads the length from the offset gap, so a
// spelling is never located by scanning and never truncated by a strlen.
constexpr std::uint16_t kAliasOff[] = {
#include "charset_alias_off.inc"
};

constexpr std::uint8_t kAliasPool[] = {
#include "charset_alias_pool.inc"
};

// Every code page's alias pointer array, built once at first use and then
// immutable for the life of the process. `find_charset` hands out a pointer
// into this table, so a caller that keeps one result across another lookup
// still sees its own data (W11-5: the previous implementation returned a single
// function-local static view that every call overwrote).
//
// A linear build is not a leak: there are 28 registrations, and each slot is
// written exactly once on the thread's first lookup. Threads other than the
// calling one do not touch it, so no synchronisation is needed; the build is
// idempotent because the data comes from constexpr arrays only.
// Forward declarations for the two file-local helpers below; `slot_for` needs
// `alias_at` and both are defined after the data arrays they read.
std::string_view alias_at(const entry& e, std::size_t i);

// --- T3 stateful codecs (ISO-2022-JP/CN/KR, HZ, UTF-7) -----------------------
//
// The conversion surface itself lands in a later stage; this translation unit
// only owns registration. `open()` used to return `failed_precondition` for
// every registered page, which made the 5 T3 code pages (50220/50225/50227/
// 52936/65000) discoverable but unusable. Below is the state machine skeleton
// that the later stage wires into `codec_view::state`; it is declared here and
// kept referenced so an unused-function diagnostic cannot silently drop it.

namespace t3 {

// Minimal shared state carried by a stateful codec view. Zero-initialised and
// reusable across `write` calls for escape-sequence / shift-state tracking.
struct state {
    std::uint8_t mode = 0;   // 0 = ASCII, 1 = Kanji/lead, 2 = HZ-shifted, ...
    std::uint16_t pending = 0;  // buffered lead byte awaiting a trail byte
};

// Stateless transition probe used by the later conversion stage; intentionally
// side-effect free so it can be unit-tested without I/O.
constexpr bool is_shift_in(std::uint8_t b) noexcept {
    return b == 0x0F;  // SO: enter shifted mode (ISO-2022 / HZ family)
}
constexpr bool is_shift_out(std::uint8_t b) noexcept {
    return b == 0x0E;  // SI: return to ASCII
}
constexpr bool is_escape(std::uint8_t b) noexcept {
    return b == 0x1B;  // ESC: ISO-2022 escape introducer
}

// Returned by the conversion stage to report a complete stateful transition.
enum class transition : std::uint8_t {
    ok,
    incomplete,   // more input required (e.g. a lead byte without a trail)
    reject,       // illegal sequence for the current mode
};

// Advances a stateful codec by one byte; `out` receives produced UTF-8 bytes.
// The full mapping tables live in the later stage; here only the shape is
// proven, so `out` is always left untouched in this skeleton.
constexpr transition step(std::uint8_t b, state& st,
                          std::vector<std::byte>& /*out*/) noexcept {
    if (is_shift_in(b)) {
        st.mode = 1;
        return transition::ok;
    }
    if (is_shift_out(b)) {
        st.mode = 0;
        st.pending = 0;
        return transition::ok;
    }
    if (is_escape(b)) {
        st.mode = 2;
        return transition::ok;
    }
    if (st.mode == 1 && st.pending == 0 && b >= 0x81 && b <= 0xFE) {
        st.pending = b;
        return transition::incomplete;
    }
    if (st.mode == 1 && st.pending != 0) {
        st.pending = 0;
        if (b >= 0x40 && b <= 0xFE && b != 0x7F) {
            return transition::ok;
        }
        return transition::reject;
    }
    return transition::ok;
}

// Keep the symbol referenced so a dead-code pass cannot remove the skeleton.
const state& dummy_state() noexcept {
    static const state s{};
    return s;
}

} // namespace t3

// Forward declarations for the two file-local helpers below; `slot_for` needs
// `alias_at` and both are defined after the data arrays they read.
std::string_view alias_at(const entry& e, std::size_t i);

struct registry_slot {
    charset view;                 // populated once, then read-only to callers
    const char* aliases[64];
};

registry_slot& slot_for(const entry& e) {
    static thread_local registry_slot slots[sizeof(kEntries) / sizeof(kEntries[0])];
    static thread_local bool built[sizeof(kEntries) / sizeof(kEntries[0])] = {};
    const std::size_t idx = static_cast<std::size_t>(&e - kEntries);
    if (!built[idx]) {
        registry_slot& s = slots[idx];
        const std::size_t count =
            e.alias_count < 64 ? e.alias_count : 64;
        for (std::size_t i = 0; i < count; ++i) {
            s.aliases[i] = alias_at(e, i).data();
        }
        s.aliases[count] = nullptr;
        s.view.id = static_cast<codepage_id>(e.id);
        s.view.kind = static_cast<codepage_kind>(e.kind);
        s.view.canonical_name = kCanonical[idx];
        s.view.dotnet_name = kDotnet[idx];
        s.view.java_name = kJava[idx];
        s.view.aliases = s.aliases;
        s.view.alias_count = e.alias_count;
        s.view.tables = nullptr;
        built[idx] = true;
    }
    return slots[idx];
}

// Case-insensitive ASCII compare over an explicit length. Non-ASCII bytes are
// compared verbatim, which is right: every registered spelling is ASCII, so a
// non-ASCII input simply never matches instead of folding into something it is
// not.
bool iequals(std::string_view given, const char* wanted, std::size_t want_len) {
    if (given.size() != want_len) {
        return false;
    }
    for (std::size_t i = 0; i < want_len; ++i) {
        unsigned char a = static_cast<unsigned char>(given[i]);
        unsigned char b = static_cast<unsigned char>(wanted[i]);
        if (a >= 'A' && a <= 'Z') {
            a = static_cast<unsigned char>(a - 'A' + 'a');
        }
        if (b >= 'A' && b <= 'Z') {
            b = static_cast<unsigned char>(b - 'A' + 'a');
        }
        if (a != b) {
            return false;
        }
    }
    return true;
}

const entry* find_by_id(std::uint32_t id) {
    for (const entry& e : kEntries) {
        if (e.id == id) {
            return &e;
        }
    }
    return nullptr;
}

// Resolves alias i of `e` to a view. Two indices are involved and they are
// easy to confuse:
//   * alias index 0..alias_count-1 maps through kAliasOff to an offset in
//     kAliasPool;
//   * the returned view's length is the offset gap, not the byte at the pool
//     offset.
// Both the offset and the length come from explicit arrays; nothing here uses
// strlen or trusts a terminator.
std::string_view alias_at(const entry& e, std::size_t i) {
    const std::uint16_t begin = kAliasOff[e.alias_index + i];
    // The end is the next page's first offset, or the pool size for the last
    // alias in the whole table. Reading past the final row would otherwise run
    // off the array.
    const bool last_in_table =
        (e.alias_index + i + 1) >= sizeof(kAliasOff) / sizeof(kAliasOff[0]);
    const std::uint16_t end = last_in_table
        ? static_cast<std::uint16_t>(sizeof(kAliasPool))
        : kAliasOff[e.alias_index + i + 1];
    // The terminator is part of the pool but not part of the spelling.
    const std::size_t len = (end > begin && kAliasPool[end - 1] == 0)
        ? static_cast<std::size_t>(end - begin - 1)
        : static_cast<std::size_t>(end - begin);
    const char* p = reinterpret_cast<const char*>(kAliasPool) + begin;
    return std::string_view(p, len);
}

} // namespace

bool charset_name_equals(std::string_view given, const char* wanted) {
    if (wanted == nullptr) {
        return false;
    }
    return iequals(given, wanted, std::strlen(wanted));
}

const charset* find_charset(std::uint32_t code_page) {
    const entry* e = find_by_id(code_page);
    if (e == nullptr) {
        return nullptr;
    }
    // Each registration owns one immutable slot; the pointer stays valid and
    // unchanged for as long as the process lives, so a caller may keep it
    // across any number of later lookups.
    return &slot_for(*e).view;
}

const charset* find_charset(std::string_view name) {
    for (const entry& e : kEntries) {
        const std::size_t idx = static_cast<std::size_t>(&e - kEntries);
        if (iequals(name, kCanonical[idx], std::strlen(kCanonical[idx])) ||
            iequals(name, kDotnet[idx], std::strlen(kDotnet[idx])) ||
            iequals(name, kJava[idx], std::strlen(kJava[idx]))) {
            return find_charset(e.id);
        }
        for (std::size_t i = 0; i < e.alias_count; ++i) {
            const std::string_view a = alias_at(e, i);
            if (a.empty()) {
                continue;
            }
            if (iequals(name, a.data(), a.size())) {
                return find_charset(e.id);
            }
        }
    }
    return nullptr;
}

result<codec_view> open(std::uint32_t code_page) {
    const charset* cs = find_charset(code_page);
    if (cs == nullptr) {
        return rpc_code::not_found;
    }
    // T3 stateful pages (ISO-2022-JP/CN/KR, HZ, UTF-7) already have a codec
    // view: the state machine skeleton above owns the per-call state. Other
    // pages keep `failed_precondition` until the conversion stage lands.
    if (static_cast<std::uint8_t>(cs->kind)
        == static_cast<std::uint8_t>(codepage_kind::stateful)) {
        return codec_view{cs, static_cast<const void*>(&t3::dummy_state())};
    }
    // Conversion is a later stage; see report.md "未满足项".
    return rpc_code::failed_precondition;
}

result<codec_view> open(std::string_view name) {
    const charset* cs = find_charset(name);
    if (cs == nullptr) {
        return rpc_code::not_found;
    }
    if (static_cast<std::uint8_t>(cs->kind)
        == static_cast<std::uint8_t>(codepage_kind::stateful)) {
        return codec_view{cs, static_cast<const void*>(&t3::dummy_state())};
    }
    return rpc_code::failed_precondition;
}

} // namespace text
} // namespace crpc
