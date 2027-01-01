#include "mm6r/assets/font_atlas.h"
#include "mm6r/data/exe_cursor.h"

#include <algorithm>
#include <stdexcept>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace mm6r::assets {

FontAtlas::ChinesePage& FontAtlas::chinesePage() {
    static ChinesePage page;
    return page;
}

core::Result<void> FontAtlas::selectChineseFont(std::string_view choice, std::span<const std::byte> exe) {
    if (choice == "original" || choice == "auto") {
        auto loaded = useOriginalChinese(exe);
        if (loaded || choice != "auto") {
            return loaded;
        }
    }
#ifdef _WIN32
    try {
        // An empty family lets Windows choose a font for GB2312_CHARSET.
        chinesePage() = makeChinesePage(choice == "auto" ? std::string_view{} : choice);
        return {};
    } catch (const std::runtime_error& error) {
        if (choice == "auto") {
            return core::makeError(std::string("No usable Chinese bitmap font in MM6.exe or Windows TrueType "
                                               "font. Install a Simplified Chinese font. ") +
                                   error.what());
        }
        return core::makeError(error.what(), std::string(choice));
    }
#else
    return core::makeError(choice != "auto"
                               ? "Named Chinese fonts require Windows"
                               : "No Chinese bitmap fonts found. Supply the Simplified Chinese MM6.exe");
#endif
}

core::Result<void> FontAtlas::useOriginalChinese(std::span<const std::byte> exe) {
    // MM6.exe pairs arrus/create with 121, cchar/book with 120, and book2 with 124.
    // Unlike the Latin .fnt files these are headerless, MSB-first GB2312 bitmaps.
    struct Strike {
        std::span<const std::byte> bytes;
        int size;
        int top = 0;
    };
    std::array strikes{Strike{data::exeFont(exe, 121), 16}, Strike{data::exeFont(exe, 120), 24},
                       Strike{data::exeFont(exe, 124), 30}};
    constexpr int columns = 94;
    constexpr int cells = columns * columns;
    constexpr int padding = 2;
    constexpr int width = 5120;
    int height = 0;
    for (auto& strike : strikes) {
        // Rows 1-87 contain GB2312. The 16px resource ends just after row 87.
        const int bytes = strike.size * ((strike.size + 7) / 8);
        if (strike.bytes.size() < static_cast<std::size_t>(87 * columns * bytes)) {
            return core::makeError("ChineseFont=original requires the Simplified Chinese MM6.exe");
        }
        const int stride = strike.size + 2 * padding;
        const int perRow = width / stride;
        strike.top = height;
        height += ((cells + perRow - 1) / perRow) * stride;
    }
    ChinesePage page;
    page.original = true;
    page.image = core::Image(width, static_cast<u32>(height));
    for (std::size_t face = 0; face < strikes.size(); ++face) {
        const auto& strike = strikes[face];
        const int rowBytes = (strike.size + 7) / 8;
        const auto bytes = static_cast<std::size_t>(rowBytes * strike.size);
        const int stride = strike.size + 2 * padding;
        const int perRow = width / stride;
        auto& glyphs = page.faces[face];
        // A missing large glyph (e.g. U+997F in book2) keeps the body bitmap.
        if (face != 0) {
            glyphs = page.faces[0];
        }
        for (int i = 0; i < cells && static_cast<std::size_t>(i + 1) * bytes <= strike.bytes.size(); ++i) {
            const auto bits = strike.bytes.subspan(static_cast<std::size_t>(i) * bytes, bytes);
            const int x = (i % perRow) * stride + padding;
            const int y = strike.top + (i / perRow) * stride + padding;
            bool ink = false;
            for (int row = 0; row < strike.size; ++row) {
                for (int col = 0; col < strike.size; ++col) {
                    const auto byte = bits[static_cast<std::size_t>(row * rowBytes + col / 8)];
                    if ((std::to_integer<unsigned>(byte) & (0x80U >> (col % 8))) != 0) {
                        page.image.at(static_cast<u32>(x + col), static_cast<u32>(y + row)) = {255, 255, 255,
                                                                                               255};
                        ink = true;
                    }
                }
            }
            // A1A1 is the full-width space. Other blank cells are unavailable.
            if (ink || i == 0) {
                const auto code =
                    static_cast<std::uint16_t>(((0xA1 + i / columns) << 8) | (0xA1 + i % columns));
                glyphs[code] = Glyph{.x = x, .y = y, .sourceSize = strike.size};
            }
        }
    }
    chinesePage() = std::move(page);
    return {};
}

bool FontAtlas::usesOriginalChinese() noexcept {
    return chinesePage().original;
}

const core::Image& FontAtlas::chineseImage() {
    return chinesePage().image;
}

#ifdef _WIN32
namespace {
int CALLBACK foundFamily(const LOGFONTW* font, const TEXTMETRICW*, DWORD, LPARAM target) {
    *reinterpret_cast<std::wstring*>(target) = font->lfFaceName;
    return 0;
}
} // namespace

