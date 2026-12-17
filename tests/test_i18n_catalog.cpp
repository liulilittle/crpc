// CRPC -- tests for crpc/i18n message catalogs: INI loading, locale fallback,
// CLDR plural selection and placeholder interpolation.
//
// The plural expectations are transcribed from CLDR 49
// supplemental/plurals.json ("_unicodeVersion": "16.0.0"); the exact rule
// strings appear next to the checks that exercise them.
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include <crpc/i18n/catalog.hpp>

#include "test_framework.hpp"

namespace {

constexpr std::string_view kSample =
    "; a small catalog in the documented INI dialect\n"
    "\n"
    "[en]\n"
    "greeting = Hello, {name}!\n"
    "files.one = {count} file\n"
    "files.other = {count} files\n"
    "only_en = English only\n"
    "braces = {{literal}} and {{0}}\n"
    "positional = {0} + {1}\n"
    "newline = first\\nsecond\n"
    "[de]\n"
    "greeting = Hallo, {name}!\n"
    "files.one = {count} Datei\n"
    "files.other = {count} Dateien\n"
    "[zh]\n"
    "greeting = \xE4\xBD\xA0\xE5\xA5\xBD\xEF\xBC\x8C{name}\xEF\xBC\x81\n"
    "files.other = {count} \xE4\xB8\xAA\xE6\x96\x87\xE4\xBB\xB6\n"
    "[ru]\n"
    "files.one = {count} \xD1\x84\xD0\xB0\xD0\xB9\xD0\xBB\n"
    "files.few = {count} \xD1\x84\xD0\xB0\xD0\xB9\xD0\xBB\xD0\xB0\n"
    "files.many = {count} \xD1\x84\xD0\xB0\xD0\xB9\xD0\xBB\xD0\xBE\xD0\xB2\n"
    "files.other = {count} \xD1\x84\xD0\xB0\xD0\xB9\xD0\xBB\xD0\xB0\n";

crpc::i18n::message_catalog sample_catalog(
    crpc::i18n::message_catalog_options options = {}) {
    const auto loaded = crpc::i18n::message_catalog::load(kSample, "ini", options);
    if (!loaded.ok()) {
        CRPC_CHECK(false);
        return crpc::i18n::message_catalog{};
    }
    return loaded.value();
}

std::string text_of(const crpc::result<std::string>& value) {
    if (!value.ok()) {
        CRPC_CHECK(false);
        return {};
    }
    return value.value();
}

} // namespace

CRPC_TEST(catalog_loads_and_reports_its_locales) {
    const auto catalog = sample_catalog();
    CRPC_CHECK_EQ(static_cast<std::size_t>(4), catalog.locale_count());
    CRPC_CHECK_EQ(std::string("en"), std::string(catalog.locale()));
    CRPC_CHECK(catalog.has_locale("en"));
    CRPC_CHECK(catalog.has_locale("DE")); // case-insensitive
    CRPC_CHECK_FALSE(catalog.has_locale("fr"));
    CRPC_CHECK_EQ(std::string("Hello, {name}!"), text_of(catalog.get("greeting")));
}

CRPC_TEST(catalog_set_locale_requires_a_known_locale) {
    auto catalog = sample_catalog();
    CRPC_CHECK(catalog.set_locale("de"));
    CRPC_CHECK_EQ(std::string("de"), std::string(catalog.locale()));
    CRPC_CHECK_EQ(std::string("Hallo, {name}!"), text_of(catalog.get("greeting")));

    // "de-AT" has no section but its language does; the documented behaviour
    // is to accept it and to keep the canonical name of the block.
    CRPC_CHECK(catalog.set_locale("de_AT"));
    CRPC_CHECK_EQ(std::string("de"), std::string(catalog.locale()));

    CRPC_CHECK_FALSE(catalog.set_locale("xx"));
    CRPC_CHECK_EQ(std::string("de"), std::string(catalog.locale()));
}

CRPC_TEST(catalog_get_falls_back_through_language_then_default) {
    // Requested locale -> language -> default_locale (options.fallback_to_default).
    const auto catalog = sample_catalog();
    CRPC_CHECK_EQ(std::string("Hallo, {name}!"), text_of(catalog.get("greeting", "de-DE")));
    CRPC_CHECK_EQ(std::string("English only"), text_of(catalog.get("only_en", "de")));

    crpc::i18n::message_catalog_options strict;
    strict.fallback_to_default = false;
    const auto catalog_strict = sample_catalog(strict);
    const auto missing = catalog_strict.get("only_en", "de");
    CRPC_CHECK_FALSE(missing.ok());
    CRPC_CHECK_EQ(crpc::rpc_code::not_found, missing.code());

    const auto unknown_key = catalog.get("missing_key");
    CRPC_CHECK_FALSE(unknown_key.ok());
    CRPC_CHECK_EQ(crpc::rpc_code::not_found, unknown_key.code());
}

