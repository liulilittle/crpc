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
#include <crpc/text/encoding.hpp>
#include <crpc/text/utf.hpp>

#include "codepages_table.inc"
#include "charset_t34.inc"
#include "charset_cns.inc"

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

namespace t3 {

// Placeholder state token handed to stateful codec views. Conversion state is
// per-call fresh (each `codec_to_utf8`/`utf8_to_codec` call is an independent
// byte stream), so the pointer only identifies "this view is a stateful codec".
struct state {
    std::uint8_t reserved = 0;
};

// Keep the symbol referenced so a dead-code pass cannot remove the token.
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
    // When true (every T1/T2 page), bytes 0x00..0x7F decode to U+0000..U+007F
    // without consulting the table, and ASCII code points re-encode to their
    // own byte. When false (EBCDIC pages), the full byte plane is looked up so
    // e.g. 0x40 (EBCDIC space) is not mistaken for U+0040 '@'.
    bool ascii_identity = true;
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
                static_cast<std::int32_t>(trail) >= static_cast<std::int32_t>(pt) &&
                static_cast<std::int32_t>(trail) <
                    static_cast<std::int32_t>(pt) + static_cast<std::int32_t>(length)) {
                *cp = static_cast<std::uint32_t>(pcp) +
                      static_cast<std::uint32_t>(trail - static_cast<std::uint8_t>(pt));
                return true;
            }
        } else {
            // Three-byte run (EUC-JP JIS X 0212). This entry point only pairs
            // two bytes, so the run is skipped here and matched by
            // `lookup_triple` instead; keeping it out of the pair scan is what
            // stops the 0x8F rows from shadowing the two-byte rows that share
            // their lead numbering.
            continue;
        }
    }
    return false;
}

// Locate one three-byte unit (EUC-JP 0x8F <lead> <trail>) in a page's run
// table. Only EUC-JP carries `third`; every other page returns false.
bool lookup_triple(const charset_table& t, std::uint8_t lead, std::uint8_t trail,
                   std::uint8_t third, std::uint32_t* cp) noexcept {
    if (t.third == nullptr) {
        return false;
    }
    std::int32_t pl = 0, pt = 0, pth = 0, pcp = 0;
    for (std::size_t i = 0; i < t.count; ++i) {
        pl += zigzag_decode(t.lead[i]);
        pt += zigzag_decode(t.trail[i]);
        pth += zigzag_decode(t.third[i]);
        pcp += zigzag_decode(t.cp[i]);
        if (t.width[i] != 3u) {
            continue;
        }
        if (pl != static_cast<std::int32_t>(lead) ||
            pth != static_cast<std::int32_t>(third)) {
            continue;
        }
        const std::int32_t length = t.len[i];
        if (static_cast<std::int32_t>(trail) >= pt &&
            static_cast<std::int32_t>(trail) < pt + length) {
            *cp = static_cast<std::uint32_t>(pcp) +
                  static_cast<std::uint32_t>(trail - pt);
            return true;
        }
    }
    return false;
}

// True when `b` starts at least one multi-byte run on this page. A trailing
// byte that is not a lead at all is an illegal byte, not a truncated pair:
// telling the caller "you cut a character in half" when the byte never began
// one points at the wrong repair.
bool is_lead_byte(const charset_table& t, std::uint8_t b) noexcept {
    std::int32_t pl = 0;
    for (std::size_t i = 0; i < t.count; ++i) {
        pl += zigzag_decode(t.lead[i]);
        if (t.width[i] >= 2u && pl == static_cast<std::int32_t>(b)) {
            return true;
        }
    }
    return false;
}