FontAtlas::ChinesePage FontAtlas::makeChinesePage(std::string_view family) {
    ChinesePage page;
    constexpr int cell = kChineseSize;
    // Four clear pixels on every edge isolate adjacent glyphs through mip 2.
    constexpr int padding = 4;
    constexpr int stride = cell + 2 * padding;
    constexpr int columns = 156;
    constexpr int atlasWidth = columns * stride;
    struct Character {
        std::uint16_t code;
        wchar_t unicode;
    };
    std::vector<Character> characters;
    for (unsigned lead = 0x81; lead <= 0xFE; ++lead) {
        for (unsigned trail = 0x40; trail <= 0xFE; ++trail) {
            if (trail == 0x7F) {
                continue;
            }
            const char bytes[]{static_cast<char>(lead), static_cast<char>(trail)};
            wchar_t unicode = 0;
            if (MultiByteToWideChar(936, MB_ERR_INVALID_CHARS, bytes, 2, &unicode, 1) == 1) {
                characters.push_back({static_cast<std::uint16_t>((lead << 8U) | trail), unicode});
            }
        }
    }
    const int rows = (static_cast<int>(characters.size()) + columns - 1) / columns;
    const int atlasHeight = rows * stride;
    struct Gdi {
        HDC dc = CreateCompatibleDC(nullptr);
        HFONT font = nullptr;
        HBITMAP bitmap = nullptr;
        HGDIOBJ oldFont = nullptr;
        HGDIOBJ oldBitmap = nullptr;
        ~Gdi() {
            if (oldFont) {
                SelectObject(dc, oldFont);
            }
            if (oldBitmap) {
                SelectObject(dc, oldBitmap);
            }
            if (font) {
                DeleteObject(font);
            }
            if (bitmap) {
                DeleteObject(bitmap);
            }
            if (dc) {
                DeleteDC(dc);
            }
        }
    } gdi;
    if (!gdi.dc) {
        throw std::runtime_error("Cannot create a font device context");
    }
    std::wstring requested;
    if (!family.empty()) {
        // GDI silently substitutes missing fonts. Resolve an explicit family first.
        LOGFONTW query{};
        query.lfCharSet = DEFAULT_CHARSET;
        if (family.size() > 4 * LF_FACESIZE || family.find('\0') != std::string_view::npos ||
            !MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, family.data(),
                                 static_cast<int>(family.size()), query.lfFaceName, LF_FACESIZE - 1)) {
            throw std::runtime_error("Invalid Chinese font family name (expected UTF-8)");
        }
        EnumFontFamiliesExW(gdi.dc, &query, foundFamily, reinterpret_cast<LPARAM>(&requested), 0);
        if (requested.empty()) {
            throw std::runtime_error("The requested Chinese font is not installed");
        }
    }
    gdi.font = CreateFontW(-cell, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                           requested.empty() ? GB2312_CHARSET : DEFAULT_CHARSET, OUT_TT_PRECIS,
                           CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, requested.c_str());
    if (!gdi.font) {
        throw std::runtime_error("Cannot create the Chinese font");
    }
    gdi.oldFont = SelectObject(gdi.dc, gdi.font);
    TEXTMETRICW metrics{};
    if (!gdi.oldFont || !GetTextMetricsW(gdi.dc, &metrics) || !(metrics.tmPitchAndFamily & TMPF_TRUETYPE)) {
        throw std::runtime_error("Cannot select a TrueType font");
    }
    const wchar_t probe = L'\x4E2D';
    WORD index = 0xFFFF;
    if (GetGlyphIndicesW(gdi.dc, &probe, 1, &index, GGI_MARK_NONEXISTING_GLYPHS) == GDI_ERROR || index == 0 ||
        index == 0xFFFF) {
        throw std::runtime_error("The selected Windows font does not provide Chinese glyphs");
    }
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = atlasWidth;
    info.bmiHeader.biHeight = -atlasHeight;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    void* pixels = nullptr;
    gdi.bitmap = CreateDIBSection(gdi.dc, &info, DIB_RGB_COLORS, &pixels, nullptr, 0);
    if (!gdi.bitmap || !pixels) {
        throw std::runtime_error("Cannot allocate the Chinese font atlas");
    }
    gdi.oldBitmap = SelectObject(gdi.dc, gdi.bitmap);
    PatBlt(gdi.dc, 0, 0, atlasWidth, atlasHeight, BLACKNESS);
    SetBkMode(gdi.dc, TRANSPARENT);
    SetTextColor(gdi.dc, RGB(255, 255, 255));
    for (std::size_t i = 0; i < characters.size(); ++i) {
        const int x = static_cast<int>(i % static_cast<std::size_t>(columns)) * stride + padding;
        const int y = static_cast<int>(i / static_cast<std::size_t>(columns)) * stride + padding;
        const auto& character = characters[i];
        const RECT clip{x, y, x + cell, y + cell};
        if (!ExtTextOutW(gdi.dc, x, y + (cell - metrics.tmHeight) / 2, ETO_CLIPPED, &clip, &character.unicode,
                         1, nullptr)) {
            throw std::runtime_error("Cannot rasterize the Chinese font");
        }
        page.faces[0].emplace(character.code, Glyph{.x = x, .y = y, .width = cell});
    }
    GdiFlush();
    core::Image image(static_cast<u32>(atlasWidth), static_cast<u32>(atlasHeight));
    const auto* bitmap = static_cast<const std::uint32_t*>(pixels);
    for (int y = 0; y < atlasHeight; ++y) {
        for (int x = 0; x < atlasWidth; ++x) {
            const auto offset = static_cast<std::size_t>(y) * static_cast<std::size_t>(atlasWidth) +
                                static_cast<std::size_t>(x);
            const auto alpha = static_cast<u8>(bitmap[offset] & 0xFFU);
            image.at(static_cast<u32>(x), static_cast<u32>(y)) = {255, 255, 255, alpha};
        }
    }
    page.image = std::move(image);
    return page;
}
#endif

} // namespace mm6r::assets
