#pragma once

#include "mm6r/core/image.h"
#include "mm6r/core/text_encoding.h"
#include "mm6r/core/types.h"
#include "mm6r/data/font.h"

#include <array>
#include <span>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace mm6r::assets {

// The glyphs of a bitmap font (data::Font) side by side in one image, to
// draw text with: the letter white, the shadow black, the rest clear; a
// tint colours the letter and leaves the shadow black.
class FontAtlas {
public:
    // A glyph's place on a line and in the image (texture coordinates, 0..1).
    struct Quad {
        Vec2 position{0.0f}; // top left, pixels
        Vec2 size{0.0f};
        Vec2 uvMin{0.0f};
        Vec2 uvMax{0.0f};
        bool chinese = false;
    };

    static constexpr int kChineseSize = 32;
    static const core::Image& chineseImage();
    [[nodiscard]] static bool usesOriginalChinese() noexcept;
    // Select once before building any atlases. The executable is only read as data.
    static core::Result<void> selectChineseFont(std::string_view choice, std::span<const std::byte> exe);
    enum class Face { Body, Heading, BookTitle };
    static FontAtlas build(const data::Font& font, Face face = Face::Body);

    [[nodiscard]] const core::Image& image() const noexcept { return m_image; }
    [[nodiscard]] int height() const noexcept { return m_height; }

    // How many pixels `text` takes at `scale`.
    [[nodiscard]] float width(std::string_view text, float scale) const noexcept;
    // Its width as the exe measures it (FUN_00442dd0): less the space
    // before the first letter and after the last.
    [[nodiscard]] float edgeWidth(std::string_view text, float scale) const noexcept;

    // The quads of game-encoded `text` from `origin`, its top left, at
    // `scale`. GBK pairs use the selected Chinese font.
    [[nodiscard]] std::vector<Quad> layout(std::string_view text, Vec2 origin, float scale) const;

    // Break at spaces, between Chinese characters, and at each line break.
    // An ASCII word wider than the line stays whole.
    [[nodiscard]] std::vector<std::string_view> wrap(std::string_view text, float width, float scale) const;

private:
    struct Glyph {
        int x = 0; // in the image
        int y = 0;
        int width = 0;
        int sourceSize = kChineseSize;
        int before = 0;
        int after = 0;
    };

    core::Image m_image;
    int m_height = 0;
    std::array<Glyph, 256> m_glyphs{};
    std::unordered_map<std::uint16_t, Glyph> m_chinese;
    core::TextEncoding m_encoding = core::TextEncoding::Western;
    [[nodiscard]] const Glyph& glyph(std::uint16_t code) const noexcept;
    struct ChinesePage {
        core::Image image;
        std::array<std::unordered_map<std::uint16_t, Glyph>, 3> faces;
        bool original = false;
    };
    static core::Result<void> useOriginalChinese(std::span<const std::byte> exe);
    static ChinesePage makeChinesePage(std::string_view family);
    static ChinesePage& chinesePage();
};

} // namespace mm6r::assets
