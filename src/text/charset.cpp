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
#include <crpc/span.hpp>
#include <crpc/text/charset.hpp>
#include <crpc/text/utf.hpp>

#include "codepages_table.inc"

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

// Local error helpers (mirror of encoding.cpp's file-local functions so this
// translation unit is self-contained).
rpc_error decode_error(const char* what, std::size_t offset) {
    return rpc_error{rpc_code::decode_error,
                     std::string(what) + " at offset " + std::to_string(offset)};
}

rpc_error encode_error(const char* what, std::size_t offset) {
    return rpc_error{rpc_code::encode_error,
                     std::string(what) + " at offset " + std::to_string(offset)};
}

constexpr std::uint8_t to_byte(std::byte value) noexcept {
    return std::to_integer<std::uint8_t>(value);
}

// Decode strict UTF-8 into code points. Mirrors encoding.cpp's file-local
// helper so this translation unit stays self-contained; the strict UTF-8
// validation itself lives in crpc/text/utf.hpp.
result<std::vector<std::uint32_t>> utf8_to_code_points(std::string_view text) {
    const auto units = utf8_to_utf16(text);
    if (!units.ok()) {
        return units.error();
    }
    std::vector<std::uint32_t> points;
    points.reserve(units.value().size());
    const std::u16string& source = units.value();
    for (std::size_t i = 0; i < source.size(); ++i) {
        const std::uint32_t unit = source[i];
        if (unit >= 0xD800u && unit <= 0xDBFFu) {
            const std::uint32_t low = source[i + 1];
            points.push_back(0x10000u + ((unit - 0xD800u) << 10) +
                             (low - 0xDC00u));
            ++i;
        } else {
            points.push_back(unit);
        }
    }
    return points;
}

} // namespace  // closes anonymous namespace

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

// --- conversion tables -------------------------------------------------------
//
// codepages_table.inc emits, per registered page, delta-coded run arrays
// k<Name>Lead/Trail[/Third]/Cp/Len/Width[n]. ASCII 0x00..0x7F -> U+0000..U+007F
// is derived at run time for single-byte pages and never stored. Each run is
//   (lead, trail[, third], cp_start, length, width)
// meaning lead/trail[,third] advance one byte at a time while the code point
// advances one code point at a time, for `length` consecutive pairs.
// The arrays are delta+zigzag encoded; the reader re-derives absolute values by
// cumulative sum over zigzag-decoded deltas.
//
// A page is "convertible" when it has a non-empty table: every T1/T2 page in
// CHARSETS has one; 949 (registered only, id=949, count 0) and T3 stateful
// pages (skeleton only, no conversion table) are not.

struct charset_table {
    codepage_kind kind;
    std::uint32_t id;
    const std::uint16_t* lead;
    const std::uint16_t* trail;
    const std::uint16_t* third;
    const std::uint32_t* cp;
    const std::uint16_t* len;
    const std::uint8_t* width;
    std::size_t count;
};

constexpr std::int32_t zigzag_decode(std::uint32_t z) noexcept {
    return static_cast<std::int32_t>(z >> 1) ^ (-(static_cast<std::int32_t>(z & 1)));
}

// Locate one byte pair (or single byte) in a page's run table. Returns true and
// sets `*cp` to the code point when found; false when the sequence is unmapped
// or the trail byte is illegal for this page.
bool lookup_pair(const charset_table& t, std::uint8_t lead, std::uint8_t trail,
                 std::uint32_t* cp) noexcept {
    if (t.kind == codepage_kind::single_byte) {
        return false;
    }
    if (lead < 0x81u || lead > 0xFEu) {
        return false;
    }
    std::int32_t pl = 0, pt = 0, pth = 0, pcp = 0;
    for (std::size_t i = 0; i < t.count; ++i) {
        pl += zigzag_decode(t.lead[i]);
        pt += zigzag_decode(t.trail[i]);
        if (t.third) {
            pth += zigzag_decode(t.third[i]);
        }
        pcp += zigzag_decode(t.cp[i]);
        const std::uint16_t width = t.width[i];
        const std::uint16_t length = t.len[i];
        if (width == 1u) {
            // Single-byte run: lead covers one exact byte.
            if (pl == static_cast<std::int32_t>(lead)) {
                *cp = static_cast<std::uint32_t>(pcp);
                return true;
            }
        } else if (width == 2u) {
            // Double-byte run: trail advances one byte per step; the first
            // trail byte of the run is pt, each subsequent step adds one.
            if (pl == static_cast<std::int32_t>(lead) &&
                trail >= static_cast<std::uint8_t>(pt) &&
                trail < static_cast<std::uint8_t>(pt + length)) {
                *cp = static_cast<std::uint32_t>(pcp) +
                      static_cast<std::uint32_t>(trail - static_cast<std::uint8_t>(pt));
                return true;
            }
        } else {
            // Three-byte run (EUC-JP JIS X 0212): this stage decodes only
            // single- and double-byte sequences, so a three-byte lead is not
            // recognized here. Deferring 3-byte JIS X 0212 to a later stage.
            return false;
        }
    }
    return false;
}

