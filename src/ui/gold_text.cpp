#include "mm6r/ui/gold_text.h"

#include "mm6r/assets/font_atlas.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace mm6r::ui {

namespace {

// A third of full: darker than that in its brightest channel, the dark.
constexpr int kDarkBelow = 85;

bool dark(const core::Rgba8& c) {
    return std::max({c.r, c.g, c.b}) < kDarkBelow;
}

void add(std::array<std::uint64_t, 4>& sum, const core::Rgba8& c) {
    sum[0] += c.r;
    sum[1] += c.g;
    sum[2] += c.b;
    sum[3] += c.a;
}

} // namespace

GoldLook measureGold(std::span<const core::Image* const> letters) {
    std::array<std::array<std::uint64_t, 4>, kGoldRows> bands{};
    std::array<std::uint64_t, kGoldRows> counts{};
    for (const core::Image* image : letters) {
        if (image == nullptr || image->empty()) {
            continue;
        }
        const auto gold = [image](u32 x, u32 y) {
            const auto& c = image->at(x, y);
            return c.a != 0 && !dark(c);
        };
        u32 top = image->height();
        u32 bottom = 0;
        for (u32 y = 0; y < image->height(); ++y) {
            for (u32 x = 0; x < image->width(); ++x) {
                if (gold(x, y)) {
                    top = std::min(top, y);
                    bottom = std::max(bottom, y);
                }
            }
        }
        if (top > bottom) {
            continue;
        }
        const u32 tall = bottom - top + 1;
        for (u32 y = 0; y < image->height(); ++y) {
            for (u32 x = 0; x < image->width(); ++x) {
                const auto& c = image->at(x, y);
                if (gold(x, y)) {
                    const auto band = std::size_t{y - top} * kGoldRows / tall;
                    add(bands.at(band), c);
                    ++counts.at(band);
                }
            }
        }
    }
    GoldLook look;
    if (std::ranges::all_of(counts, [](std::uint64_t n) { return n == 0; })) {
        return look;
    }
    // The gold runs evenly from top to bottom: each channel the straight
    // line nearest the bands' means (least squares, by their pixels), not
    // their own ups and downs, which the letters' bevels make.
    double total = 0.0;
    double middle = 0.0;
    for (std::size_t i = 0; i < kGoldRows; ++i) {
        total += static_cast<double>(counts.at(i));
        middle += static_cast<double>(counts.at(i)) * static_cast<double>(i);
    }
    middle /= total;
    std::array<double, 4> level{};
    std::array<double, 4> slope{};
    double spread = 0.0;
    for (std::size_t i = 0; i < kGoldRows; ++i) {
        const double d = static_cast<double>(i) - middle;
        spread += static_cast<double>(counts.at(i)) * d * d;
        for (std::size_t c = 0; c < 4; ++c) {
            level.at(c) += static_cast<double>(bands.at(i).at(c));
            slope.at(c) += static_cast<double>(bands.at(i).at(c)) * d;
        }
    }
    look.rows.resize(kGoldRows);
    for (std::size_t i = 0; i < kGoldRows; ++i) {
        const double d = static_cast<double>(i) - middle;
        const auto at = [&](std::size_t c) {
            const double value = (level.at(c) / total) + (spread > 0.0 ? slope.at(c) / spread * d : 0.0);
            return static_cast<std::uint8_t>(std::clamp(std::lround(value), 0L, 255L));
        };
        look.rows[i] = {.r = at(0), .g = at(1), .b = at(2), .a = at(3)};
    }
    return look;
}

core::Image paintGold(const core::Image& coverage, const GoldLook& look) {
    core::Image out(coverage.width(), coverage.height());
    if (look.empty() || coverage.empty()) {
        return out;
    }
    u32 top = coverage.height();
    u32 bottom = 0;
    for (u32 y = 0; y < coverage.height(); ++y) {
        for (u32 x = 0; x < coverage.width(); ++x) {
            if (coverage.at(x, y).a != 0) {
                top = std::min(top, y);
                bottom = y;
            }
        }
    }
    if (top > bottom) {
        return out;
    }
    for (u32 y = top; y <= bottom; ++y) {
        const auto band = std::size_t{y - top} * kGoldRows / (bottom - top + 1);
        const auto& gold = look.rows.at(band);
        for (u32 x = 0; x < coverage.width(); ++x) {
            auto& pixel = out.at(x, y);
            pixel = gold;
            pixel.a = static_cast<std::uint8_t>(coverage.at(x, y).a * gold.a / 255);
        }
    }
    return out;
}

