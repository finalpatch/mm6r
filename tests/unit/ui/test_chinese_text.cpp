#include "mm6r/app/settings.h"
#include "mm6r/app/typed_text.h"
#include "mm6r/assets/font_atlas.h"
#include "mm6r/core/text_encoding.h"
#include "mm6r/data/exe_cursor.h"
#include "mm6r/game/map_source.h"
#include "mm6r/rules/ruleset.h"
#include "mm6r/ui/coloured_text.h"
#include "mm6r/ui/spell_text.h"
#include "mm6r/ui/strings.h"

#include <doctest/doctest.h>
#include <nlohmann/json.hpp>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

#include "support/data_path.h"

namespace {
struct ChineseText {
    ChineseText() { mm6r::core::setTextEncoding(mm6r::core::TextEncoding::Gbk); }
    ~ChineseText() { mm6r::core::setTextEncoding(mm6r::core::TextEncoding::Western); }
};
} // namespace

TEST_CASE("The classes' and professions' names in GLOBAL.TXT are where the rules say" *
          doctest::skip(!mm6r::test::hasData())) {
    const auto rules = mm6r::rules::loadRuleset(std::filesystem::path(MM6R_RULES_DIR), "mm6");
    REQUIRE(rules.ok());
    const auto& characters = rules.value().characters;
    REQUIRE(characters.classNamesText > 0);
    auto maps = mm6r::game::LodMapSource::open(*mm6r::test::dataPath());
    REQUIRE(maps.ok());
    const auto english = maps.value().classNames();
    REQUIRE(english.size() == 18);
    maps.value().nameClassesFromText(static_cast<std::size_t>(characters.classNamesText));
    const auto& named = maps.value().classNames();
    std::size_t same = 0;
    for (std::size_t i = 0; i < named.size(); ++i) {
        CAPTURE(i);
        const auto text = maps.value().text().at(static_cast<std::size_t>(characters.classNamesText) + i);
        REQUIRE_FALSE(text.empty());
        CHECK(named[i] == text);
        same += named[i] == english[i] ? 1 : 0;
    }
    // A Western edition's GLOBAL.TXT holds class.txt's names there but a
    // spelling or two (Archmage, Arch Mage).
    if (!mm6r::data::isChineseEdition(maps.value().text())) {
        CHECK(same + 2 >= named.size());
    }
    // Each profession's text there, and in a Western edition NPCPROF.TXT's name.
    REQUIRE(characters.professionTexts.size() > 1);
    for (std::size_t n = 1; n < characters.professionTexts.size(); ++n) {
        CAPTURE(n);
        const auto text = maps.value().text().at(static_cast<std::size_t>(characters.professionTexts[n]));
        CHECK_FALSE(text.empty());
    }
}

TEST_CASE("Chinese edition detection uses GLOBAL.TXT independently of the executable") {
    using namespace mm6r::data;
    const auto detect = [](std::string_view rows) {
        const auto table = TabTable::parse(rows, "global.txt");
        REQUIRE(table.ok());
        return isChineseEdition(NumberedText::parse(table.value()));
    };
    // Our own translation of Age matches the label at index 5 in the original.
    const ChineseText selected;
    const auto strings = mm6r::ui::Strings::load(MM6R_LANG_DIR "/zh-CN.json");
    REQUIRE(strings.ok());
    const auto age = strings.value().get("modifiers.age");
    CHECK(detect("1\tModified\n5\t" + age + "\n"));
    CHECK_FALSE(detect("3\t" + age + "\n"));
    // Neither unrelated GBK words nor a high proportion of non-ASCII bytes identify the edition.
    CHECK_FALSE(detect("1\t\xD6\xD0\xCE\xC4\r\n"));
    CHECK_FALSE(detect("1\t\xD6\xD0\xCE\xC4\xD6\xD0\n3\t\xFF\xFF\xFF\xFF\xFF\xFF\n5\t\xD6\xD0\xCE\xC4\n"));
    CHECK_FALSE(detect("1\tModified\n5\t\xD6\xD0\xCE\xC4\n"));
    CHECK_FALSE(detect("1\tAccuracy\n3\tAdventurer\n5\tAge\n"));
    CHECK_FALSE(detect("1\tPr\xE9"
                       "cision\n"));
    CHECK_FALSE(isChineseEdition(NumberedText{}));
}