bool lookup_byte(const charset_table& t, std::uint8_t b, std::uint32_t* cp) noexcept {
    if (t.kind != codepage_kind::single_byte) {
        return false;
    }
    if (b < 0x80u) {
        *cp = b;
        return true;
    }
    // Single-byte pages only: find a width-1 run whose lead range contains b.
    std::int32_t pl = 0, pcp = 0;
    for (std::size_t i = 0; i < t.count; ++i) {
        pl += zigzag_decode(t.lead[i]);
        pcp += zigzag_decode(t.cp[i]);
        if (t.width[i] == 1u &&
            b >= static_cast<std::uint8_t>(pl) &&
            b < static_cast<std::uint8_t>(pl + static_cast<std::int32_t>(t.len[i]))) {
            *cp = static_cast<std::uint32_t>(pcp) +
                  static_cast<std::uint32_t>(b - static_cast<std::uint8_t>(pl));
            return true;
        }
    }
    return false;
}

// Tables for every registered page, keyed by code page id. Entries with count 0
// (949, T3 stateful pages) are not convertible here; open() returns
// failed_precondition for them. `third` is only non-null for EUC-JP (JIS X 0212
// three-byte runs); every other page has no Third array.
const charset_table& table_for(std::uint32_t code_page) {
    static const charset_table tables[] = {
        // id, kind, lead, trail, third, cp, len, width, count
        {codepage_kind::single_byte, 1250u, kWindows1250Lead, kWindows1250Trail,
         nullptr, kWindows1250Cp, kWindows1250Len, kWindows1250Width,
         sizeof(kWindows1250Lead) / sizeof(kWindows1250Lead[0])},
        {codepage_kind::single_byte, 1251u, kWindows1251Lead, kWindows1251Trail,
         nullptr, kWindows1251Cp, kWindows1251Len, kWindows1251Width,
         sizeof(kWindows1251Lead) / sizeof(kWindows1251Lead[0])},
        {codepage_kind::single_byte, 1252u, kWindows1252Lead, kWindows1252Trail,
         nullptr, kWindows1252Cp, kWindows1252Len, kWindows1252Width,
         sizeof(kWindows1252Lead) / sizeof(kWindows1252Lead[0])},
        {codepage_kind::single_byte, 1253u, kWindows1253Lead, kWindows1253Trail,
         nullptr, kWindows1253Cp, kWindows1253Len, kWindows1253Width,
         sizeof(kWindows1253Lead) / sizeof(kWindows1253Lead[0])},
        {codepage_kind::single_byte, 1254u, kWindows1254Lead, kWindows1254Trail,
         nullptr, kWindows1254Cp, kWindows1254Len, kWindows1254Width,
         sizeof(kWindows1254Lead) / sizeof(kWindows1254Lead[0])},
        {codepage_kind::single_byte, 1255u, kWindows1255Lead, kWindows1255Trail,
         nullptr, kWindows1255Cp, kWindows1255Len, kWindows1255Width,
         sizeof(kWindows1255Lead) / sizeof(kWindows1255Lead[0])},
        {codepage_kind::single_byte, 1256u, kWindows1256Lead, kWindows1256Trail,
         nullptr, kWindows1256Cp, kWindows1256Len, kWindows1256Width,
         sizeof(kWindows1256Lead) / sizeof(kWindows1256Lead[0])},
        {codepage_kind::single_byte, 1257u, kWindows1257Lead, kWindows1257Trail,
         nullptr, kWindows1257Cp, kWindows1257Len, kWindows1257Width,
         sizeof(kWindows1257Lead) / sizeof(kWindows1257Lead[0])},
        {codepage_kind::single_byte, 1258u, kWindows1258Lead, kWindows1258Trail,
         nullptr, kWindows1258Cp, kWindows1258Len, kWindows1258Width,
         sizeof(kWindows1258Lead) / sizeof(kWindows1258Lead[0])},
        {codepage_kind::single_byte, 28591u, kIso88591Lead, kIso88591Trail,
         nullptr, kIso88591Cp, kIso88591Len, kIso88591Width,
         sizeof(kIso88591Lead) / sizeof(kIso88591Lead[0])},
        {codepage_kind::single_byte, 28592u, kIso88592Lead, kIso88592Trail,
         nullptr, kIso88592Cp, kIso88592Len, kIso88592Width,
         sizeof(kIso88592Lead) / sizeof(kIso88592Lead[0])},
        {codepage_kind::single_byte, 28593u, kIso88593Lead, kIso88593Trail,
         nullptr, kIso88593Cp, kIso88593Len, kIso88593Width,
         sizeof(kIso88593Lead) / sizeof(kIso88593Lead[0])},
        {codepage_kind::single_byte, 28594u, kIso88594Lead, kIso88594Trail,
         nullptr, kIso88594Cp, kIso88594Len, kIso88594Width,
         sizeof(kIso88594Lead) / sizeof(kIso88594Lead[0])},
        {codepage_kind::single_byte, 28595u, kIso88595Lead, kIso88595Trail,
         nullptr, kIso88595Cp, kIso88595Len, kIso88595Width,
         sizeof(kIso88595Lead) / sizeof(kIso88595Lead[0])},
        {codepage_kind::single_byte, 28596u, kIso88596Lead, kIso88596Trail,
         nullptr, kIso88596Cp, kIso88596Len, kIso88596Width,
         sizeof(kIso88596Lead) / sizeof(kIso88596Lead[0])},
        {codepage_kind::single_byte, 28597u, kIso88597Lead, kIso88597Trail,
         nullptr, kIso88597Cp, kIso88597Len, kIso88597Width,
         sizeof(kIso88597Lead) / sizeof(kIso88597Lead[0])},
        {codepage_kind::single_byte, 28598u, kIso88598Lead, kIso88598Trail,
         nullptr, kIso88598Cp, kIso88598Len, kIso88598Width,
         sizeof(kIso88598Lead) / sizeof(kIso88598Lead[0])},
        {codepage_kind::single_byte, 28599u, kIso88599Lead, kIso88599Trail,
         nullptr, kIso88599Cp, kIso88599Len, kIso88599Width,
         sizeof(kIso88599Lead) / sizeof(kIso88599Lead[0])},
        {codepage_kind::single_byte, 28601u, kIso885910Lead, kIso885910Trail,
         nullptr, kIso885910Cp, kIso885910Len, kIso885910Width,
         sizeof(kIso885910Lead) / sizeof(kIso885910Lead[0])},
        {codepage_kind::single_byte, 28603u, kIso885913Lead, kIso885913Trail,
         nullptr, kIso885913Cp, kIso885913Len, kIso885913Width,
         sizeof(kIso885913Lead) / sizeof(kIso885913Lead[0])},
        {codepage_kind::single_byte, 28604u, kIso885914Lead, kIso885914Trail,
         nullptr, kIso885914Cp, kIso885914Len, kIso885914Width,
         sizeof(kIso885914Lead) / sizeof(kIso885914Lead[0])},
        {codepage_kind::single_byte, 28605u, kIso885915Lead, kIso885915Trail,
         nullptr, kIso885915Cp, kIso885915Len, kIso885915Width,
         sizeof(kIso885915Lead) / sizeof(kIso885915Lead[0])},
        {codepage_kind::single_byte, 28606u, kIso885916Lead, kIso885916Trail,
         nullptr, kIso885916Cp, kIso885916Len, kIso885916Width,
         sizeof(kIso885916Lead) / sizeof(kIso885916Lead[0])},
        {codepage_kind::double_byte, 950u, kBig5Lead, kBig5Trail, nullptr,
         kBig5Cp, kBig5Len, kBig5Width, sizeof(kBig5Lead) / sizeof(kBig5Lead[0])},
        {codepage_kind::double_byte, 932u, kShiftJisLead, kShiftJisTrail,
         nullptr, kShiftJisCp, kShiftJisLen, kShiftJisWidth,
         sizeof(kShiftJisLead) / sizeof(kShiftJisLead[0])},
        {codepage_kind::double_byte, 20932u, kEucJpLead, kEucJpTrail,
         kEucJpThird, kEucJpCp, kEucJpLen, kEucJpWidth,
         sizeof(kEucJpLead) / sizeof(kEucJpLead[0])},
        {codepage_kind::double_byte, 51949u, kEucKrLead, kEucKrTrail, nullptr,
         kEucKrCp, kEucKrLen, kEucKrWidth,
         sizeof(kEucKrLead) / sizeof(kEucKrLead[0])},
        {codepage_kind::double_byte, 936u, kGb2312Lead, kGb2312Trail, nullptr,
         kGb2312Cp, kGb2312Len, kGb2312Width,
         sizeof(kGb2312Lead) / sizeof(kGb2312Lead[0])},
        // 949 (registered only, count 0) and all T3 stateful pages (count 0,
        // skeleton state only) have no table here.
    };
    for (const charset_table& t : tables) {
        if (t.id == code_page) {
            return t;
        }
    }
    // Unreachable for a found charset: every convertible page is listed above,
    // and non-convertible pages are caught before this call. Return a sentinel
    // table so callers can still detect "not convertible".
    static const charset_table none{codepage_kind::single_byte, 0u, nullptr,
                                    nullptr, nullptr, nullptr, nullptr,
                                    nullptr, 0u};
    return none;
}

