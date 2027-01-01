#include "mm6r/assets/font_atlas.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>

namespace mm6r::assets {

FontAtlas FontAtlas::build(const data::Font& font, Face face) {
    FontAtlas atlas;
    atlas.m_encoding = core::textEncoding();
    atlas.m_height = font.height();
    // One clear column between glyphs keeps linear filtering from bleeding.
    int x = 1;
    for (unsigned c = font.first(); c <= font.last(); ++c) {
        const auto glyph = font.glyph(static_cast<std::uint8_t>(c));
        atlas.m_glyphs[c] = {.x = x, .width = glyph.width, .before = glyph.before, .after = glyph.after};
        if (glyph.width > 0) {
            x += glyph.width + 1;
        }
    }
    atlas.m_image = core::Image(static_cast<u32>(x), static_cast<u32>(std::max(atlas.m_height, 1)));
    for (unsigned c = font.first(); c <= font.last(); ++c) {
        const auto glyph = font.glyph(static_cast<std::uint8_t>(c));
        const auto& place = atlas.m_glyphs[static_cast<std::size_t>(c)];
        for (int row = 0; row < atlas.m_height; ++row) {
            for (int column = 0; column < glyph.width; ++column) {
                const auto pixel =
                    glyph.pixels[(static_cast<std::size_t>(row) * static_cast<std::size_t>(glyph.width)) +
                                 static_cast<std::size_t>(column)];
                core::Rgba8 colour{};
                if (pixel == data::Font::kShadow) {
                    colour = {.r = 0, .g = 0, .b = 0, .a = 255};
                } else if (pixel != data::Font::kClear) {
                    colour = {.r = 255, .g = 255, .b = 255, .a = 255};
                }
                atlas.m_image.at(static_cast<u32>(place.x + column), static_cast<u32>(row)) = colour;
            }
        }
    }
    if (atlas.m_encoding == core::TextEncoding::Gbk) {
        const auto& page = chinesePage();
        atlas.m_chinese = page.faces[page.original ? static_cast<std::size_t>(face) : 0];
        for (auto& [code, glyph] : atlas.m_chinese) {
            // Compact UI lines advance by the font height minus three pixels.
            glyph.width = std::max(1, atlas.m_height - 3);
        }
    }
    return atlas;
}

const FontAtlas::Glyph& FontAtlas::glyph(std::uint16_t code) const noexcept {
    if (code < 256) {
        // Chinese editions also contain standalone Western symbols, such
        // as the copyright sign. Preserve those when they are not a pair.
        return m_glyphs[code];
    }
    const auto found = m_chinese.find(code);
    return found == m_chinese.end() ? m_glyphs['?'] : found->second;
}

float FontAtlas::width(std::string_view text, float scale) const noexcept {
    int total = 0;
    while (!text.empty()) {
        const auto& glyph = this->glyph(core::takeTextUnit(text, m_encoding));
        total += glyph.before + glyph.width + glyph.after;
    }
    return static_cast<float>(total) * scale;
}

float FontAtlas::edgeWidth(std::string_view text, float scale) const noexcept {
    if (text.empty()) {
        return 0.0f;
    }
    const auto total = width(text, scale);
    const auto& first = glyph(core::takeTextUnit(text, m_encoding));
    const Glyph* last = &first;
    while (!text.empty()) {
        last = &glyph(core::takeTextUnit(text, m_encoding));
    }
    return total - (static_cast<float>(first.before + last->after) * scale);
}

std::vector<FontAtlas::Quad> FontAtlas::layout(std::string_view text, Vec2 origin, float scale) const {
    std::vector<Quad> quads;
    quads.reserve(text.size());

    float x = origin.x;
    while (!text.empty()) {
        const auto& glyph = this->glyph(core::takeTextUnit(text, m_encoding));
        x += static_cast<float>(glyph.before) * scale;
        if (glyph.width > 0) {
            const bool chinese = glyph.y > 0;
            const auto& page = chinese ? chineseImage() : m_image;
            const float imageWidth = static_cast<float>(page.width());
            const float imageHeight = static_cast<float>(page.height());
            const int height = chinese ? glyph.width : m_height;
            const float inset = static_cast<float>(m_height - height) * scale * 0.5f;
            quads.push_back(
                {.position = {x, origin.y + inset},
                 .size = {static_cast<float>(glyph.width) * scale, static_cast<float>(height) * scale},
                 .uvMin = {static_cast<float>(glyph.x) / imageWidth,
                           static_cast<float>(glyph.y) / imageHeight},
                 .uvMax = {static_cast<float>(glyph.x + (chinese ? glyph.sourceSize : glyph.width)) /
                               imageWidth,
                           static_cast<float>(glyph.y + (chinese ? glyph.sourceSize : m_height)) /
                               imageHeight},
                 .chinese = chinese});
        }
        x += static_cast<float>(glyph.width + glyph.after) * scale;
    }
    return quads;
}

std::vector<std::string_view> FontAtlas::wrap(std::string_view text, float width, float scale) const {
    std::vector<std::string_view> lines;
    for (auto end = text.find('\n'); end != std::string_view::npos; end = text.find('\n')) {
        if (end == 0) {
            lines.emplace_back();
        } else {
            std::ranges::copy(wrap(text.substr(0, end), width, scale), std::back_inserter(lines));
        }
        text.remove_prefix(end + 1);
    }
    while (!text.empty()) {
        std::size_t end = text.size();
        if (m_encoding == core::TextEncoding::Gbk) {
            // GBK has no spaces between Chinese words. Permit a break at
            // each double-byte character, but keep ASCII words together.
            std::size_t boundary = 0;
            for (std::size_t at = 0; at < text.size();) {
                const auto size = core::textUnitSize(text.substr(at), m_encoding);
                if (size == 2 || text[at] == ' ') {
                    boundary = at;
                }
                if (boundary > 0 && this->width(text.substr(0, at + size), scale) > width) {
                    end = boundary;
                    break;
                }
                at += size;
                if (size == 2) {
                    boundary = at;
                }
            }
            lines.push_back(text.substr(0, end));
            text.remove_prefix(end);
            while (!text.empty() && text.front() == ' ') {
                text.remove_prefix(1);
            }
            continue;
        }
        if (this->width(text, scale) > width) {
            // The last space before the line runs out; a single long word stays whole.
            std::size_t fits = 0;
            for (std::size_t space = text.find(' '); space != std::string_view::npos;
                 space = text.find(' ', space + 1)) {
                if (this->width(text.substr(0, space), scale) > width) {
                    break;
                }
                fits = space;
            }
            end = fits != 0 ? fits : text.find(' ');
            if (end == std::string_view::npos) {
                end = text.size();
            }
        }
        lines.push_back(text.substr(0, end));
        text.remove_prefix(end);
        while (!text.empty() && text.front() == ' ') {
            text.remove_prefix(1);
        }
    }
    return lines;
}

} // namespace mm6r::assets