core::Image textCoverage(const assets::FontAtlas& font, std::string_view text, float scale, int spacing) {
    auto glyphs = font.layout(text, {}, scale);
    const auto gap = static_cast<u32>(std::max(0, spacing));
    const auto gaps = glyphs.empty() ? 0U : static_cast<u32>(glyphs.size() - 1);
    const auto w = static_cast<u32>(std::ceil(font.width(text, scale))) + gap * gaps;
    const auto h = static_cast<u32>(std::ceil(static_cast<float>(font.height()) * scale));
    core::Image out(w, h);
    float shift = 0;
    for (auto& quad : glyphs) {
        quad.position.x = std::round(quad.position.x + shift);
        quad.position.y = std::round(quad.position.y);
        shift += static_cast<float>(gap);
        const core::Image& page = quad.chinese ? assets::FontAtlas::chineseImage() : font.image();
        if (page.empty() || quad.size.x <= 0.0f || quad.size.y <= 0.0f) {
            continue;
        }
        const auto pw = static_cast<float>(page.width());
        const auto ph = static_cast<float>(page.height());
        // The glyph's box in the page's pixels.
        const float u0 = quad.uvMin.x * pw;
        const float v0 = quad.uvMin.y * ph;
        const float du = (quad.uvMax.x - quad.uvMin.x) * pw / quad.size.x;
        const float dv = (quad.uvMax.y - quad.uvMin.y) * ph / quad.size.y;
        const auto x0 = static_cast<int>(std::floor(quad.position.x));
        const auto y0 = static_cast<int>(std::floor(quad.position.y));
        const auto x1 = static_cast<int>(std::ceil(quad.position.x + quad.size.x));
        const auto y1 = static_cast<int>(std::ceil(quad.position.y + quad.size.y));
        for (int y = std::max(y0, 0); y < std::min(y1, static_cast<int>(h)); ++y) {
            for (int x = std::max(x0, 0); x < std::min(x1, static_cast<int>(w)); ++x) {
                // The page's pixels under this one, averaged.
                const float sx0 = u0 + ((static_cast<float>(x) - quad.position.x) * du);
                const float sy0 = v0 + ((static_cast<float>(y) - quad.position.y) * dv);
                const auto ax = static_cast<int>(std::floor(std::max(sx0, u0)));
                const auto ay = static_cast<int>(std::floor(std::max(sy0, v0)));
                const auto bx = std::max(ax + 1, static_cast<int>(std::ceil(sx0 + du)));
                const auto by = std::max(ay + 1, static_cast<int>(std::ceil(sy0 + dv)));
                float sum = 0;
                const auto overlap = [](float start, float length, int pixel) {
                    const float pos = static_cast<float>(pixel);
                    return std::max(0.0f, std::min(start + length, pos + 1) - std::max(start, pos));
                };
                for (int sy = ay; sy < by && sy < static_cast<int>(page.height()); ++sy) {
                    for (int sx = ax; sx < bx && sx < static_cast<int>(page.width()); ++sx) {
                        const auto& c = page.at(static_cast<u32>(sx), static_cast<u32>(sy));
                        // Its own glyphs: the letter white, the shadow black; a page: the alpha.
                        const auto alpha = quad.chinese ? c.a : (c.a * c.r) / 255U;
                        sum += static_cast<float>(alpha) * overlap(sx0, du, sx) * overlap(sy0, dv, sy);
                    }
                }
                const auto coverage =
                    static_cast<std::uint8_t>(std::clamp(std::lround(sum / (du * dv)), 0L, 255L));
                auto& at = out.at(static_cast<u32>(x), static_cast<u32>(y));
                at = {.r = 255, .g = 255, .b = 255, .a = std::max(at.a, coverage)};
            }
        }
    }
    return out;
}

} // namespace mm6r::ui