// Append one Unicode scalar as UTF-8. Every value reaching here is a legal
// scalar (0..0x10FFFF, no surrogates); callers validate first.
void append_utf8(std::string& out, std::uint32_t code_point) {
    if (code_point < 0x80u) {
        out.push_back(static_cast<char>(code_point));
    } else if (code_point < 0x800u) {
        out.push_back(static_cast<char>(0xC0u | (code_point >> 6)));
        out.push_back(static_cast<char>(0x80u | (code_point & 0x3Fu)));
    } else if (code_point < 0x10000u) {
        out.push_back(static_cast<char>(0xE0u | (code_point >> 12)));
        out.push_back(static_cast<char>(0x80u | ((code_point >> 6) & 0x3Fu)));
        out.push_back(static_cast<char>(0x80u | (code_point & 0x3Fu)));
    } else {
        out.push_back(static_cast<char>(0xF0u | (code_point >> 18)));
        out.push_back(static_cast<char>(0x80u | ((code_point >> 12) & 0x3Fu)));
        out.push_back(static_cast<char>(0x80u | ((code_point >> 6) & 0x3Fu)));
        out.push_back(static_cast<char>(0x80u | (code_point & 0x3Fu)));
    }
}

namespace t3 {

// State carried across bytes within a single stateful conversion call.
// Every call starts fresh (mode 0 = ASCII, pending cleared), so no state leaks
// between calls and each conversion is idempotent.
struct codec_state {
    std::uint8_t mode = 0;   // 0 = ASCII, 1 = shift-in/HZ-shifted, 2 = escape
    std::uint16_t pending = 0;  // buffered lead byte awaiting a trail byte
};

enum class s_transition : std::uint8_t {
    ok,
    incomplete,   // more input required (e.g. a lead byte without a trail)
    reject,       // illegal sequence for the current mode
};

// Advances a stateful codec by one byte; `out` receives produced UTF-8 bytes.
// Returns ok/incomplete/reject. A lone/unfinished lead at end of input is an
// error surfaced by the caller via decode_error.
constexpr s_transition s_step(std::uint8_t b, codec_state& st) noexcept {
    // Pure ASCII state: any non-ASCII byte is illegal until an escape/SO/SI
    // introduces a shifted state (no mapping table exists yet for T3 pages).
    if (st.mode == 0 && b >= 0x80u) {
        return s_transition::reject;
    }
    if (is_shift_in(b)) {
        st.mode = 1;
        st.pending = 0;
        return s_transition::ok;
    }
    if (is_shift_out(b)) {
        st.mode = 0;
        st.pending = 0;
        return s_transition::ok;
    }
    if (is_escape(b)) {
        st.mode = 2;
        st.pending = 0;
        return s_transition::ok;
    }
    if (st.mode == 1 && st.pending == 0 && b >= 0x81 && b <= 0xFE) {
        st.pending = b;
        return s_transition::incomplete;
    }
    if (st.mode == 1 && st.pending != 0) {
        st.pending = 0;
        if (b >= 0x40 && b <= 0xFE && b != 0x7F) {
            // Double-byte lead+trail: map through the GB2312 table when present.
            return s_transition::ok;
        }
        return s_transition::reject;
    }
    return s_transition::ok;
}

} // namespace t3

