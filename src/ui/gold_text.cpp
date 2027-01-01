#include "mm6r/ui/gold_text.h"

#include "mm6r/assets/font_atlas.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>

namespace mm6r::ui {

namespace {

// A third of full: darker than that in its brightest channel, the dark.
constexpr int kDarkBelow = 85;

bool dark(const core::Rgba8& c) {
    return std::max({c.r, c.g, c.b}) < kDarkBelow;
}

core::Rgba8 mean(const std::array<std::uint64_t, 4>& sum, std::uint64_t count) {
    const auto part = [&](std::size_t i) {
        return static_cast<std::uint8_t>((sum.at(i) + (count / 2)) / count);
    };
    return {.r = part(0), .g = part(1), .b = part(2), .a = part(3)};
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
    std::array<std::uint64_t, 4> edgeSum{};
    std::uint64_t edgeCount = 0;
    long right = 0;
    long down = 0;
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
                } else if (c.a != 0) {
                    add(edgeSum, c);
                    ++edgeCount;
                }
            }
        }
        // The dark past the gold on each side of a row, of a column.
        for (u32 y = 0; y < image->height(); ++y) {
            std::optional<u32> first;
            u32 last = 0;
            for (u32 x = 0; x < image->width(); ++x) {
                if (gold(x, y)) {
                    first = first.value_or(x);
                    last = x;
                }
            }
            for (u32 x = 0; first && x < image->width(); ++x) {
                if (image->at(x, y).a != 0 && !gold(x, y)) {
                    right += x > last ? 1 : (x < *first ? -1 : 0);
                }
            }
        }
        for (u32 x = 0; x < image->width(); ++x) {
            std::optional<u32> first;
            u32 last = 0;
            for (u32 y = 0; y < image->height(); ++y) {
                if (gold(x, y)) {
                    first = first.value_or(y);
                    last = y;
                }
            }
            for (u32 y = 0; first && y < image->height(); ++y) {
                if (image->at(x, y).a != 0 && !gold(x, y)) {
                    down += y > last ? 1 : (y < *first ? -1 : 0);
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
    look.edge = edgeCount == 0 ? core::Rgba8{.a = 255} : mean(edgeSum, edgeCount);
    look.shadowRight = right > 0;
    look.shadowDown = down > 0;
    return look;
}

core::Image paintGold(const core::Image& coverage, const GoldLook& look, int edge) {
    const int e = std::max(edge, 0);
    const int w = static_cast<int>(coverage.width());
    const int h = static_cast<int>(coverage.height());
    core::Image out(static_cast<u32>(w + (3 * e)), static_cast<u32>(h + (3 * e)));
    if (look.empty() || w == 0 || h == 0) {
        return out;
    }
    const auto ink = [&](int x, int y) -> int {
        if (x < 0 || y < 0 || x >= w || y >= h) {
            return 0;
        }
        return coverage.at(static_cast<u32>(x), static_cast<u32>(y)).a;
    };
    int top = h;
    int bottom = -1;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            if (ink(x, y) != 0) {
                top = std::min(top, y);
                bottom = std::max(bottom, y);
            }
        }
    }
    if (bottom < top) {
        return out;
    }
    const int tall = bottom - top + 1;
    const int sx = look.shadowRight ? e : 0;
    const int sy = look.shadowDown ? e : 0;
    for (int oy = 0; oy < static_cast<int>(out.height()); ++oy) {
        for (int ox = 0; ox < static_cast<int>(out.width()); ++ox) {
            // In the coverage's pixels.
            const int x = ox - e;
            const int y = oy - e;
            // The dark: the most ink within `e` of here, or of here less the shadow's way.
            int shade = 0;
            for (int dy = -e; dy <= e; ++dy) {
                for (int dx = -e; dx <= e; ++dx) {
                    shade = std::max({shade, ink(x + dx, y + dy), ink(x + dx - sx, y + dy - sy)});
                }
            }
            const int c = ink(x, y);
            if (shade == 0 && c == 0) {
                continue;
            }
            const auto band = static_cast<std::size_t>(std::clamp(
                (y - top) * static_cast<int>(kGoldRows) / tall, 0, static_cast<int>(kGoldRows) - 1));
            const auto& gold = look.rows.at(band);
            const auto blend = [c](std::uint8_t under, std::uint8_t over) {
                return static_cast<std::uint8_t>(((under * (255 - c)) + (over * c) + 127) / 255);
            };
            const int darkAlpha = look.edge.a * shade / 255;
            out.at(static_cast<u32>(ox), static_cast<u32>(oy)) = {
                .r = blend(look.edge.r, gold.r),
                .g = blend(look.edge.g, gold.g),
                .b = blend(look.edge.b, gold.b),
                .a = static_cast<std::uint8_t>(std::max(darkAlpha, c * gold.a / 255))};
        }
    }
    return out;
}

core::Image thicken(const core::Image& coverage, int radius) {
    if (radius <= 0) {
        return coverage;
    }
    const int w = static_cast<int>(coverage.width());
    const int h = static_cast<int>(coverage.height());
    core::Image out(coverage.width(), coverage.height());
    const int reach = radius * radius;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            std::uint8_t most = 0;
            for (int dy = -radius; dy <= radius; ++dy) {
                for (int dx = -radius; dx <= radius; ++dx) {
                    const int sx = x + dx;
                    const int sy = y + dy;
                    if ((dx * dx) + (dy * dy) <= reach && sx >= 0 && sy >= 0 && sx < w && sy < h) {
                        most = std::max(most, coverage.at(static_cast<u32>(sx), static_cast<u32>(sy)).a);
                    }
                }
            }
            if (most != 0) {
                out.at(static_cast<u32>(x), static_cast<u32>(y)) = {.r = 255, .g = 255, .b = 255, .a = most};
            }
        }
    }
    return out;
}

core::Image textCoverage(const assets::FontAtlas& font, std::string_view text, float scale, int pad) {
    const int p = std::max(pad, 0);
    const auto w = static_cast<u32>(std::ceil(font.width(text, scale))) + (2 * static_cast<u32>(p));
    const auto h =
        static_cast<u32>(std::ceil(static_cast<float>(font.height()) * scale)) + (2 * static_cast<u32>(p));
    core::Image out(w, h);
    const Vec2 origin{static_cast<float>(p), static_cast<float>(p)};
    for (const auto& quad : font.layout(text, origin, scale)) {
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
                unsigned sum = 0;
                unsigned count = 0;
                for (int sy = ay; sy < by && sy < static_cast<int>(page.height()); ++sy) {
                    for (int sx = ax; sx < bx && sx < static_cast<int>(page.width()); ++sx) {
                        const auto& c = page.at(static_cast<u32>(sx), static_cast<u32>(sy));
                        // Its own glyphs: the letter white, the shadow black; a page: the alpha.
                        sum += quad.chinese ? c.a : (c.a * c.r) / 255U;
                        ++count;
                    }
                }
                if (count == 0) {
                    continue;
                }
                auto& at = out.at(static_cast<u32>(x), static_cast<u32>(y));
                at = {.r = 255,
                      .g = 255,
                      .b = 255,
                      .a = static_cast<std::uint8_t>(std::max<unsigned>(at.a, sum / count))};
            }
        }
    }
    return out;
}

} // namespace mm6r::ui
