#include "mm6r/app/house_screen.h"
#include "mm6r/assets/asset_catalog.h"
#include "mm6r/audio/mixer.h"
#include "mm6r/render/renderer.h"

#include <doctest/doctest.h>

#include <ostream>
#include <string>
#include <vector>

#include "support/data_path.h"

using mm6r::app::boxLeftOf;
using mm6r::app::fitRect;
using mm6r::app::panelWidth;

TEST_CASE("A house's panel is always the original's width, scaled with the frame's height") {
    CHECK(panelWidth({640.0f, 480.0f}) == doctest::Approx(172.0f));
    CHECK(panelWidth({2352.0f, 1568.0f}) == doctest::Approx(172.0f * 1568.0f / 480.0f));
    CHECK(panelWidth({3000.0f, 1568.0f}) == doctest::Approx(172.0f * 1568.0f / 480.0f));
}

TEST_CASE("boxLeftOf puts a shop's box in the middle left of the panel, smaller where it does not fit") {
    // 460 x 344 of 480 rows on 2352 x 1568, the panel from 1930: 1503 wide,
    // in the middle of the 1930 left of it.
    const auto box = boxLeftOf({460.0f, 344.0f}, 480.0f, {2352.0f, 1568.0f}, 1930.0f, 0.755f);
    CHECK(box.size.x == doctest::Approx(460.0f * 1568.0f / 480.0f));
    CHECK(box.position.x == doctest::Approx((1930.0f - box.size.x) / 2.0f));
    CHECK(box.position.y + box.size.y == doctest::Approx(1568.0f * 0.755f));
    // Without a panel: in the middle of the frame.
    const auto whole = boxLeftOf({460.0f, 344.0f}, 480.0f, {2352.0f, 1568.0f}, 2352.0f, 0.755f);
    CHECK(whole.position.x == doctest::Approx((2352.0f - whole.size.x) / 2.0f));
    // A narrow frame: as wide as the room left of the panel, its proportions kept.
    const auto narrow = boxLeftOf({460.0f, 344.0f}, 480.0f, {1440.0f, 1080.0f}, 1000.0f, 0.755f);
    CHECK(narrow.size.x == doctest::Approx(1000.0f));
    CHECK(narrow.size.y == doctest::Approx(1000.0f * 344.0f / 460.0f));
    CHECK(narrow.position.x == doctest::Approx(0.0f));
    CHECK(narrow.position.y + narrow.size.y == doctest::Approx(1080.0f * 0.755f));
}

TEST_CASE("fitRect centres the complete house video without cropping or stretching") {
    const auto wide = fitRect({460, 344}, {3440, 1440});
    CHECK(wide.size.y == doctest::Approx(1440.0f));
    CHECK(wide.size.x == doctest::Approx(460.0f * 1440.0f / 344.0f));
    CHECK(wide.position.x == doctest::Approx((3440.0f - wide.size.x) / 2.0f));
    CHECK(wide.position.y == doctest::Approx(0.0f));

    const auto tall = fitRect({460, 344}, {600, 800});
    CHECK(tall.size.x == doctest::Approx(600.0f));
    CHECK(tall.size.y == doctest::Approx(344.0f * 600.0f / 460.0f));
    CHECK(tall.position.y == doctest::Approx((800.0f - tall.size.y) / 2.0f));
    CHECK(fitRect({0, 0}, {10, 10}).size.x == doctest::Approx(0.0f));
}

TEST_CASE("fitRect left of the panel: centred in the room left of it, else from the left edge under it") {
    // 1926 wide at 1440 rows; 3440 wide with the panel from 2900: room enough, centred left of it.
    const auto room = fitRect({460, 344}, {3440, 1440}, 2900.0f);
    CHECK(room.size.y == doctest::Approx(1440.0f));
    CHECK(room.position.x == doctest::Approx((2900.0f - room.size.x) / 2.0f));
    // The panel from 1500: the video wider than the room left of it, from the left edge, under the panel.
    const auto under = fitRect({460, 344}, {2560, 1440}, 1500.0f);
    CHECK(under.size.y == doctest::Approx(1440.0f));
    CHECK(under.position.x == doctest::Approx(0.0f));
    // A frame narrower than the video: across the whole width, as without a panel.
    const auto tall = fitRect({460, 344}, {600, 800}, 400.0f);
    CHECK(tall.size.x == doctest::Approx(600.0f));
    CHECK(tall.position.x == doctest::Approx(0.0f));
    CHECK(tall.position.y == doctest::Approx((800.0f - tall.size.y) / 2.0f));
}

TEST_CASE("A house's video sounds with it, round after round, and is silent once the screen goes" *
          doctest::skip(!mm6r::test::hasData())) {
    const auto catalog = mm6r::assets::AssetCatalog::open(*mm6r::test::dataPath());
    REQUIRE(catalog.ok());
    const auto renderer = mm6r::render::Renderer::createWithoutWindow({640, 480});
    REQUIRE(renderer.ok());
    const auto mixer = mm6r::audio::Mixer::open(true);
    REQUIRE(mixer != nullptr);
    const std::vector<std::string> nobody;
    // A training hall's, its swords heard (the user's account of the original).
    auto screen = mm6r::app::HouseScreen::open(catalog.value(), "Train1", nobody, mixer.get());
    REQUIRE(screen != nullptr);
    CHECK(mixer->playing() == 1);
    constexpr float kStep = 0.05f;
    bool silent = false;
    while (screen->rounds() < 3) {
        REQUIRE(screen->update(kStep).ok());
        mixer->update(kStep);
        silent = silent || mixer->playing() == 0;
    }
    CHECK_FALSE(silent);
    screen.reset();
    CHECK(mixer->playing() == 0);
}