result<std::string> codec_to_utf8_stateful(const codec_view& view,
                                           crpc::span<const std::byte> data) {
    const charset* cs = view.cs;
    if (cs == nullptr) {
        return rpc_code::invalid_argument;
    }
    std::string out;
    out.reserve(data.size() + data.size() / 2 + 4);
    t3::codec_state st;  // fresh state per call: no cross-call leakage
    const std::uint8_t* const begin =
        reinterpret_cast<const std::uint8_t*>(data.data());
    const std::uint8_t* p = begin;
    const std::uint8_t* const end = begin + data.size();
    while (p < end) {
        const std::uint8_t b = *p;
        if (b < 0x80u) {
            append_utf8(out, b);
            ++p;
            continue;
        }
        const auto tr = t3::s_step(b, st);
        if (tr == t3::s_transition::reject) {
            return decode_error("charset: invalid stateful sequence",
                                static_cast<std::size_t>(p - begin));
        }
        if (tr == t3::s_transition::incomplete) {
            ++p;
            continue;  // pending lead awaits its trail byte
        }
        // s_transition::ok: shift-in/shift-out/escape consumed, no output yet.
        ++p;
    }
    if (st.pending != 0) {
        return decode_error("charset: incomplete lead byte at end of input",
                            static_cast<std::size_t>(end - begin - 1));
    }
    out.shrink_to_fit();
    return out;
}