CRPC_TEST(catalog_plural_uses_cldr_cardinal_categories) {
    // CLDR 49 plurals.json:
    //   en: "one" i = 1 and v = 0; "other" otherwise
    //   zh: "other" only
    //   ru: "one" v = 0 and i % 10 = 1 and i % 100 != 11
    //       "few" v = 0 and i % 10 = 2..4 and i % 100 != 12..14
    //       "many" v = 0 and i % 10 = 0 or i % 10 = 5..9 or i % 100 = 11..14
    const auto catalog = sample_catalog();
    using crpc::i18n::plural_category;

    CRPC_CHECK_EQ(std::string("{count} file"), text_of(catalog.plural("files", 1, "en")));
    CRPC_CHECK_EQ(std::string("{count} files"), text_of(catalog.plural("files", 2, "en")));
    CRPC_CHECK_EQ(std::string("{count} files"), text_of(catalog.plural("files", 0, "en")));
    // CLDR evaluates the absolute value, so -1 is "one".
    CRPC_CHECK_EQ(std::string("{count} file"), text_of(catalog.plural("files", -1, "en")));

    CRPC_CHECK_EQ(std::string("{count} \xE4\xB8\xAA\xE6\x96\x87\xE4\xBB\xB6"),
                  text_of(catalog.plural("files", 1, "zh")));

    using crpc::i18n::plural_category_for;
    CRPC_CHECK_EQ(std::string("one"), crpc::i18n::to_string(plural_category_for("ru", 1)));
    CRPC_CHECK_EQ(std::string("few"), crpc::i18n::to_string(plural_category_for("ru", 2)));
    CRPC_CHECK_EQ(std::string("many"), crpc::i18n::to_string(plural_category_for("ru", 5)));
    CRPC_CHECK_EQ(std::string("many"), crpc::i18n::to_string(plural_category_for("ru", 11)));
    CRPC_CHECK_EQ(std::string("one"), crpc::i18n::to_string(plural_category_for("ru", 21)));
    CRPC_CHECK_EQ(std::string("few"), crpc::i18n::to_string(plural_category_for("ru", 22)));
}

CRPC_TEST(plural_category_for_follows_cldr_rules) {
    using crpc::i18n::plural_category;
    using crpc::i18n::plural_category_for;

    CRPC_CHECK_EQ(plural_category::one, plural_category_for("en", 1));
    CRPC_CHECK_EQ(plural_category::other, plural_category_for("en", 2));
    CRPC_CHECK_EQ(plural_category::other, plural_category_for("en", 0));
    CRPC_CHECK_EQ(plural_category::other, plural_category_for("zh", 1));
    // fr: "one" i = 0..1; "many" e = 0 and i != 0 and i % 1000000 = 0 and v = 0
    CRPC_CHECK_EQ(plural_category::one, plural_category_for("fr", 0));
    CRPC_CHECK_EQ(plural_category::one, plural_category_for("fr", 1));
    CRPC_CHECK_EQ(plural_category::other, plural_category_for("fr", 2));
    CRPC_CHECK_EQ(plural_category::many, plural_category_for("fr", 1000000));
    CRPC_CHECK_EQ(plural_category::many, plural_category_for("fr", 2000000));
    CRPC_CHECK_EQ(plural_category::other, plural_category_for("fr", 1234567));
    CRPC_CHECK_EQ(plural_category::one, plural_category_for("de-DE", 1));
    CRPC_CHECK_EQ(plural_category::other, plural_category_for("de-DE", 3));
    // Unknown language: CLDR has no rule, so the lossless fallback is "other".
    CRPC_CHECK_EQ(plural_category::other, plural_category_for("xx", 1));
}