TEST_CASE("The Chinese font setting round trips, written only when chosen") {
    using namespace mm6r::app;
    const auto defaults = IniFile::parse("");
    const auto read = readSettings(IniFile::parse("[mm6r]\n"), defaults, "test");
    REQUIRE(read.ok());
    CHECK(read.value().chineseFont == "auto");
    auto ini = IniFile::parse("");
    putSettings(ini, read.value());
    CHECK_FALSE(ini.get("mm6r", "ChineseFont").has_value());
    auto options = IniFile::parse("[mm6r]\n");
    for (const auto* face : {"original", "FangSong", "Microsoft YaHei"}) {
        options.set("mm6r", "ChineseFont", face);
        const auto updated = readSettings(options, defaults, "test");
        REQUIRE(updated.ok());
        CHECK(updated.value().chineseFont == face);
        auto saved = IniFile::parse("");
        putSettings(saved, updated.value());
        CHECK(saved.get("mm6r", "ChineseFont") == face);
    }
    options.set("mm6r", "ChineseFont", "N/A");
    const auto automatic = readSettings(options, defaults, "test");
    REQUIRE(automatic.ok());
    CHECK(automatic.value().chineseFont == "auto");
}

TEST_CASE("Chinese UI translates every string and preserves placeholders") {
    std::ifstream enFile(MM6R_LANG_DIR "/en.json");
    std::ifstream zhFile(MM6R_LANG_DIR "/zh-CN.json");
    const auto en = nlohmann::json::parse(enFile).flatten();
    const auto zh = nlohmann::json::parse(zhFile).flatten();
    const auto placeholders = [](const std::string& text) {
        std::string out;
        for (std::size_t at = 0; at + 1 < text.size(); ++at) {
            if (text[at] == '%') {
                out += text.substr(at, 2);
            }
        }
        return out;
    };
    for (const auto& [key, value] : en.items()) {
        // English spelling corrections match substrings of the English game data.
        if (key.starts_with("/spells/") && (key.ends_with("/from") || key.ends_with("/to"))) {
            continue;
        }
        INFO(key);
        REQUIRE(zh.contains(key));
        REQUIRE(zh[key].is_string());
        const auto& translation = zh[key].get_ref<const std::string&>();
        CHECK(translation.find_first_not_of(" \t\r\n") != std::string::npos);
        // The product name and numeric formats are shared.
        if (key != "/ui/start/title" && key != "/modifiers/skillTimes" && key != "/modifiers/range" &&
            key != "/modifiers/rangeUp") {
            CHECK(translation != value.get<std::string>());
        }
        CHECK(placeholders(value.get<std::string>()) == placeholders(translation));
    }
}

TEST_CASE("Chinese wrapping preserves bytes and colours without inserting spaces") {
    const ChineseText selected;
    using namespace mm6r::ui;
    const auto measure = [](std::string_view text) { return static_cast<float>(text.size()); };
    const auto lines =
        wrapRuns({{.text = "\xD6\xD0", .colour = 1}, {.text = "\xCE\xC4\xD6\xD0", .colour = 2}}, 4, measure);
    REQUIRE(lines.size() == 2);
    REQUIRE(lines[0].size() == 2);
    CHECK(lines[0][0].text == "\xD6\xD0");
    CHECK(lines[0][1].text == "\xCE\xC4");
    CHECK(lines[0][1].colour == 2);
    CHECK(lines[1][0].text == "\xD6\xD0");
    const auto mixed = wrapRuns({{.text = "ab \xD6\xD0\xCE\xC4 cd", .colour = 1}}, 5, measure);
    REQUIRE(mixed.size() == 2);
    CHECK(mixed[0][0].text == "ab \xD6\xD0");
    CHECK(mixed[1][0].text == "\xCE\xC4 cd");
}

TEST_CASE("Spell corrections do not replace GBK trail bytes with Western quotation marks") {
    const ChineseText selected;
    const auto strings = mm6r::ui::Strings::parse("{}", "test");
    REQUIRE(strings.ok());
    mm6r::data::Spell spell;
    spell.description = "\x81\x91\x81\x92\x81\x93\x81\x94";
    CHECK(mm6r::ui::withOwnTexts(spell, strings.value()).description == spell.description);
}

TEST_CASE("Explicit original Chinese font rejects a missing executable") {
    CHECK_FALSE(mm6r::assets::FontAtlas::selectChineseFont("original", {}).ok());
}