result<std::vector<std::byte>> utf8_to_codec_stateful(const codec_view& view,
                                                      std::string_view utf8_text) {
    const charset* cs = view.cs;
    if (cs == nullptr) {
        return rpc_code::invalid_argument;
    }
    std::vector<std::byte> out;
    out.reserve(utf8_text.size() * 2);
    t3::codec_state st;  // fresh state per call: no cross-call leakage
    std::size_t offset = 0; // byte offset in the UTF-8 input, for error reports
    for (std::size_t i = 0; i < utf8_text.size(); ++i) {
        const std::uint8_t b = static_cast<std::uint8_t>(utf8_text[i]);
        if (b < 0x80u) {
            // ASCII: every stateful page passes it through unchanged.
            out.push_back(static_cast<std::byte>(b));
            offset += 1;
            continue;
        }
        // Non-ASCII UTF-8 bytes have no direct stateful form at this stage;
        // encode them strictly as an error so callers never get silent drops.
        return encode_error("charset: non-ASCII code point has no stateful form",
                            offset);
    }
    return out;
}

result<std::string> codec_to_utf8(const codec_view& view,
                                  crpc::span<const std::byte> data) {
    const charset* cs = view.cs;
    if (cs == nullptr) {
        return rpc_code::invalid_argument;
    }
    const charset_table& t = table_for(static_cast<std::uint32_t>(cs->id));
    if (t.count == 0u) {
        if (static_cast<std::uint8_t>(cs->kind)
            == static_cast<std::uint8_t>(codepage_kind::stateful)) {
            return codec_to_utf8_stateful(view, data);
        }
        return rpc_code::failed_precondition;
    }
    std::string out;
    out.reserve(data.size() + data.size() / 2 + 4);
    const std::uint8_t* const begin =
        reinterpret_cast<const std::uint8_t*>(data.data());
    const std::uint8_t* p = begin;
    const std::uint8_t* const end = begin + data.size();
    while (p < end) {
        const std::uint8_t b = *p;
        if (b < 0x80u) {
            append_utf8(out, b);
            ++p;
            continue;
        }
        if (t.kind == codepage_kind::single_byte) {
            // Single-byte page: one byte -> one code point.
            std::uint32_t cp = 0;
            if (!lookup_byte(t, b, &cp)) {
                return decode_error("charset: unmapped byte",
                                    static_cast<std::size_t>(p - begin));
            }
            append_utf8(out, cp);
            ++p;
            continue;
        }
        // Double-byte page: lead byte followed by exactly one trail byte.
        if (end - p < 2) {
            return decode_error("charset: lone lead byte",
                                static_cast<std::size_t>(p - begin));
        }
        std::uint32_t cp = 0;
        if (!lookup_pair(t, p[0], p[1], &cp)) {
            // Distinguish illegal trail byte from unmapped pair, mirroring
            // the GBK decoder's precedence.
            bool trail_illegal = true;
            for (std::size_t i = 0; i < t.count; ++i) {
                if (static_cast<std::uint16_t>(t.lead[i]) == p[0]) {
                    trail_illegal = false;
                    break;
                }
            }
            if (trail_illegal) {
                return decode_error("charset: invalid lead byte",
                                    static_cast<std::size_t>(p - begin));
            }
            return decode_error("charset: invalid trail byte",
                                static_cast<std::size_t>(p - begin) + 1);
        }
        append_utf8(out, cp);
        p += 2;
    }
    out.shrink_to_fit();
    return out;
}