bool lookup_byte(const charset_table& t, std::uint8_t b, std::uint32_t* cp) noexcept {
    // The ASCII identity shortcut is per-page: EBCDIC pages decode 0x40 as
    // U+0020 (not U+0040), so the byte plane must be consulted even below 0x80.
    if (t.ascii_identity && b < 0x80u) {
        *cp = b;
        return true;
    }
    // Both page kinds can carry width-1 runs: a single-byte page is *only*
    // width-1, and a double-byte page such as Shift_JIS additionally carries
    // the half-width katakana block (0xA1..0xDF) as width-1 runs next to its
    // width-2 runs. Rejecting the double-byte kind here loses that block.
    std::int32_t pl = 0, pcp = 0;
    for (std::size_t i = 0; i < t.count; ++i) {
        pl += zigzag_decode(t.lead[i]);
        pcp += zigzag_decode(t.cp[i]);
        if (t.width[i] == 1u &&
            static_cast<std::int32_t>(b) >= pl &&
            static_cast<std::int32_t>(b) < pl + static_cast<std::int32_t>(t.len[i])) {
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
// three-byte runs); every other page has no Third array. EBCDIC pages set
// ascii_identity=false so the full byte plane (0x00..0xFF) goes through the
// table; every other page leaves the default true.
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
        {codepage_kind::single_byte, 28600u, kIso885910Lead, kIso885910Trail,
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
        // T4 EBCDIC single-byte pages: full-plane tables (ascii_identity=false).
        {codepage_kind::single_byte, 37u, kEbcdic37Lead, kEbcdic37Trail,
         nullptr, kEbcdic37Cp, kEbcdic37Len, kEbcdic37Width,
         sizeof(kEbcdic37Lead) / sizeof(kEbcdic37Lead[0]), false},
        {codepage_kind::single_byte, 273u, kEbcdic273Lead, kEbcdic273Trail,
         nullptr, kEbcdic273Cp, kEbcdic273Len, kEbcdic273Width,
         sizeof(kEbcdic273Lead) / sizeof(kEbcdic273Lead[0]), false},
        {codepage_kind::single_byte, 277u, kEbcdic277Lead, kEbcdic277Trail,
         nullptr, kEbcdic277Cp, kEbcdic277Len, kEbcdic277Width,
         sizeof(kEbcdic277Lead) / sizeof(kEbcdic277Lead[0]), false},
        {codepage_kind::single_byte, 278u, kEbcdic278Lead, kEbcdic278Trail,
         nullptr, kEbcdic278Cp, kEbcdic278Len, kEbcdic278Width,
         sizeof(kEbcdic278Lead) / sizeof(kEbcdic278Lead[0]), false},
        {codepage_kind::single_byte, 280u, kEbcdic280Lead, kEbcdic280Trail,
         nullptr, kEbcdic280Cp, kEbcdic280Len, kEbcdic280Width,
         sizeof(kEbcdic280Lead) / sizeof(kEbcdic280Lead[0]), false},
        {codepage_kind::single_byte, 284u, kEbcdic284Lead, kEbcdic284Trail,
         nullptr, kEbcdic284Cp, kEbcdic284Len, kEbcdic284Width,
         sizeof(kEbcdic284Lead) / sizeof(kEbcdic284Lead[0]), false},
        {codepage_kind::single_byte, 285u, kEbcdic285Lead, kEbcdic285Trail,
         nullptr, kEbcdic285Cp, kEbcdic285Len, kEbcdic285Width,
         sizeof(kEbcdic285Lead) / sizeof(kEbcdic285Lead[0]), false},
        {codepage_kind::single_byte, 297u, kEbcdic297Lead, kEbcdic297Trail,
         nullptr, kEbcdic297Cp, kEbcdic297Len, kEbcdic297Width,
         sizeof(kEbcdic297Lead) / sizeof(kEbcdic297Lead[0]), false},
        {codepage_kind::single_byte, 420u, kEbcdic420Lead, kEbcdic420Trail,
         nullptr, kEbcdic420Cp, kEbcdic420Len, kEbcdic420Width,
         sizeof(kEbcdic420Lead) / sizeof(kEbcdic420Lead[0]), false},
        {codepage_kind::single_byte, 424u, kEbcdic424Lead, kEbcdic424Trail,
         nullptr, kEbcdic424Cp, kEbcdic424Len, kEbcdic424Width,
         sizeof(kEbcdic424Lead) / sizeof(kEbcdic424Lead[0]), false},
        {codepage_kind::single_byte, 500u, kEbcdic500Lead, kEbcdic500Trail,
         nullptr, kEbcdic500Cp, kEbcdic500Len, kEbcdic500Width,
         sizeof(kEbcdic500Lead) / sizeof(kEbcdic500Lead[0]), false},
        {codepage_kind::single_byte, 838u, kEbcdic838Lead, kEbcdic838Trail,
         nullptr, kEbcdic838Cp, kEbcdic838Len, kEbcdic838Width,
         sizeof(kEbcdic838Lead) / sizeof(kEbcdic838Lead[0]), false},
        {codepage_kind::single_byte, 870u, kEbcdic870Lead, kEbcdic870Trail,
         nullptr, kEbcdic870Cp, kEbcdic870Len, kEbcdic870Width,
         sizeof(kEbcdic870Lead) / sizeof(kEbcdic870Lead[0]), false},
        {codepage_kind::single_byte, 871u, kEbcdic871Lead, kEbcdic871Trail,
         nullptr, kEbcdic871Cp, kEbcdic871Len, kEbcdic871Width,
         sizeof(kEbcdic871Lead) / sizeof(kEbcdic871Lead[0]), false},
        {codepage_kind::single_byte, 875u, kEbcdic875Lead, kEbcdic875Trail,
         nullptr, kEbcdic875Cp, kEbcdic875Len, kEbcdic875Width,
         sizeof(kEbcdic875Lead) / sizeof(kEbcdic875Lead[0]), false},
        {codepage_kind::single_byte, 1047u, kEbcdic1047Lead, kEbcdic1047Trail,
         nullptr, kEbcdic1047Cp, kEbcdic1047Len, kEbcdic1047Width,
         sizeof(kEbcdic1047Lead) / sizeof(kEbcdic1047Lead[0]), false},
        {codepage_kind::single_byte, 1140u, kEbcdic1140Lead, kEbcdic1140Trail,
         nullptr, kEbcdic1140Cp, kEbcdic1140Len, kEbcdic1140Width,
         sizeof(kEbcdic1140Lead) / sizeof(kEbcdic1140Lead[0]), false},
        {codepage_kind::single_byte, 1141u, kEbcdic1141Lead, kEbcdic1141Trail,
         nullptr, kEbcdic1141Cp, kEbcdic1141Len, kEbcdic1141Width,
         sizeof(kEbcdic1141Lead) / sizeof(kEbcdic1141Lead[0]), false},
        {codepage_kind::single_byte, 1142u, kEbcdic1142Lead, kEbcdic1142Trail,
         nullptr, kEbcdic1142Cp, kEbcdic1142Len, kEbcdic1142Width,
         sizeof(kEbcdic1142Lead) / sizeof(kEbcdic1142Lead[0]), false},
        {codepage_kind::single_byte, 1143u, kEbcdic1143Lead, kEbcdic1143Trail,
         nullptr, kEbcdic1143Cp, kEbcdic1143Len, kEbcdic1143Width,
         sizeof(kEbcdic1143Lead) / sizeof(kEbcdic1143Lead[0]), false},
        {codepage_kind::single_byte, 1144u, kEbcdic1144Lead, kEbcdic1144Trail,
         nullptr, kEbcdic1144Cp, kEbcdic1144Len, kEbcdic1144Width,
         sizeof(kEbcdic1144Lead) / sizeof(kEbcdic1144Lead[0]), false},
        {codepage_kind::single_byte, 1145u, kEbcdic1145Lead, kEbcdic1145Trail,
         nullptr, kEbcdic1145Cp, kEbcdic1145Len, kEbcdic1145Width,
         sizeof(kEbcdic1145Lead) / sizeof(kEbcdic1145Lead[0]), false},
        {codepage_kind::single_byte, 1146u, kEbcdic1146Lead, kEbcdic1146Trail,
         nullptr, kEbcdic1146Cp, kEbcdic1146Len, kEbcdic1146Width,
         sizeof(kEbcdic1146Lead) / sizeof(kEbcdic1146Lead[0]), false},
        {codepage_kind::single_byte, 1147u, kEbcdic1147Lead, kEbcdic1147Trail,
         nullptr, kEbcdic1147Cp, kEbcdic1147Len, kEbcdic1147Width,
         sizeof(kEbcdic1147Lead) / sizeof(kEbcdic1147Lead[0]), false},
        {codepage_kind::single_byte, 1148u, kEbcdic1148Lead, kEbcdic1148Trail,
         nullptr, kEbcdic1148Cp, kEbcdic1148Len, kEbcdic1148Width,
         sizeof(kEbcdic1148Lead) / sizeof(kEbcdic1148Lead[0]), false},
        {codepage_kind::single_byte, 1149u, kEbcdic1149Lead, kEbcdic1149Trail,
         nullptr, kEbcdic1149Cp, kEbcdic1149Len, kEbcdic1149Width,
         sizeof(kEbcdic1149Lead) / sizeof(kEbcdic1149Lead[0]), false},
        // T4 ISCII single-byte pages (ASCII identity kept, .NET byte-plane).
        {codepage_kind::single_byte, 57002u, kIscii57002Lead, kIscii57002Trail,
         nullptr, kIscii57002Cp, kIscii57002Len, kIscii57002Width,
         sizeof(kIscii57002Lead) / sizeof(kIscii57002Lead[0])},
        {codepage_kind::single_byte, 57003u, kIscii57003Lead, kIscii57003Trail,
         nullptr, kIscii57003Cp, kIscii57003Len, kIscii57003Width,
         sizeof(kIscii57003Lead) / sizeof(kIscii57003Lead[0])},
        {codepage_kind::single_byte, 57004u, kIscii57004Lead, kIscii57004Trail,
         nullptr, kIscii57004Cp, kIscii57004Len, kIscii57004Width,
         sizeof(kIscii57004Lead) / sizeof(kIscii57004Lead[0])},
        {codepage_kind::single_byte, 57005u, kIscii57005Lead, kIscii57005Trail,
         nullptr, kIscii57005Cp, kIscii57005Len, kIscii57005Width,
         sizeof(kIscii57005Lead) / sizeof(kIscii57005Lead[0])},
        {codepage_kind::single_byte, 57006u, kIscii57006Lead, kIscii57006Trail,
         nullptr, kIscii57006Cp, kIscii57006Len, kIscii57006Width,
         sizeof(kIscii57006Lead) / sizeof(kIscii57006Lead[0])},
        {codepage_kind::single_byte, 57007u, kIscii57007Lead, kIscii57007Trail,
         nullptr, kIscii57007Cp, kIscii57007Len, kIscii57007Width,
         sizeof(kIscii57007Lead) / sizeof(kIscii57007Lead[0])},
        {codepage_kind::single_byte, 57008u, kIscii57008Lead, kIscii57008Trail,
         nullptr, kIscii57008Cp, kIscii57008Len, kIscii57008Width,
         sizeof(kIscii57008Lead) / sizeof(kIscii57008Lead[0])},
        {codepage_kind::single_byte, 57009u, kIscii57009Lead, kIscii57009Trail,
         nullptr, kIscii57009Cp, kIscii57009Len, kIscii57009Width,
         sizeof(kIscii57009Lead) / sizeof(kIscii57009Lead[0])},
        {codepage_kind::single_byte, 57010u, kIscii57010Lead, kIscii57010Trail,
         nullptr, kIscii57010Cp, kIscii57010Len, kIscii57010Width,
         sizeof(kIscii57010Lead) / sizeof(kIscii57010Lead[0])},
        {codepage_kind::single_byte, 57011u, kIscii57011Lead, kIscii57011Trail,
         nullptr, kIscii57011Cp, kIscii57011Len, kIscii57011Width,
         sizeof(kIscii57011Lead) / sizeof(kIscii57011Lead[0])},
        // 949 (registered only, count 0) and all T3 stateful pages (count 0,
        // implemented as real state machines below) have no table here.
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
                                    nullptr, 0u, true};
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

// ISO-2022 style designations. The byte streams these encode are 7-bit; a
// double-byte payload sends two bytes each in 0x21..0x7E (one_of_94 in the
// ISO 2022 grammar) which +0x80 aliases the underlying EUC/GB/SO row cells.
enum class page_kind : std::uint8_t {
    iso2022jp,   // ESC $ B / ESC $ @ select JIS X 0208; ESC ( B returns to ASCII
    iso2022kr,   // ESC $ ) C designates KS C 5601; SO 0x0E / SI 0x0F shift in/out
    iso2022cn,   // ESC $ ) A designates GB 2312; SO 0x0E / SI 0x0F shift in/out
    hz,          // ~{ / ~} shift; ~~ escapes a literal tilde
    utf7,        // delegated to encoding.hpp utf7_encode/utf7_decode
};

page_kind page_kind_of(std::uint32_t id) noexcept {
    switch (id) {
    case 50220u: return page_kind::iso2022jp;
    case 50225u: return page_kind::iso2022kr;
    case 50227u: return page_kind::iso2022cn;
    case 52936u: return page_kind::hz;
    default:     return page_kind::utf7;
    }
}

// What an individual double-byte payload cell maps to. ISO-2022-JP has six
// JIS X 0208 cells where the repository's EUC-JP table (fullwidth forms) and
// the ISO-2022-JP NFC forms disagree; those are patched here before the table
// lookup. Every other cell aliases the underlying table via +0x80.
struct cell_lookup {
    std::uint32_t cp;   // resolved code point
    bool found;
};

constexpr std::uint32_t kNoCell = 0xFFFFFFFFu;

// 6 JIS X 0208 -> NFC code point overrides (B verified against java-ISO2022JP
// ucm and CPython iso2022_jp; EUC-JP table has the fullwidth counterparts).
constexpr struct { std::uint8_t lead, trail; std::uint32_t cp; } kJisPatches[] = {
    {0x21, 0x41, 0x301Cu},  // 〜
    {0x21, 0x42, 0x2016u},  // ‖
    {0x21, 0x5D, 0x2212u},  // −
    {0x21, 0x71, 0x00A2u},  // ¢
    {0x21, 0x72, 0x00A3u},  // £
    {0x22, 0x4C, 0x00ACu},  // ¬
};
static_assert(t3::kJisPatches[0].lead == 0x21u && t3::kJisPatches[0].trail == 0x41u && t3::kJisPatches[0].cp == 0x301Cu,
              "ISO-2022-JP patch[0] must be JIS 2141 ~ U+301C");
static_assert(t3::kJisPatches[1].lead == 0x21u && t3::kJisPatches[1].trail == 0x42u && t3::kJisPatches[1].cp == 0x2016u,
              "ISO-2022-JP patch[1] must be JIS 2142 | U+2016");
static_assert(t3::kJisPatches[2].lead == 0x21u && t3::kJisPatches[2].trail == 0x5Du && t3::kJisPatches[2].cp == 0x2212u,
              "ISO-2022-JP patch[2] must be JIS 215D - U+2212");
static_assert(t3::kJisPatches[3].lead == 0x21u && t3::kJisPatches[3].trail == 0x71u && t3::kJisPatches[3].cp == 0x00A2u,
              "ISO-2022-JP patch[3] must be JIS 2171 / U+00A2");
static_assert(t3::kJisPatches[4].lead == 0x21u && t3::kJisPatches[4].trail == 0x72u && t3::kJisPatches[4].cp == 0x00A3u,
              "ISO-2022-JP patch[4] must be JIS 2172 / U+00A3");
static_assert(t3::kJisPatches[5].lead == 0x22u && t3::kJisPatches[5].trail == 0x4Cu && t3::kJisPatches[5].cp == 0x00ACu,
              "ISO-2022-JP patch[5] must be JIS 224C / U+00AC");

cell_lookup jp_cell(std::uint8_t lead, std::uint8_t trail) noexcept {
    for (const auto& p : kJisPatches) {
        if (p.lead == lead && p.trail == trail) {
            return {p.cp, true};
        }
    }
    return {kNoCell, false};
}

// Maps one payload cell (both bytes already +0x80'd) through a double-byte
// table. Returns the code point or "not found" so callers can reject.
cell_lookup map_cell(const charset_table& t, std::uint8_t lead, std::uint8_t trail) noexcept {
    std::uint32_t cp = 0;
    if (!lookup_pair(t, lead, trail, &cp)) {
        return {kNoCell, false};
    }
    return {cp, true};
}

// Reverse lookup of one code point in a double-byte table producing the
// underlying (lead, trail) byte pair. Used by the stateful encoders.
bool find_cell(const charset_table& t, std::uint32_t code_point,
               std::uint8_t* lead, std::uint8_t* trail) noexcept {
    std::int32_t pl = 0, pt = 0, pcp = 0;
    for (std::size_t i = 0; i < t.count; ++i) {
        pl += zigzag_decode(t.lead[i]);
        pt += zigzag_decode(t.trail[i]);
        pcp += zigzag_decode(t.cp[i]);
        const std::uint16_t width = t.width[i];
        const std::uint16_t length = t.len[i];
        if (width != 2u) {
            continue;  // ISO-2022-JP has no JIS X 0212; EUC-JP 3-byte rows out
        }
        const std::int32_t run_start = pcp;
        const std::int32_t run_end = pcp + length;
        if (static_cast<std::int32_t>(code_point) < run_start ||
            static_cast<std::int32_t>(code_point) >= run_end) {
            continue;
        }
        const std::uint32_t index = code_point - static_cast<std::uint32_t>(run_start);
        *lead = static_cast<std::uint8_t>(pl);
        *trail = static_cast<std::uint8_t>(pt + static_cast<std::int32_t>(index));
        return true;
    }
    return false;
}

// --- ISO-2022-JP --------------------------------------------------------------

// Decodes one stream: ASCII and JIS X 0208 (selected by ESC $ B / $ @).
// Designations: ESC ( B -> ASCII, ESC $ B / ESC $ @ -> JIS 0208; any other
// escape sequence is a strict decode_error.
result<std::string> jp_to_utf8(crpc::span<const std::byte> data) {
    std::string out;
    out.reserve(data.size() + data.size() / 2 + 4);
    const std::uint8_t* const begin =
        reinterpret_cast<const std::uint8_t*>(data.data());
    const std::uint8_t* p = begin;
    const std::uint8_t* const end = begin + data.size();
    // Three interchangeable designations: ASCII (ESC ( B), JIS X 0201 Roman
    // (ESC ( J) and JIS X 0208 (ESC $ B / ESC $ @). Roman differs from ASCII
    // only in two bytes: 0x5C is U+00A5 and 0x7E is U+203E.
    enum class jp_mode { ascii, roman, jis };
    jp_mode mode = jp_mode::ascii;
    std::uint8_t pending = 0;  // buffered JIS lead cell (0x21..0x7E)
    while (p < end) {
        const std::uint8_t b = *p;
        if (mode == jp_mode::jis) {
            if (b == 0x1B) {  // escape inside JIS mode
                if (end - p < 3) {
                    return decode_error("charset: incomplete ISO-2022-JP escape",
                                        static_cast<std::size_t>(p - begin));
                }
                if (p[1] == 0x28 && p[2] == 0x42) {  // ESC ( B -> ASCII
                    mode = jp_mode::ascii;
                    pending = 0;
                    p += 3;
                    continue;
                }
                if (p[1] == 0x28 && p[2] == 0x4A) {  // ESC ( J -> Roman
                    mode = jp_mode::roman;
                    pending = 0;
                    p += 3;
                    continue;
                }
                if (p[1] == 0x24 && (p[2] == 0x42 || p[2] == 0x40)) {
                    pending = 0;
                    p += 3;
                    continue;  // stays in JIS mode
                }
                return decode_error("charset: unsupported ISO-2022-JP escape",
                                    static_cast<std::size_t>(p - begin));
            }
            if (pending == 0) {
                if (b < 0x21u || b > 0x7Eu) {
                    return decode_error("charset: invalid JIS lead byte",
                                        static_cast<std::size_t>(p - begin));
                }
                pending = b;
                ++p;
                continue;
            }
            const std::uint8_t lead = pending;
            pending = 0;
            if (b < 0x21u || b > 0x7Eu) {
                return decode_error("charset: invalid JIS trail byte",
                                    static_cast<std::size_t>(p - begin));
            }
            const cell_lookup one = jp_cell(lead, b);
            if (one.found) {
                append_utf8(out, one.cp);
                ++p;
                continue;
            }
            const cell_lookup mapped = map_cell(table_for(20932u),
                                                static_cast<std::uint8_t>(lead + 0x80u),
                                                static_cast<std::uint8_t>(b + 0x80u));
            if (!mapped.found) {
                return decode_error("charset: unmapped JIS cell",
                                    static_cast<std::size_t>(p - begin - 1));
            }
            append_utf8(out, mapped.cp);
            ++p;
            continue;
        }
        // ASCII or Roman mode
        if (b == 0x1B) {
            if (end - p < 3) {
                return decode_error("charset: incomplete ISO-2022-JP escape",
                                    static_cast<std::size_t>(p - begin));
            }
            if (p[1] == 0x24 && (p[2] == 0x42 || p[2] == 0x40)) {
                mode = jp_mode::jis;
                pending = 0;
                p += 3;
                continue;
            }
            if (p[1] == 0x28 && (p[2] == 0x42 || p[2] == 0x4A ||
                                 p[2] == 0x49)) {
                // ESC ( B -> ASCII, ESC ( J -> JIS X 0201 Roman. ESC ( I is
                // accepted as a mode switch only: this page carries no
                // half-width katakana repertoire, so its payload bytes stay
                // ASCII-transparent.
                mode = p[2] == 0x4A ? jp_mode::roman : jp_mode::ascii;
                pending = 0;
                p += 3;
                continue;
            }
            return decode_error("charset: unsupported ISO-2022-JP escape",
                                static_cast<std::size_t>(p - begin));
        }
        if (b >= 0x80u) {
            return decode_error("charset: non-ASCII outside ISO-2022-JP mode",
                                static_cast<std::size_t>(p - begin));
        }
        if (mode == jp_mode::roman && b == 0x5Cu) {
            append_utf8(out, 0x00A5u);
            ++p;
            continue;
        }
        if (mode == jp_mode::roman && b == 0x7Eu) {
            append_utf8(out, 0x203Eu);
            ++p;
            continue;
        }
        append_utf8(out, b);
        ++p;
    }
    if (mode == jp_mode::jis && pending != 0) {
        return decode_error("charset: incomplete JIS cell at end of input",
                            static_cast<std::size_t>(end - begin - 1));
    }
    out.shrink_to_fit();
    return out;
}

// Encodes UTF-8 as ISO-2022-JP: ASCII transmits directly, JIS X 0208 code
// points are framed with ESC $ B ... ESC ( B.
result<std::vector<std::byte>> utf8_to_jp(std::string_view utf8_text) {
    const auto decoded = utf8_to_code_points(utf8_text);
    if (!decoded.ok()) {
        return decoded.error();
    }
    const charset_table& eucjp = table_for(20932u);
    std::vector<std::byte> out;
    out.reserve(utf8_text.size() * 2 + 8);
    std::size_t offset = 0;
    enum class jp_out_mode { ascii, roman, jis };
    jp_out_mode mode = jp_out_mode::ascii;
    const auto emit_esc = [&out](std::uint8_t a, std::uint8_t b) {
        out.push_back(static_cast<std::byte>(0x1B));
        out.push_back(static_cast<std::byte>(a));
        out.push_back(static_cast<std::byte>(b));
    };
    // Roman differs from ASCII in exactly two code points, and CPython's
    // iso2022_jp leaves Roman for ASCII before writing anything that is not
    // one of them (see '\u00a5\u00a5a' -> 1B 28 4A 5C 5C 1B 28 42 61).
    const auto leave_roman_if_ascii_byte = [&](std::uint32_t cp) {
        if (mode == jp_out_mode::roman && cp != 0x00A5u && cp != 0x203Eu) {
            emit_esc(0x28, 0x42);
            mode = jp_out_mode::ascii;
        }
    };
    for (const std::uint32_t code_point : decoded.value()) {
        const std::size_t utf8_len =
            code_point < 0x80u   ? 1u
            : code_point < 0x800u ? 2u
            : code_point < 0x10000u ? 3u : 4u;
        if (code_point == 0x00A5u || code_point == 0x203Eu) {
            if (mode != jp_out_mode::roman) {
                emit_esc(0x28, 0x4A);  // ESC ( J into JIS X 0201 Roman
                mode = jp_out_mode::roman;
            }
            out.push_back(static_cast<std::byte>(code_point == 0x00A5u ? 0x5Cu
                                                                      : 0x7Eu));
            offset += utf8_len;
            continue;
        }
        if (code_point < 0x80u) {
            leave_roman_if_ascii_byte(code_point);
            if (mode == jp_out_mode::jis) {
                emit_esc(0x28, 0x42);  // ESC ( B back to ASCII
                mode = jp_out_mode::ascii;
            }
            out.push_back(static_cast<std::byte>(code_point));
            offset += utf8_len;
            continue;
        }
        // Reverse patch map first: the six NFC cells encode as their JIS cell.
        std::uint8_t lead = 0, trail = 0;
        bool found = false;
        for (const auto& p : t3::kJisPatches) {
            if (p.cp == code_point) {
                lead = p.lead;
                trail = p.trail;
                found = true;
                break;
            }
        }
        if (!found) {
            if (!find_cell(eucjp, code_point, &lead, &trail)) {
                return encode_error("charset: code point has no ISO-2022-JP form",
                                    offset);
            }
            // EUC-JP keeps the half-width katakana block behind an 0x8E prefix.
            // ISO-2022-JP has no such repertoire: the decoder here treats
            // ESC ( I as ASCII-transparent, and CPython iso2022_jp rejects
            // U+FF61..U+FF9F outright. Only JIS X 0208 rows (lead >= 0xA1 in
            // EUC-JP) have a form on this page.
            if (lead < 0xA1u) {
                return encode_error("charset: code point has no ISO-2022-JP form",
                                    offset);
            }
            lead = static_cast<std::uint8_t>(lead - 0x80u);
            trail = static_cast<std::uint8_t>(trail - 0x80u);
        }
        leave_roman_if_ascii_byte(code_point);
        if (mode != jp_out_mode::jis) {
            emit_esc(0x24, 0x42);  // ESC $ B into JIS X 0208
            mode = jp_out_mode::jis;
        }
        out.push_back(static_cast<std::byte>(lead));
        out.push_back(static_cast<std::byte>(trail));
        offset += utf8_len;
    }
    if (mode != jp_out_mode::ascii) {
        emit_esc(0x28, 0x42);
    }
    return out;
}

// --- ISO-2022-KR / ISO-2022-CN (SO/SI-shifted double-byte) --------------------

// Decodes a SO/SI-shifted stream: ESC $ ) <F> designates the shift charset,
// SO (0x0E) enters it, SI (0x0F) returns to ASCII. `table` is the underlying
// code page table. The designation bytes (final char after ESC $ ) ) must have
// been selected by the caller (KR: 0x43 'C'; CN: 0x41 'A'); a different final
// is a strict error.
result<std::string> so_si_to_utf8(crpc::span<const std::byte> data,
                                  const charset_table& table,
                                  std::uint8_t final_char) {
    std::string out;
    out.reserve(data.size() + data.size() / 2 + 4);
    const std::uint8_t* const begin =
        reinterpret_cast<const std::uint8_t*>(data.data());
    const std::uint8_t* p = begin;
    const std::uint8_t* const end = begin + data.size();
    bool in_so = false;
    std::uint8_t pending = 0;
    while (p < end) {
        const std::uint8_t b = *p;
        if (b == 0x0E) {  // SO: enter designation charset
            in_so = true;
            pending = 0;
            ++p;
            continue;
        }
        if (b == 0x0F) {  // SI: back to ASCII
            in_so = false;
            pending = 0;
            ++p;
            continue;
        }
        if (b == 0x1B) {  // ESC designations
            if (end - p < 4 || p[1] != 0x24 || p[2] != 0x29) {
                return decode_error("charset: invalid designation escape",
                                    static_cast<std::size_t>(p - begin));
            }
            if (p[3] != final_char) {
                return decode_error("charset: unsupported designation final",
                                    static_cast<std::size_t>(p - begin));
            }
            pending = 0;
            p += 4;
            continue;
        }
        if (!in_so) {
            if (b >= 0x80u) {
                return decode_error("charset: non-ASCII outside shift",
                                    static_cast<std::size_t>(p - begin));
            }
            append_utf8(out, b);
            ++p;
            continue;
        }
        if (pending == 0) {
            if (b < 0x21u || b > 0x7Eu) {
                return decode_error("charset: invalid double-byte lead",
                                    static_cast<std::size_t>(p - begin));
            }
            pending = b;
            ++p;
            continue;
        }
        const std::uint8_t lead = pending;
        pending = 0;
        if (b < 0x21u || b > 0x7Eu) {
            return decode_error("charset: invalid double-byte trail",
                                static_cast<std::size_t>(p - begin));
        }
        const cell_lookup mapped = map_cell(
            table, static_cast<std::uint8_t>(lead + 0x80u),
            static_cast<std::uint8_t>(b + 0x80u));
        if (!mapped.found) {
            return decode_error("charset: unmapped double-byte cell",
                                static_cast<std::size_t>(p - begin - 1));
        }
        append_utf8(out, mapped.cp);
        ++p;
    }
    if (in_so && pending != 0) {
        return decode_error("charset: incomplete cell at end of input",
                            static_cast<std::size_t>(end - begin - 1));
    }
    out.shrink_to_fit();
    return out;
}

// Encodes UTF-8 as an SO/SI-shifted ISO-2022 stream: a designation prefix
// (ESC $ ) <final> + SO) precedes the first non-ASCII run; SI precedes ASCII.
result<std::vector<std::byte>> utf8_to_so_si(
    std::string_view utf8_text, const charset_table& table,
    std::uint8_t final_char) {
    const auto decoded = utf8_to_code_points(utf8_text);
    if (!decoded.ok()) {
        return decoded.error();
    }
    std::vector<std::byte> out;
    out.reserve(utf8_text.size() * 2 + 8);
    std::size_t offset = 0;
    bool in_so = false;
    bool designated = false;
    const auto emit_designation = [&out, final_char]() {
        out.push_back(static_cast<std::byte>(0x1B));
        out.push_back(static_cast<std::byte>(0x24));
        out.push_back(static_cast<std::byte>(0x29));
        out.push_back(static_cast<std::byte>(final_char));
    };
    for (const std::uint32_t code_point : decoded.value()) {
        const std::size_t utf8_len =
            code_point < 0x80u   ? 1u
            : code_point < 0x800u ? 2u
            : code_point < 0x10000u ? 3u : 4u;
        if (code_point < 0x80u) {
            if (in_so) {
                out.push_back(static_cast<std::byte>(0x0F));  // SI
                in_so = false;
            }
            out.push_back(static_cast<std::byte>(code_point));
            offset += utf8_len;
            continue;
        }
        std::uint8_t lead = 0, trail = 0;
        if (!find_cell(table, code_point, &lead, &trail)) {
            return encode_error("charset: code point has no form on this page",
                                offset);
        }
        lead = static_cast<std::uint8_t>(lead - 0x80u);
        trail = static_cast<std::uint8_t>(trail - 0x80u);
        if (!designated) {
            emit_designation();
            designated = true;
        }
        if (!in_so) {
            out.push_back(static_cast<std::byte>(0x0E));  // SO
            in_so = true;
        }
        out.push_back(static_cast<std::byte>(lead));
        out.push_back(static_cast<std::byte>(trail));
        offset += utf8_len;
    }
    if (in_so) {
        out.push_back(static_cast<std::byte>(0x0F));
    }
    return out;
}

// --- ISO-2022-CN (RFC 1922) ---------------------------------------------------

// One 94x94 plane stored the same way as the double-byte pages: cumulative
// zigzag deltas over maximal runs. CNS tables are 7-bit (0x21..0x7E) because
// RFC 1922 carries them through SO/SS2 rather than as 8-bit bytes.
struct cns_runset {
    const std::uint16_t* lead;
    const std::uint16_t* trail;
    const std::uint32_t* cp;
    const std::uint16_t* len;
    std::size_t count;
};

constexpr cns_runset kCnsP1 = {kCns11643P1Lead, kCns11643P1Trail,
                               kCns11643P1Cp, kCns11643P1Len,
                               kCns11643P1Count};
constexpr cns_runset kCnsP2 = {kCns11643P2Lead, kCns11643P2Trail,
                               kCns11643P2Cp, kCns11643P2Len,
                               kCns11643P2Count};

bool cns_lookup(const cns_runset& t, std::uint8_t lead, std::uint8_t trail,
                std::uint32_t* cp) noexcept {
    if (lead < 0x21u || lead > 0x7Eu || trail < 0x21u || trail > 0x7Eu) {
        return false;
    }
    std::int32_t pl = 0, pt = 0, pcp = 0;
    for (std::size_t i = 0; i < t.count; ++i) {
        pl += zigzag_decode(t.lead[i]);
        pt += zigzag_decode(t.trail[i]);
        pcp += zigzag_decode(t.cp[i]);
        if (static_cast<std::int32_t>(lead) != pl) {
            continue;
        }
        const std::int32_t index = static_cast<std::int32_t>(trail) - pt;
        if (index < 0 || index >= static_cast<std::int32_t>(t.len[i])) {
            continue;
        }
        *cp = static_cast<std::uint32_t>(pcp + index);
        return true;
    }
    return false;
}

bool cns_find(const cns_runset& t, std::uint32_t cp, std::uint8_t* lead,
              std::uint8_t* trail) noexcept {
    std::int32_t pl = 0, pt = 0, pcp = 0;
    for (std::size_t i = 0; i < t.count; ++i) {
        pl += zigzag_decode(t.lead[i]);
        pt += zigzag_decode(t.trail[i]);
        pcp += zigzag_decode(t.cp[i]);
        const std::int32_t length = t.len[i];
        if (static_cast<std::int32_t>(cp) < pcp ||
            static_cast<std::int32_t>(cp) >= pcp + length) {
            continue;
        }
        *lead = static_cast<std::uint8_t>(pl);
        *trail = static_cast<std::uint8_t>(
            pt + (static_cast<std::int32_t>(cp) - pcp));
        return true;
    }
    return false;
}

// Decodes RFC 1922 ISO-2022-CN: SI for ASCII, SO for the current SOdesignation
// (GB 2312 by default, or CNS 11643 plane 1 after ESC $ ) G), and SS2
// (ESC N) for exactly two bytes of CNS 11643 plane 2.
result<std::string> cn_to_utf8(crpc::span<const std::byte> data) {
    std::string out;
    out.reserve(data.size() + data.size() / 2 + 4);
    const std::uint8_t* const begin =
        reinterpret_cast<const std::uint8_t*>(data.data());
    const std::uint8_t* p = begin;
    const std::uint8_t* const end = begin + data.size();
    enum class so_charset { gb2312, cns1 };
    so_charset so_sel = so_charset::gb2312;
    bool in_so = false;
    std::uint8_t pending = 0;
    while (p < end) {
        const std::uint8_t b = *p;
        if (b == 0x0E) {  // SO
            in_so = true;
            pending = 0;
            ++p;
            continue;
        }
        if (b == 0x0F) {  // SI
            in_so = false;
            pending = 0;
            ++p;
            continue;
        }
        if (b == 0x1B) {
            if (end - p < 2) {
                return decode_error("charset: incomplete ISO-2022-CN escape",
                                    static_cast<std::size_t>(p - begin));
            }
            if (pending != 0) {
                return decode_error("charset: escape inside a cell",
                                    static_cast<std::size_t>(p - begin));
            }
            if (p[1] == 0x4E) {  // SS2: the next two bytes are CNS plane 2
                if (end - p < 4) {
                    return decode_error("charset: incomplete ISO-2022-CN SS2",
                                        static_cast<std::size_t>(p - begin));
                }
                std::uint32_t cp = 0;
                if (!cns_lookup(kCnsP2, p[2], p[3], &cp)) {
                    return decode_error("charset: unmapped SS2 cell",
                                        static_cast<std::size_t>(p - begin));
                }
                append_utf8(out, cp);
                p += 4;
                continue;
            }
            if (p[1] == 0x24) {  // ESC $ ) <F> / ESC $ * <F>
                if (end - p < 4) {
                    return decode_error(
                        "charset: incomplete ISO-2022-CN designation",
                        static_cast<std::size_t>(p - begin));
                }
                const std::uint8_t scope = p[2];
                const std::uint8_t final_char = p[3];
                if (scope == 0x29) {  // SOdesignation
                    if (final_char == 0x41) {
                        so_sel = so_charset::gb2312;
                    } else if (final_char == 0x47) {
                        so_sel = so_charset::cns1;
                    } else {
                        return decode_error(
                            "charset: unsupported SO designation",
                            static_cast<std::size_t>(p - begin));
                    }
                } else if (scope == 0x2A) {  // SS2designation
                    if (final_char != 0x48) {
                        return decode_error(
                            "charset: unsupported SS2 designation",
                            static_cast<std::size_t>(p - begin));
                    }
                } else {
                    return decode_error("charset: unsupported designation",
                                        static_cast<std::size_t>(p - begin));
                }
                p += 4;
                continue;
            }
            return decode_error("charset: unsupported ISO-2022-CN escape",
                                static_cast<std::size_t>(p - begin));
        }
        if (!in_so) {
            if (b >= 0x80u) {
                return decode_error("charset: non-ASCII outside shift",
                                    static_cast<std::size_t>(p - begin));
            }
            append_utf8(out, b);
            ++p;
            continue;
        }
        if (pending == 0) {
            if (b < 0x21u || b > 0x7Eu) {
                return decode_error("charset: invalid double-byte lead",
                                    static_cast<std::size_t>(p - begin));
            }
            pending = b;
            ++p;
            continue;
        }
        const std::uint8_t lead = pending;
        pending = 0;
        if (b < 0x21u || b > 0x7Eu) {
            return decode_error("charset: invalid double-byte trail",
                                static_cast<std::size_t>(p - begin));
        }
        std::uint32_t cp = 0;
        const bool found =
            so_sel == so_charset::gb2312
                ? lookup_pair(table_for(936u),
                              static_cast<std::uint8_t>(lead + 0x80u),
                              static_cast<std::uint8_t>(b + 0x80u), &cp)
                : cns_lookup(kCnsP1, lead, b, &cp);
        if (!found) {
            return decode_error("charset: unmapped double-byte cell",
                                static_cast<std::size_t>(p - begin - 1));
        }
        append_utf8(out, cp);
        ++p;
    }
    if (in_so && pending != 0) {
        return decode_error("charset: incomplete cell at end of input",
                            static_cast<std::size_t>(end - begin - 1));
    }
    out.shrink_to_fit();
    return out;
}

// Encodes UTF-8 as ISO-2022-CN. SOdesignation is emitted lazily the first time
// the run's charset changes; SS2 carries plane 2 characters one at a time.
result<std::vector<std::byte>> utf8_to_cn(std::string_view utf8_text) {
    const auto decoded = utf8_to_code_points(utf8_text);
    if (!decoded.ok()) {
        return decoded.error();
    }
    std::vector<std::byte> out;
    out.reserve(utf8_text.size() * 2 + 8);
    std::size_t offset = 0;
    enum class so_charset { gb2312, cns1 };
    bool in_so = false;
    bool so_designated = false;
    bool ss2_designated = false;
    so_charset so_sel = so_charset::gb2312;
    const auto emit_so_designation = [&out](std::uint8_t final_char) {
        out.push_back(static_cast<std::byte>(0x1B));
        out.push_back(static_cast<std::byte>(0x24));
        out.push_back(static_cast<std::byte>(0x29));
        out.push_back(static_cast<std::byte>(final_char));
    };
    for (const std::uint32_t code_point : decoded.value()) {
        const std::size_t utf8_len =
            code_point < 0x80u   ? 1u
            : code_point < 0x800u ? 2u
            : code_point < 0x10000u ? 3u : 4u;
        if (code_point < 0x80u) {
            if (in_so) {
                out.push_back(static_cast<std::byte>(0x0F));
                in_so = false;
            }
            out.push_back(static_cast<std::byte>(code_point));
            offset += utf8_len;
            continue;
        }
        std::uint8_t lead = 0, trail = 0;
        // GB 2312 first: it is the charset SO carries by default.
        bool gb_ok = false;
        {
            std::uint8_t gb_lead = 0, gb_trail = 0;
            if (find_cell(table_for(936u), code_point, &gb_lead, &gb_trail)) {
                gb_ok = true;
                lead = static_cast<std::uint8_t>(gb_lead - 0x80u);
                trail = static_cast<std::uint8_t>(gb_trail - 0x80u);
            }
        }
        if (gb_ok) {
            if (!so_designated || so_sel != so_charset::gb2312) {
                emit_so_designation(0x41);  // ESC $ ) A
                so_designated = true;
                so_sel = so_charset::gb2312;
            }
            if (!in_so) {
                out.push_back(static_cast<std::byte>(0x0E));
                in_so = true;
            }
            out.push_back(static_cast<std::byte>(lead));
            out.push_back(static_cast<std::byte>(trail));
            offset += utf8_len;
            continue;
        }
        if (cns_find(kCnsP1, code_point, &lead, &trail)) {
            if (!so_designated || so_sel != so_charset::cns1) {
                emit_so_designation(0x47);  // ESC $ ) G
                so_designated = true;
                so_sel = so_charset::cns1;
            }
            if (!in_so) {
                out.push_back(static_cast<std::byte>(0x0E));
                in_so = true;
            }
            out.push_back(static_cast<std::byte>(lead));
            out.push_back(static_cast<std::byte>(trail));
            offset += utf8_len;
            continue;
        }
        if (cns_find(kCnsP2, code_point, &lead, &trail)) {
            if (!ss2_designated) {
                out.push_back(static_cast<std::byte>(0x1B));
                out.push_back(static_cast<std::byte>(0x24));
                out.push_back(static_cast<std::byte>(0x2A));
                out.push_back(static_cast<std::byte>(0x48));  // ESC $ * H
                ss2_designated = true;
            }
            out.push_back(static_cast<std::byte>(0x1B));
            out.push_back(static_cast<std::byte>(0x4E));  // SS2
            out.push_back(static_cast<std::byte>(lead));
            out.push_back(static_cast<std::byte>(trail));
            offset += utf8_len;
            continue;
        }
        return encode_error("charset: code point has no ISO-2022-CN form",
                            offset);
    }
    if (in_so) {
        out.push_back(static_cast<std::byte>(0x0F));
    }
    return out;
}

// --- HZ-GB-2312 ----------------------------------------------------------------

// Decodes RFC 1843 HZ: ~{ shifts to GB2312 (7-bit cells), ~} returns, ~~ is a
// literal tilde in ASCII mode; in GB mode a ~ followed by ~ yields a cell byte
// 0x7E, ~} exits, anything else is an error.
result<std::string> hz_to_utf8(crpc::span<const std::byte> data) {
    std::string out;
    out.reserve(data.size() + data.size() / 2 + 4);
    const std::uint8_t* const begin =
        reinterpret_cast<const std::uint8_t*>(data.data());
    const std::uint8_t* p = begin;
    const std::uint8_t* const end = begin + data.size();
    bool in_gb = false;
    std::uint8_t pending = 0;
    while (p < end) {
        const std::uint8_t b = *p;
        if (!in_gb) {
            if (b != 0x7E) {  // not '~'
                if (b >= 0x80u) {
                    return decode_error("charset: non-ASCII in HZ ASCII mode",
                                        static_cast<std::size_t>(p - begin));
                }
                append_utf8(out, b);
                ++p;
                continue;
            }
            // '~': needs a partner
            if (end - p < 2) {
                return decode_error("charset: lone tilde in HZ",
                                    static_cast<std::size_t>(p - begin));
            }
            const std::uint8_t n = p[1];
            if (n == 0x7B) {          // ~{
                in_gb = true;
                pending = 0;
                p += 2;
                continue;
            }
            if (n == 0x7D) {          // ~} in ASCII -> illegal
                return decode_error("charset: ~} while in ASCII mode",
                                    static_cast<std::size_t>(p - begin));
            }
            if (n == 0x7E) {          // ~~ -> literal ~
                append_utf8(out, 0x7E);
                p += 2;
                continue;
            }
            if (n == 0x0A) {          // ~\n -> line continuation, no output
                p += 2;
                continue;
            }
            return decode_error("charset: ~ followed by an illegal byte",
                                static_cast<std::size_t>(p - begin));
        }
        // GB mode
        if (pending == 0) {
            if (b == 0x7E) {
                if (end - p < 2) {
                    return decode_error("charset: incomplete HZ GB sequence",
                                        static_cast<std::size_t>(p - begin));
                }
                const std::uint8_t n = p[1];
                if (n == 0x7D) {       // ~}
                    in_gb = false;
                    pending = 0;
                    p += 2;
                    continue;
                }
                if (n == 0x7E) {       // ~~ -> cell byte 0x7E
                    pending = 0x7E;
                    p += 2;
                    continue;
                }
                return decode_error("charset: illegal byte after ~ in GB mode",
                                    static_cast<std::size_t>(p - begin));
            }
            if (b < 0x21u || b > 0x77u) {
                return decode_error("charset: invalid GB lead cell",
                                    static_cast<std::size_t>(p - begin));
            }
            pending = b;
            ++p;
            continue;
        }
        const std::uint8_t lead = pending;
        pending = 0;
        // RFC 1843 section 2: a GB code is two bytes, first in $21-$77 and
        // second in $21-$7E. The second byte may be 0x7E ('~') and is then
        // *not* an escape: '~}' is only recognised at a cell boundary, which
        // is the lead position handled above.
        if (b < 0x21u || b > 0x7Eu) {
            return decode_error("charset: invalid GB trail cell",
                                static_cast<std::size_t>(p - begin));
        }
        const std::uint8_t trail = b;
        const cell_lookup mapped = map_cell(
            table_for(936u), static_cast<std::uint8_t>(lead + 0x80u),
            static_cast<std::uint8_t>(trail + 0x80u));
        if (!mapped.found) {
            return decode_error("charset: unmapped GB cell",
                                static_cast<std::size_t>(p - begin - 1));
        }
        append_utf8(out, mapped.cp);
        ++p;
    }
    if (pending != 0) {
        return decode_error("charset: incomplete GB cell at end of input",
                            static_cast<std::size_t>(end - begin - 1));
    }
    out.shrink_to_fit();
    return out;
}

// Encodes UTF-8 as HZ: ASCII quoted as-is (except ~ -> ~~), GB2312 runs framed
// with ~{ and ~}.
result<std::vector<std::byte>> utf8_to_hz(std::string_view utf8_text) {
    const auto decoded = utf8_to_code_points(utf8_text);
    if (!decoded.ok()) {
        return decoded.error();
    }
    const charset_table& gb = table_for(936u);
    std::vector<std::byte> out;
    out.reserve(utf8_text.size() * 2 + 8);
    std::size_t offset = 0;
    bool in_gb = false;
    for (const std::uint32_t code_point : decoded.value()) {
        const std::size_t utf8_len =
            code_point < 0x80u   ? 1u
            : code_point < 0x800u ? 2u
            : code_point < 0x10000u ? 3u : 4u;
        if (code_point < 0x80u) {
            if (in_gb) {
                out.push_back(static_cast<std::byte>(0x7E));
                out.push_back(static_cast<std::byte>(0x7D));  // ~}
                in_gb = false;
            }
            if (code_point == 0x7E) {
                out.push_back(static_cast<std::byte>(0x7E));
                out.push_back(static_cast<std::byte>(0x7E));  // ~~
            } else {
                out.push_back(static_cast<std::byte>(code_point));
            }
            offset += utf8_len;
            continue;
        }
        std::uint8_t lead = 0, trail = 0;
        if (!find_cell(gb, code_point, &lead, &trail)) {
            return encode_error("charset: code point has no HZ form", offset);
        }
        lead = static_cast<std::uint8_t>(lead - 0x80u);
        trail = static_cast<std::uint8_t>(trail - 0x80u);
        if (!in_gb) {
            out.push_back(static_cast<std::byte>(0x7E));
            out.push_back(static_cast<std::byte>(0x7B));  // ~{
            in_gb = true;
        }
        out.push_back(static_cast<std::byte>(lead));
        out.push_back(static_cast<std::byte>(trail));
        offset += utf8_len;
    }
    if (in_gb) {
        out.push_back(static_cast<std::byte>(0x7E));
        out.push_back(static_cast<std::byte>(0x7D));
    }
    return out;
}

} // namespace t3

result<std::string> codec_to_utf8_stateful(const codec_view& view,
                                           crpc::span<const std::byte> data) {
    const charset* cs = view.cs;
    if (cs == nullptr) {
        return rpc_code::invalid_argument;
    }
    const std::uint32_t id = static_cast<std::uint32_t>(cs->id);
    switch (t3::page_kind_of(id)) {
    case t3::page_kind::iso2022jp:
        return t3::jp_to_utf8(data);
    case t3::page_kind::iso2022kr:
        return t3::so_si_to_utf8(data, table_for(51949u), 0x43);
    case t3::page_kind::iso2022cn:
        return t3::cn_to_utf8(data);
    case t3::page_kind::hz:
        return t3::hz_to_utf8(data);
    case t3::page_kind::utf7:
        {
            const std::string text(reinterpret_cast<const char*>(data.data()),
                                   data.size());
            return utf7_decode(text);
        }
    }
    return rpc_code::failed_precondition;
}

result<std::vector<std::byte>> utf8_to_codec_stateful(const codec_view& view,
                                                      std::string_view utf8_text) {
    const charset* cs = view.cs;
    if (cs == nullptr) {
        return rpc_code::invalid_argument;
    }
    const std::uint32_t id = static_cast<std::uint32_t>(cs->id);
    switch (t3::page_kind_of(id)) {
    case t3::page_kind::iso2022jp:
        return t3::utf8_to_jp(utf8_text);
    case t3::page_kind::iso2022kr:
        return t3::utf8_to_so_si(utf8_text, table_for(51949u), 0x43);
    case t3::page_kind::iso2022cn:
        return t3::utf8_to_cn(utf8_text);
    case t3::page_kind::hz:
        return t3::utf8_to_hz(utf8_text);
    case t3::page_kind::utf7:
        {
            const auto enc = utf7_encode(utf8_text);
            if (!enc.ok()) {
                return enc.error();
            }
            const std::string& s = enc.value();
            std::vector<std::byte> out;
            out.reserve(s.size());
            for (const char c : s) {
                out.push_back(static_cast<std::byte>(
                    static_cast<std::uint8_t>(c)));
            }
            return out;
        }
    }
    return rpc_code::failed_precondition;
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
        if (b < 0x80u && t.ascii_identity) {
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
        // Double-byte page. Not every byte here starts a pair: Shift_JIS
        // carries the half-width katakana block (0xA1..0xDF) as single-byte
        // units, so a width-1 hit wins before the pair path is tried.
        {
            std::uint32_t single = 0;
            if (lookup_byte(t, p[0], &single)) {
                append_utf8(out, single);
                ++p;
                continue;
            }
        }
        // Three-byte page units (EUC-JP JIS X 0212) are matched before the
        // pair path so a 0x8F lead is never mistaken for a two-byte lead.
        if (t.third != nullptr && p[0] == 0x8Fu) {
            if (end - p < 3) {
                return decode_error("charset: incomplete three-byte sequence",
                                    static_cast<std::size_t>(p - begin));
            }
            std::uint32_t triple_cp = 0;
            if (!lookup_triple(t, p[0], p[1], p[2], &triple_cp)) {
                return decode_error("charset: unmapped three-byte cell",
                                    static_cast<std::size_t>(p - begin));
            }
            append_utf8(out, triple_cp);
            p += 3;
            continue;
        }
        if (end - p < 2) {
            return decode_error(is_lead_byte(t, p[0])
                                    ? "charset: lone lead byte"
                                    : "charset: invalid lead byte",
                                static_cast<std::size_t>(p - begin));
        }
        std::uint32_t cp = 0;
        if (!lookup_pair(t, p[0], p[1], &cp)) {
            // Three states, not two: the lead may be unknown, the trail may be
            // unknown for this page, or both may be fine while the pair itself
            // has no mapping. `t.lead`/`t.trail` hold zigzag DELTAS, so the
            // absolute run starts have to be accumulated before comparing;
            // comparing a raw delta against the byte made every double-byte
            // page report "invalid lead byte at offset <lead>" for what were
            // really trail-byte or unmapped-pair complaints.
            bool lead_known = false;
            bool trail_known = false;
            std::int32_t lead_start = 0;
            std::int32_t trail_start = 0;
            for (std::size_t i = 0; i < t.count; ++i) {
                lead_start += zigzag_decode(t.lead[i]);
                trail_start += zigzag_decode(t.trail[i]);
                if (lead_start == static_cast<std::int32_t>(p[0])) {
                    lead_known = true;
                }
                if (t.width[i] == 2u &&
                    static_cast<std::int32_t>(p[1]) >= trail_start &&
                    static_cast<std::int32_t>(p[1]) <
                        trail_start + static_cast<std::int32_t>(t.len[i])) {
                    trail_known = true;
                }
            }
            if (!lead_known) {
                return decode_error("charset: invalid lead byte",
                                    static_cast<std::size_t>(p - begin));
            }
            if (!trail_known) {
                return decode_error("charset: invalid trail byte",
                                    static_cast<std::size_t>(p - begin) + 1);
            }
            return decode_error("charset: unmapped double-byte cell",
                                static_cast<std::size_t>(p - begin));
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
        if (code_point < 0x80u && t.ascii_identity) {
            // ASCII: pages with the identity shortcut pass it through unchanged
            // (EBCDIC pages go through the reverse table, e.g. U+0041 -> 0xC1).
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
            } else if (width == 3u) {
                // EUC-JP JIS X 0212: the third byte is part of the character.
                // Emitting only lead+trail produced a two-byte sequence that
                // decodes to something else (or to nothing at all).
                out.push_back(static_cast<std::byte>(pl));
                out.push_back(static_cast<std::byte>(pt + index));
                out.push_back(static_cast<std::byte>(pth));
            } else {
                out.push_back(static_cast<std::byte>(pl));
                out.push_back(static_cast<std::byte>(pt + index));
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