TEST_CASE("Chinese bitmap atlas uses the original strikes and falls back for missing glyphs" *
          doctest::skip(!mm6r::test::hasData())) {
    using mm6r::assets::FontAtlas;
    std::ifstream file(*mm6r::test::dataPath() / "mm6.exe", std::ios::binary);
    const std::vector<char> raw((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    const auto exe = std::as_bytes(std::span(raw));
    if (!mm6r::data::chineseFonts(exe)) {
        return; // Other editions do not ship the Chinese resources.
    }
    const ChineseText selected;
    REQUIRE(FontAtlas::selectChineseFont("auto", exe).ok());
    CHECK(FontAtlas::usesOriginalChinese());
    std::vector<std::byte> bytes(0x1020, std::byte{0});
    bytes[5] = std::byte{19};
    const auto font = mm6r::data::Font::parse(bytes, "synthetic");
    REQUIRE(font.ok());
    const auto& image = FontAtlas::chineseImage();
    const auto size = [&](FontAtlas::Face face, std::string_view text) {
        const auto atlas = FontAtlas::build(font.value(), face);
        const auto quads = atlas.layout(text, {0, 0}, 1);
        REQUIRE(quads.size() == 1);
        REQUIRE(quads.front().chinese);
        return (quads.front().uvMax.x - quads.front().uvMin.x) * image.width();
    };
    CHECK(size(FontAtlas::Face::Body, "\xD6\xD0") == doctest::Approx(16).epsilon(0.001));
    CHECK(size(FontAtlas::Face::Heading, "\xD6\xD0") == doctest::Approx(24).epsilon(0.001));
    CHECK(size(FontAtlas::Face::BookTitle, "\xD6\xD0") == doctest::Approx(30).epsilon(0.001));
    CHECK(size(FontAtlas::Face::BookTitle, "\xB6\xF6") == doctest::Approx(16).epsilon(0.001));
    CHECK(size(FontAtlas::Face::Body, "\xA1\xA1") == doctest::Approx(16).epsilon(0.001));
}

TEST_CASE("Chinese input respects save byte limits and translations load as GBK") {
    const ChineseText selected;
    const auto utf8 = "\xE4\xB8\xAD\xE6\x96\x87";
    CHECK(mm6r::app::withTyped("", utf8, 3) == "\xD6\xD0");
    CHECK(mm6r::app::withTyped("A", utf8, 3) == "A\xD6\xD0");
    const auto strings = mm6r::ui::Strings::load(MM6R_LANG_DIR "/zh-CN.json");
    REQUIRE(strings.ok());
    CHECK(strings.value().get("house.back") == "\xB7\xB5\xBB\xD8");
}

#ifdef _WIN32
TEST_CASE("Chinese atlas draws whole glyphs with ink and wraps at character boundaries") {
    const ChineseText selected;
    std::vector<std::byte> bytes(0x1020, std::byte{0});
    bytes[5] = std::byte{16};
    const auto font = mm6r::data::Font::parse(bytes, "synthetic");
    REQUIRE(font.ok());
    CHECK_FALSE(mm6r::assets::FontAtlas::selectChineseFont("MM6R Missing Font", {}).ok());
    REQUIRE(mm6r::assets::FontAtlas::selectChineseFont("auto", {}).ok());
    CHECK_FALSE(mm6r::assets::FontAtlas::usesOriginalChinese());
    const auto atlas = mm6r::assets::FontAtlas::build(font.value());
    const auto text = "\xD6\xD0\xCE\xC4";
    const auto advance = atlas.width("\xD6\xD0", 1);
    CHECK(advance == 13);
    CHECK(atlas.width(text, 1) == 2 * advance);
    CHECK(atlas.edgeWidth(text, 1) == 2 * advance);
    const auto quads = atlas.layout(text, {0, 0}, 1);
    REQUIRE(quads.size() == 2);
    CHECK(quads[0].size.x == advance);
    CHECK(quads[0].size.y == advance);
    CHECK(quads[0].position.y == 1.5f);
    CHECK(quads[1].position.x == advance);
    CHECK(atlas.wrap(text, advance, 1) == std::vector<std::string_view>{"\xD6\xD0", "\xCE\xC4"});
    CHECK(atlas.wrap(text, 1, 1) == std::vector<std::string_view>{"\xD6\xD0", "\xCE\xC4"});
    CHECK(quads[0].chinese);
    const auto& image = atlas.chineseImage();
    CHECK((quads[0].uvMax.x - quads[0].uvMin.x) * image.width() == doctest::Approx(32).epsilon(0.001));
    const auto x = static_cast<mm6r::u32>(quads[0].uvMin.x * image.width() + 0.5f);
    const auto y = static_cast<mm6r::u32>(quads[0].uvMin.y * image.height() + 0.5f);
    int ink = 0;
    for (mm6r::u32 row = 0; row < 32; ++row) {
        for (mm6r::u32 col = 0; col < 32; ++col) {
            if (image.at(x + col, y + row).a != 0) {
                ++ink;
            }
        }
    }
    CHECK(ink > 10);
    CHECK(ink < 800);
}
#endif