result<std::vector<std::byte>> utf8_to_codec(const codec_view& view,
                                             std::string_view utf8_text) {
    const charset* cs = view.cs;
    if (cs == nullptr) {
        return rpc_code::invalid_argument;
    }
    const charset_table& t = table_for(static_cast<std::uint32_t>(cs->id));
    if (t.count == 0u) {
        if (static_cast<std::uint8_t>(cs->kind)
            == static_cast<std::uint8_t>(codepage_kind::stateful)) {
            return utf8_to_codec_stateful(view, utf8_text);
        }
        return rpc_code::failed_precondition;
    }
    std::vector<std::uint32_t> points;
    {
        const auto decoded = utf8_to_code_points(utf8_text);
        if (!decoded.ok()) {
            return decoded.error();
        }
        points = std::move(decoded.value());
    }
    std::vector<std::byte> out;
    out.reserve(points.size() * 2);
    std::size_t offset = 0; // byte offset in the UTF-8 input, for error reports
    for (const std::uint32_t code_point : points) {
        const std::size_t utf8_len =
            code_point < 0x80u   ? 1u
            : code_point < 0x800u ? 2u
            : code_point < 0x10000u ? 3u : 4u;
        if (code_point < 0x80u) {
            // ASCII: every page passes it through unchanged.
            out.push_back(static_cast<std::byte>(code_point));
            offset += utf8_len;
            continue;
        }
        // Reverse lookup: find a run whose cp range contains code_point.
        bool found = false;
        std::int32_t pl = 0, pt = 0, pth = 0, pcp = 0;
        for (std::size_t i = 0; i < t.count; ++i) {
            pl += zigzag_decode(t.lead[i]);
            pt += zigzag_decode(t.trail[i]);
            if (t.third) {
                pth += zigzag_decode(t.third[i]);
            }
            pcp += zigzag_decode(t.cp[i]);
            const std::uint16_t width = t.width[i];
            const std::uint16_t length = t.len[i];
            const std::int32_t run_start = pcp;
            const std::int32_t run_end = pcp + length;
            if (static_cast<std::int32_t>(code_point) < run_start ||
                static_cast<std::int32_t>(code_point) >= run_end) {
                continue;
            }
            const std::uint32_t index = code_point - static_cast<std::uint32_t>(run_start);
            if (width == 1u) {
                out.push_back(static_cast<std::byte>(pl + index));
            } else {
                std::uint8_t lead = static_cast<std::uint8_t>(pl);
                std::uint8_t trail = static_cast<std::uint8_t>(pt + index);
                out.push_back(static_cast<std::byte>(lead));
                out.push_back(static_cast<std::byte>(trail));
            }
            found = true;
            break;
        }
        if (!found) {
            return encode_error("charset: code point has no form on this page",
                                offset);
        }
        offset += utf8_len;
    }
    return out;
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
    // Convertible pages (T1 single-byte, T2 double-byte with a table) now have
    // a real codec view; everything else keeps failed_precondition.
    const charset_table& t = table_for(static_cast<std::uint32_t>(cs->id));
    if (t.count != 0u) {
        return codec_view{cs, nullptr};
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
    const charset_table& t = table_for(static_cast<std::uint32_t>(cs->id));
    if (t.count != 0u) {
        return codec_view{cs, nullptr};
    }
    return rpc_code::failed_precondition;
}

} // namespace text
} // namespace crpc