CRPC_TEST(catalog_format_interpolates_named_and_positional_placeholders) {
    const auto catalog = sample_catalog();

    const std::vector<std::pair<std::string_view, std::string_view>> named = {
        {"name", "Ada"}};
    CRPC_CHECK_EQ(std::string("Hello, Ada!"), text_of(catalog.format("greeting", named)));

    // "{0}" resolves by name first, then positionally; "{1}" with no second
    // argument is an error, not a leftover placeholder.
    const std::vector<std::pair<std::string_view, std::string_view>> positional = {
        {"0", "three"}};
    CRPC_CHECK_EQ(crpc::rpc_code::invalid_argument,
                  catalog.format("positional", positional).code());

    const std::vector<std::pair<std::string_view, std::string_view>> two = {
        {"0", "one"}, {"1", "two"}};
    CRPC_CHECK_EQ(std::string("one + two"), text_of(catalog.format("positional", two)));

    // "{{" and "}}" expand to literal braces (the .NET spelling), so the
    // message renders as "{literal} and {0}".
    const std::vector<std::pair<std::string_view, std::string_view>> none = {};
    CRPC_CHECK_EQ(std::string("{literal} and {0}"),
                  text_of(catalog.format("braces", none)));

    // The escaped newline survives the round trip.
    CRPC_CHECK_EQ(std::string("first\nsecond"), text_of(catalog.get("newline")));

    // Missing arguments and broken braces are errors, not silent output.
    CRPC_CHECK_EQ(crpc::rpc_code::invalid_argument,
                  catalog.format("greeting", none).code());
    CRPC_CHECK_EQ(crpc::rpc_code::invalid_argument,
                  catalog.format("positional", positional).code());

    // Positional {1} without a second argument is an error as well.
    const std::vector<std::pair<std::string_view, std::string_view>> one = {{"0", "a"}};
    CRPC_CHECK_EQ(crpc::rpc_code::invalid_argument,
                  catalog.format("positional", one).code());
}

CRPC_TEST(catalog_format_overflowing_positional_index_is_invalid_argument) {
    // GIVEN a catalog whose messages use oversized numeric placeholders.
    // 2^64 and 2^64+1 wrap to 0 and 1 in a bare size_t accumulator.
    static constexpr std::string_view kOverflow =
        "[en]\n"
        "wrap0 = x={18446744073709551616}\n"  // 2^64   -> wraps to 0
        "wrap1 = x={18446744073709551617}\n"  // 2^64+1 -> wraps to 1
        "lead0 = x={00001}\n"                  // leading zeros, value 1
        "zero  = x={0}\n";
    const auto loaded = crpc::i18n::message_catalog::load(kOverflow, "ini");
    CRPC_REQUIRE(loaded.ok());

    using pair_t = std::pair<std::string_view, std::string_view>;
    const std::vector<pair_t> two = {{"0", "A"}, {"1", "B"}};

    // WHEN an overflowing index is formatted, THEN it is invalid_argument,
    // not a wrapped reference to an unrelated argument.
    CRPC_CHECK_EQ(crpc::rpc_code::invalid_argument,
                  loaded.value().format("wrap0", two).code());
    CRPC_CHECK_EQ(crpc::rpc_code::invalid_argument,
                  loaded.value().format("wrap1", two).code());
}

CRPC_TEST(catalog_format_leading_zero_index_is_valid) {
    // GIVEN a catalog whose message uses a leading-zero numeric placeholder.
    static constexpr std::string_view kLeading =
        "[en]\n"
        "lead0 = x={00001}\n"
        "zero  = x={0}\n";
    const auto loaded = crpc::i18n::message_catalog::load(kLeading, "ini");
    CRPC_REQUIRE(loaded.ok());

    using pair_t = std::pair<std::string_view, std::string_view>;
    const std::vector<pair_t> two = {{"0", "A"}, {"1", "B"}};

    // WHEN formatted with two arguments, THEN the leading-zero index resolves
    // to argument 1 (normal path stays GREEN) and {0} to argument 0.
    CRPC_CHECK_EQ(std::string("x=B"), loaded.value().format("lead0", two).value());
    CRPC_CHECK_EQ(std::string("x=A"), loaded.value().format("zero", two).value());
}

CRPC_TEST(catalog_load_rejects_broken_input) {
    // Unsupported format name.
    CRPC_CHECK_EQ(crpc::rpc_code::invalid_argument,
                  crpc::i18n::message_catalog::load(kSample, "json").code());

    // Entry outside any locale section.
    CRPC_CHECK_EQ(crpc::rpc_code::invalid_argument,
                  crpc::i18n::message_catalog::load("key = value\n", "ini").code());

    // Line without '='.
    CRPC_CHECK_EQ(crpc::rpc_code::invalid_argument,
                  crpc::i18n::message_catalog::load("[en]\ngreeting\n", "ini").code());

    // Duplicate key inside one locale.
    CRPC_CHECK_EQ(crpc::rpc_code::invalid_argument,
                  crpc::i18n::message_catalog::load(
                      "[en]\na = 1\na = 2\n", "ini").code());

    // Malformed header.
    CRPC_CHECK_EQ(crpc::rpc_code::invalid_argument,
                  crpc::i18n::message_catalog::load("[en\n", "ini").code());
}

