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
// 06-ui-overlay.md): the gold from the top of a letter down to its baseline.
struct GoldLook {
    std::vector<core::Rgba8> rows; // the gold's mean colour, top to bottom
    [[nodiscard]] bool empty() const noexcept { return rows.empty(); }
};

// How many bands GoldLook::rows has.
inline constexpr std::size_t kGoldRows = 16;

// The look of `letters` (CapsFont pictures: gold, its dark edge and shadow,
// the rest clear); a pixel is dark when its brightest channel is below a
// third of full. Empty with no gold among them.
[[nodiscard]] GoldLook measureGold(std::span<const core::Image* const> letters);

// Only the gradient and glyph coverage. Canvas draws the shadow.
[[nodiscard]] core::Image paintGold(const core::Image& coverage, const GoldLook& look);

// Glyph coverage without the built-in shadow. Spacing is in screen pixels.
[[nodiscard]] core::Image textCoverage(const assets::FontAtlas& font, std::string_view text, float scale,
                                       int spacing);

} // namespace mm6r::ui
