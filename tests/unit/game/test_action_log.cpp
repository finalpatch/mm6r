#include "mm6r/game/action_log.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <ostream>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using mm6r::game::Action;
using mm6r::game::ActionEntry;

TEST_CASE("Every action has a name of its own, found back by it") {
    std::set<std::string_view> names;
    for (const auto& info : mm6r::game::actionInfos()) {
        CHECK(&mm6r::game::actionInfo(info.action) == &info);
        CHECK(names.insert(info.name).second);
        CHECK(mm6r::game::actionNamed(info.name) == info.action);
    }
    CHECK(mm6r::game::actionInfo(Action::Buy).name == "buy");
    CHECK_FALSE(mm6r::game::actionNamed("nothing").has_value());
}

TEST_CASE("The log of the actions goes into the save's lines and back") {
    std::vector<ActionEntry> entries;
    entries.push_back({.action = Action::Buy,
                       .host = "2026-12-20 14:03:11",
                       .ticks = 1234567,
                       .map = "oute3.odm",
                       .at = {100.5f, -20.0f, 3.0f},
                       .params = {{"character", std::int64_t{1}},
                                  {"item", std::int64_t{465}},
                                  {"price", std::int64_t{120}},
                                  {"house", std::int64_t{5}}}});
    entries.push_back({.action = Action::CharacterCreated,
                       .host = "2026-12-20 14:00:00",
                       .ticks = 0,
                       .map = "oute3.odm",
                       .params = {{"character", std::int64_t{0}},
                                  {"name", std::string("Zoltan")},
                                  {"stats", std::vector<std::int64_t>{14, 7, 7, 13, 13, 13, 9}}}});
    const auto text = mm6r::game::writeActionLog(entries);
    CHECK(std::ranges::count(text, '\n') == 2); // a line each
    CHECK(mm6r::game::readActionLog(text) == entries);
    // Read on after a line not as written, or of an action not known.
    const auto mixed = "not json\n{\"action\": \"nothing\", \"ticks\": 1}\n" + text;
    CHECK(mm6r::game::readActionLog(mixed) == entries);
}

TEST_CASE("a log with every action is read back, and one from before the newest reads as it was") {
    std::vector<ActionEntry> entries;
    for (const auto& info : mm6r::game::actionInfos()) {
        ActionEntry entry{
            .action = info.action, .host = "2026-12-20 14:03:11", .ticks = 5, .map = "oute3.odm"};
        for (const auto& param : info.params) {
            entry.params.emplace_back(std::string(param), std::int64_t{1});
        }
        entries.push_back(std::move(entry));
    }
    CHECK(mm6r::game::readActionLog(mm6r::game::writeActionLog(entries)) == entries);
    const std::string old =
        R"({"action":"mix","host":"","ticks":7,"map":"d01.blv","at":[0.0,0.0,0.0],"params":{"item":3}})";
    const auto read = mm6r::game::readActionLog(old + "\n");
    REQUIRE(read.size() == 1);
    CHECK(read[0].action == Action::Mix);
}

TEST_CASE("a name in the game's own bytes (an umlaut) is written, as UTF-8") {
    const std::vector<ActionEntry> entries{{.action = Action::CharacterCreated,
                                            .host = "2026-12-20 14:00:00",
                                            .ticks = 0,
                                            .map = "oute3.odm",
                                            .params = {{"name", std::string("J\xF6rg")}}}};
    const auto text = mm6r::game::writeActionLog(entries);
    CHECK(text.find("J\xC3\xB6rg") != std::string::npos);
    // Read back and written again it stays as it is.
    CHECK(mm6r::game::writeActionLog(mm6r::game::readActionLog(text)) == text);
}

TEST_CASE("Writing an action log with a GBK character name does not throw") {
    const std::vector<ActionEntry> entries{
        {.action = Action::CharacterCreated, .params = {{"name", std::string("\xD6\xD0\xCE\xC4")}}}};
    CHECK_NOTHROW(static_cast<void>(mm6r::game::writeActionLog(entries)));
}

TEST_CASE("hostTime gives the date and the time of the computer") {
    const auto now = mm6r::game::hostTime();
    REQUIRE(now.size() == 19);
    CHECK(now[4] == '-');
    CHECK(now[10] == ' ');
    CHECK(now[13] == ':');
}