CRPC_TEST(catalog_current_locale_sentinel_accepts_capital_and_lowercase_c) {
    // "C" and "c" select the current locale, not a literal [c] section. The
    // catalog has no [c] section, so a plain normalized "c" lookup would fall
    // through to the default locale (en) instead of the current one (de).
    static constexpr std::string_view kSentinel =
        "[en]\n"
        "greeting = Hello, {name}!\n"
        "only_en = English only\n"
        "[de]\n"
        "greeting = Hallo, {name}!\n"
        "notes.one = {count} Datei\n"
        "notes.other = {count} Dateien\n"
        "[fr]\n"
        "greeting = Bonjour\n";
    const auto loaded = crpc::i18n::message_catalog::load(kSentinel, "ini");
    CRPC_REQUIRE(loaded.ok());
    const auto catalog = loaded.value();
    auto mutable_catalog = catalog;
    CRPC_REQUIRE(mutable_catalog.set_locale("de"));

    CRPC_CHECK_EQ(std::string("Hallo, {name}!"),
                  text_of(mutable_catalog.get("greeting", "C")));
    CRPC_CHECK_EQ(std::string("Hallo, {name}!"),
                  text_of(mutable_catalog.get("greeting", "c")));
    CRPC_CHECK_EQ(std::string("Hallo, {name}!"),
                  text_of(mutable_catalog.get("greeting", "")));

    // "notes" exists only in de (default en has no notes.*), so these checks
    // are only satisfiable when "C"/"c" resolve to current_ (de).
    CRPC_CHECK_EQ(std::string("{count} Datei"),
                  text_of(mutable_catalog.plural("notes", 1, "C")));
    CRPC_CHECK_EQ(std::string("{count} Dateien"),
                  text_of(mutable_catalog.plural("notes", 2, "C")));
    CRPC_CHECK_EQ(std::string("{count} Datei"),
                  text_of(mutable_catalog.plural("notes", 1, "c")));
    CRPC_CHECK_EQ(std::string("{count} Dateien"),
                  text_of(mutable_catalog.plural("notes", 2, "c")));
    CRPC_CHECK_EQ(std::string("{count} Datei"),
                  text_of(mutable_catalog.plural("notes", 1, "")));

    // format delegates to get and inherits the sentinel.
    const std::vector<std::pair<std::string_view, std::string_view>> named = {
        {"name", "Ada"}};
    CRPC_CHECK_EQ(std::string("Hallo, Ada!"),
                  text_of(mutable_catalog.format("greeting", named, "C")));
    CRPC_CHECK_EQ(std::string("Hallo, Ada!"),
                  text_of(mutable_catalog.format("greeting", named, "c")));

    // An explicit locale is still honored, not replaced by current_.
    CRPC_CHECK_EQ(std::string("Bonjour"), text_of(mutable_catalog.get("greeting", "fr")));

    // Strict mode: the sentinel resolves current_ without a default fallback.
    crpc::i18n::message_catalog_options strict;
    strict.fallback_to_default = false;
    const auto strict_loaded = crpc::i18n::message_catalog::load(kSentinel, "ini", strict);
    CRPC_REQUIRE(strict_loaded.ok());
    auto strict_catalog = strict_loaded.value();
    CRPC_REQUIRE(strict_catalog.set_locale("de"));
    CRPC_CHECK_EQ(std::string("Hallo, {name}!"),
                  text_of(strict_catalog.get("greeting", "C")));
    CRPC_CHECK_EQ(std::string("Hallo, {name}!"),
                  text_of(strict_catalog.get("greeting", "c")));
    CRPC_CHECK_EQ(std::string("{count} Datei"),
                  text_of(strict_catalog.plural("notes", 1, "C")));
    const auto strict_missing = strict_catalog.get("only_en", "C");
    CRPC_CHECK_FALSE(strict_missing.ok());
    CRPC_CHECK_EQ(crpc::rpc_code::not_found, strict_missing.code());
}

