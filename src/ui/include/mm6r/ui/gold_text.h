#pragma once

#include "mm6r/core/image.h"

#include <span>
#include <string_view>
#include <vector>

namespace mm6r::assets {
class FontAtlas;
}

namespace mm6r::ui {

// The look of the original's gold capitals (CapsFont), measured from their
// pictures, for text they have no letters for (the Chinese edition's words,
// 06-ui-overlay.md): the gold from the top of a letter down to its baseline,
// and the dark of its edge and shadow.
struct GoldLook {
    std::vector<core::Rgba8> rows; // the gold's mean colour, top to bottom
    core::Rgba8 edge;              // the mean of the dark round the gold
    bool shadowRight = false;      // the dark reaches farther right than left
    bool shadowDown = false;       // farther down than up
    [[nodiscard]] bool empty() const noexcept { return rows.empty(); }
};

// How many bands GoldLook::rows has.
inline constexpr std::size_t kGoldRows = 16;

// The look of `letters` (CapsFont pictures: gold, its dark edge and shadow,
// the rest clear); a pixel is dark when its brightest channel is below a
// third of full. Empty with no gold among them.
[[nodiscard]] GoldLook measureGold(std::span<const core::Image* const> letters);

// `coverage` (how much of each pixel the text covers, in alpha) painted as
// the letters: the gold by `look`'s rows from the top of the text's ink to
// its bottom, round it `edge` pixels of its dark, and its shadow as far
// again to the sides GoldLook names. The picture is larger than `coverage`
// by `edge` on the left and top and twice `edge` on the right and bottom.
[[nodiscard]] core::Image paintGold(const core::Image& coverage, const GoldLook& look, int edge);

// `coverage` with its strokes `radius` pixels thicker on every side: each
// pixel as covered as the most covered within that round it.
[[nodiscard]] core::Image thicken(const core::Image& coverage, int radius);

// How much of each pixel `text` (game-encoded) covers in `font` at `scale`,
// `pad` clear pixels round it: the letters of its own glyphs without their
// black shadow, a Chinese edition's characters from its page.
[[nodiscard]] core::Image textCoverage(const assets::FontAtlas& font, std::string_view text, float scale,
                                       int pad);

} // namespace mm6r::ui
