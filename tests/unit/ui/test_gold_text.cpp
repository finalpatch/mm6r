#include "mm6r/assets/font_atlas.h"
#include "mm6r/ui/gold_text.h"

#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <ostream>
#include <vector>

using mm6r::core::Image;
using mm6r::core::Rgba8;

namespace {

void putI32(std::vector<std::byte>& out, std::size_t at, std::int32_t value) {
    for (unsigned i = 0; i < 4; ++i) {
        out[at + i] = static_cast<std::byte>((static_cast<std::uint32_t>(value) >> (8U * i)) & 0xFFU);
    }
}

// A font of 'A' alone, 2 pixels high, 1 wide after a pixel of space: ink on
// its first row, shadow on its second.
mm6r::data::Font tinyFont() {
    std::vector<std::byte> out(0x1020 + 2, std::byte{0});
    out[0] = std::byte{'A'};
    out[1] = std::byte{'A'};
    out[5] = std::byte{2};
    putI32(out, 0x20 + ('A' * 12), 1);
    putI32(out, 0x20 + ('A' * 12) + 4, 1);
    putI32(out, 0xC20 + ('A' * 4), 0);
    out[0x1020] = std::byte{255};
    out[0x1021] = std::byte{1};
    return mm6r::data::Font::parse(out, "tiny.fnt").value();
}

// A letter 3 wide and 4 high: bright gold on top, darker below, a dark
// column right of it and a dark row under it (its shadow).
Image letter() {
    Image image(4, 5);
    for (unsigned y = 0; y < 4; ++y) {
        const auto g = static_cast<std::uint8_t>(y < 2 ? 200 : 120);
        for (unsigned x = 0; x < 3; ++x) {
            image.at(x, y) = Rgba8{.r = 240, .g = g, .b = 40, .a = 255};
        }
        image.at(3, y) = Rgba8{.r = 30, .g = 20, .b = 10, .a = 255};
    }
    for (unsigned x = 0; x < 4; ++x) {
        image.at(x, 4) = Rgba8{.r = 30, .g = 20, .b = 10, .a = 255};
    }
    return image;
}

} // namespace

TEST_CASE(
    "Gold is measured from the capitals' pictures: its colour top to bottom, its dark, its shadow's side") {
    const Image one = letter();
    const std::array<const Image*, 1> letters{&one};
    const auto look = mm6r::ui::measureGold(letters);
    REQUIRE(look.rows.size() == mm6r::ui::kGoldRows);
    // Evenly from the brighter top to the darker bottom, about their means.
    CHECK(look.rows.front().g > 200);
    CHECK(look.rows.back().g < 120);
    for (std::size_t i = 1; i < look.rows.size(); ++i) {
        CHECK(look.rows[i].g <= look.rows[i - 1].g);
    }
    CHECK(look.rows.front().r == 240);
    CHECK(look.edge == Rgba8{.r = 30, .g = 20, .b = 10, .a = 255});
    CHECK(look.shadowRight);
    CHECK(look.shadowDown);
    CHECK(mm6r::ui::measureGold({}).empty());
}

TEST_CASE("Text is painted as the gold capitals: the gold by rows, its dark edge, its shadow beyond") {
    const Image one = letter();
    const std::array<const Image*, 1> letters{&one};
    const auto look = mm6r::ui::measureGold(letters);
    // Ink 2 wide and 4 high at (1, 1) of a 4 by 6 coverage.
    Image coverage(4, 6);
    for (unsigned y = 1; y < 5; ++y) {
        for (unsigned x = 1; x < 3; ++x) {
            coverage.at(x, y) = Rgba8{.r = 255, .g = 255, .b = 255, .a = 255};
        }
    }
    const auto gold = mm6r::ui::paintGold(coverage, look, 1);
    REQUIRE(gold.width() == 4 + 3);
    REQUIRE(gold.height() == 6 + 3);
    // The ink, one pixel on: its top row the top gold, its bottom the bottom.
    CHECK(gold.at(2, 2).g == look.rows.front().g);
    CHECK(gold.at(2, 5).g == look.rows[12].g);
    CHECK(gold.at(2, 2).a == 255);
    // Its edge above and left, the dark; the shadow two pixels right and down.
    CHECK(gold.at(1, 2) == look.edge);
    CHECK(gold.at(2, 1) == look.edge);
    CHECK(gold.at(5, 3) == look.edge);
    CHECK(gold.at(3, 7) == look.edge);
    // Past the shadow, clear; and no shadow to the left or up beyond the edge.
    CHECK(gold.at(6, 3).a == 0);
    CHECK(gold.at(0, 2).a == 0);
    CHECK(gold.at(2, 0).a == 0);
}

TEST_CASE("Strokes are thickened round every side, as covered as the most covered near") {
    Image coverage(5, 5);
    coverage.at(2, 2) = Rgba8{.r = 255, .g = 255, .b = 255, .a = 200};
    const auto thick = mm6r::ui::thicken(coverage, 1);
    CHECK(thick.at(1, 2).a == 200);
    CHECK(thick.at(2, 3).a == 200);
    CHECK(thick.at(1, 1).a == 0); // a corner is farther than the radius
    CHECK(thick.at(0, 2).a == 0);
    CHECK(mm6r::ui::thicken(coverage, 0).at(1, 2).a == 0);
}

TEST_CASE("Text's coverage takes the letters' ink, not their shadow") {
    const auto font = mm6r::assets::FontAtlas::build(tinyFont());
    const auto coverage = mm6r::ui::textCoverage(font, "A", 1.0f, 1);
    REQUIRE(coverage.width() == 2 + 2);
    REQUIRE(coverage.height() == 2 + 2);
    // 'A' after a pixel of space: its ink at column 1 + 1, row 1; its shadow under it left out.
    CHECK(coverage.at(2, 1).a == 255);
    CHECK(coverage.at(2, 2).a == 0);
    CHECK(coverage.at(1, 1).a == 0);
}