CRPC_TEST(catalog_region_section_missing_key_falls_back_to_language) {
    // Requested locale -> its language -> default_locale, even when the
    // requested section exists but lacks the key.
    static constexpr std::string_view kRegional =
        "[en]\n"
        "greeting = Hello\n"
        "files.one = {count} file\n"
        "files.other = {count} files\n"
        "only_en = English only\n"
        "[fr]\n"
        "greeting = Bonjour\n"
        "files.one = {count} fichier\n"
        "files.other = {count} fichiers\n"
        "items.other = {count} articles\n"
        "[fr-CA]\n"
        "own = Qu\xC3\xA9" "b\xC3\xA9" "cois\n"
        "items.other = {count} articles canadiens\n";
    const auto loaded = crpc::i18n::message_catalog::load(kRegional, "ini");
    CRPC_REQUIRE(loaded.ok());
    const auto catalog = loaded.value();

    // fr-CA lacks greeting: fall back to its language fr.
    CRPC_CHECK_EQ(std::string("Bonjour"), text_of(catalog.get("greeting", "fr-CA")));
    // fr-CA lacks files.*: plural falls back to fr with the requested
    // category (fr: one at 0, other at 2).
    CRPC_CHECK_EQ(std::string("{count} fichier"),
                  text_of(catalog.plural("files", 0, "fr-CA")));
    CRPC_CHECK_EQ(std::string("{count} fichiers"),
                  text_of(catalog.plural("files", 2, "fr-CA")));
    // The region section's own keys still win over the language.
    CRPC_CHECK_EQ(std::string("Qu\xC3\xA9" "b\xC3\xA9" "cois"),
                  text_of(catalog.get("own", "fr-CA")));
    CRPC_CHECK_EQ(std::string("{count} articles canadiens"),
                  text_of(catalog.plural("items", 2, "fr-CA")));
    // Default locale fallback is unchanged.
    CRPC_CHECK_EQ(std::string("English only"), text_of(catalog.get("only_en", "fr-CA")));

    // Strict mode drops the default step but keeps the language step.
    crpc::i18n::message_catalog_options strict;
    strict.fallback_to_default = false;
    const auto strict_loaded = crpc::i18n::message_catalog::load(kRegional, "ini", strict);
    CRPC_REQUIRE(strict_loaded.ok());
    const auto strict_catalog = strict_loaded.value();
    CRPC_CHECK_EQ(std::string("Bonjour"),
                  text_of(strict_catalog.get("greeting", "fr-CA")));
    CRPC_CHECK_EQ(std::string("{count} fichiers"),
                  text_of(strict_catalog.plural("files", 2, "fr-CA")));

    // get names the locale tried last: fr (the language), not fr-ca.
    const auto strict_missing = strict_catalog.get("only_en", "fr-CA");
    CRPC_CHECK_FALSE(strict_missing.ok());
    CRPC_CHECK_EQ(crpc::rpc_code::not_found, strict_missing.code());
    if (!strict_missing.ok()) {
        const std::string& message = strict_missing.error().message;
        CRPC_CHECK(message.find("\"fr\"") != std::string::npos);
        CRPC_CHECK(message.find("fr-ca") == std::string::npos);
    }
    // plural keeps naming the requested locale.
    const auto strict_plural_missing = strict_catalog.plural("absent", 2, "fr-CA");
    CRPC_CHECK_FALSE(strict_plural_missing.ok());
    CRPC_CHECK_EQ(crpc::rpc_code::not_found, strict_plural_missing.code());
    if (!strict_plural_missing.ok()) {
        CRPC_CHECK(strict_plural_missing.error().message.find("\"fr-ca\"") !=
                   std::string::npos);
    }
}

CRPC_TEST(plural_category_for_matches_portuguese_portugal_case_insensitively) {
    using crpc::i18n::plural_category;
    using crpc::i18n::plural_category_for;

    // CLDR pt-PT: one i = 1 and v = 0, so 0 is other (plain pt has one at 0).
    // The lookup lower-cases the tag, so the table entry must be lower-cased
    // too for the binary search to reach it.
    CRPC_CHECK_EQ(plural_category::other, plural_category_for("pt-PT", 0));
    CRPC_CHECK_EQ(plural_category::other, plural_category_for("pt-pt", 0));
    CRPC_CHECK_EQ(plural_category::other, plural_category_for("PT-pt", 0));
    CRPC_CHECK_EQ(plural_category::other, plural_category_for("pt_PT", 0));
    CRPC_CHECK_EQ(plural_category::one, plural_category_for("pt-PT", 1));
    CRPC_CHECK_EQ(plural_category::many, plural_category_for("pt-PT", 1000000));
    // Controls unchanged: pt and pt-BR (falls back to pt), unknown -> other.
    CRPC_CHECK_EQ(plural_category::one, plural_category_for("pt", 0));
    CRPC_CHECK_EQ(plural_category::one, plural_category_for("pt-BR", 0));
    CRPC_CHECK_EQ(plural_category::other, plural_category_for("zz", 0));
    CRPC_CHECK_EQ(plural_category::other, plural_category_for("zz", 1));
}

CRPC_TEST_MAIN()