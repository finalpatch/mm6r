#include "mm6r/data/exe_cursor.h"

#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <ostream>
#include <string_view>
#include <vector>

#include "support/data_path.h"

using mm6r::data::readExeCursor;

namespace {

void put(std::vector<std::byte>& bytes, std::size_t at, std::uint32_t value, std::size_t width) {
    if (bytes.size() < at + width) {
        bytes.resize(at + width);
    }
    for (std::size_t i = 0; i < width; ++i) {
        bytes[at + i] = static_cast<std::byte>((value >> (8U * i)) & 0xFFU);
    }
}

// A program with one section of resources: a cursor group named `name`
// holding cursor 1, 2 x 2 — top row white then clear, bottom row black then
// white — clicking at (1, 0).
std::vector<std::byte> program(std::string_view name) {
    constexpr std::size_t kPe = 0x40;
    constexpr std::size_t kOptional = kPe + 24;
    constexpr std::size_t kOptionalSize = 0xE0;
    constexpr std::size_t kSection = kOptional + kOptionalSize;
    constexpr std::size_t kRaw = 0x200;
    constexpr std::uint32_t kRva = 0x1000;
    constexpr std::uint32_t kSub = 0x80000000U;
    std::vector<std::byte> b(kRaw);
    put(b, 0x3C, kPe, 4);
    put(b, kPe, 0x00004550, 4);
    put(b, kPe + 6, 1, 2);
    put(b, kPe + 20, kOptionalSize, 2);
    put(b, kOptional, 0x10B, 2);
    put(b, kOptional + 112, kRva, 4);
    put(b, kSection + 8, 0x108, 4);
    put(b, kSection + 12, kRva, 4);
    put(b, kSection + 16, 0x108, 4);
    put(b, kSection + 20, kRaw, 4);
    const auto at = [](std::size_t offset) { return kRaw + offset; };
    // The type directory: cursors at 0x20, groups at 0x38.
    put(b, at(0x0E), 2, 2);
    put(b, at(0x10), 1, 4);
    put(b, at(0x14), kSub | 0x20, 4);
    put(b, at(0x18), 12, 4);
    put(b, at(0x1C), kSub | 0x38, 4);
    // Cursor 1, its languages at 0x50; the group by name, at 0x68.
    put(b, at(0x20 + 0x0E), 1, 2);
    put(b, at(0x20 + 0x10), 1, 4);
    put(b, at(0x20 + 0x14), kSub | 0x50, 4);
    put(b, at(0x38 + 0x0C), 1, 2);
    put(b, at(0x38 + 0x10), kSub | 0xA0, 4);
    put(b, at(0x38 + 0x14), kSub | 0x68, 4);
    // One language each: the data entries at 0x80 and 0x90.
    put(b, at(0x50 + 0x0E), 1, 2);
    put(b, at(0x50 + 0x10), 1033, 4);
    put(b, at(0x50 + 0x14), 0x80, 4);
    put(b, at(0x68 + 0x0E), 1, 2);
    put(b, at(0x68 + 0x10), 1033, 4);
    put(b, at(0x68 + 0x14), 0x90, 4);
    put(b, at(0x80), kRva + 0xC4, 4);
    put(b, at(0x84), 68, 4);
    put(b, at(0x90), kRva + 0xB0, 4);
    put(b, at(0x94), 20, 4);
    // The name.
    put(b, at(0xA0), static_cast<std::uint32_t>(name.size()), 2);
    for (std::size_t i = 0; i < name.size() && i < 6; ++i) {
        put(b, at(0xA2 + (2 * i)), static_cast<unsigned char>(name[i]), 2);
    }
    // The group: one cursor, number 1.
    put(b, at(0xB0 + 2), 2, 2);
    put(b, at(0xB0 + 4), 1, 2);
    put(b, at(0xB0 + 6 + 12), 1, 2);
    // The cursor: hot spot, header, black and white, the masks bottom up.
    const std::size_t c = at(0xC4);
    put(b, c, 1, 2);
    put(b, c + 2, 0, 2);
    put(b, c + 4, 40, 4);
    put(b, c + 8, 2, 4);
    put(b, c + 12, 4, 4);
    put(b, c + 16, 1, 2);
    put(b, c + 18, 1, 2);
    put(b, c + 44, 0x00000000, 4);
    put(b, c + 48, 0x00FFFFFF, 4);
    put(b, c + 52, 0x40, 1); // colour, bottom row: black, white
    put(b, c + 56, 0x80, 1); // colour, top row: white, clear
    put(b, c + 60, 0x00, 1); // mask, bottom row: both drawn
    put(b, c + 64, 0x40, 1); // mask, top row: the second clear
    put(b, c + 67, 0, 1);
    return b;
}

} // namespace

TEST_CASE("readExeCursor reads a named 1-bit cursor of a program's resources") {
    const auto bytes = program("TARGET");
    const auto cursor = readExeCursor(bytes, "target", "test.exe");
    REQUIRE(cursor.ok());
    const auto& image = cursor.value().image;
    REQUIRE(image.width() == 2);
    REQUIRE(image.height() == 2);
    CHECK(cursor.value().hotX == 1);
    CHECK(cursor.value().hotY == 0);
    CHECK(image.at(0, 0) == mm6r::core::Rgba8{.r = 255, .g = 255, .b = 255, .a = 255});
    CHECK(image.at(1, 0).a == 0);
    CHECK(image.at(0, 1) == mm6r::core::Rgba8{.r = 0, .g = 0, .b = 0, .a = 255});
    CHECK(image.at(1, 1) == mm6r::core::Rgba8{.r = 255, .g = 255, .b = 255, .a = 255});
}

TEST_CASE("readExeCursor: another name, or not a program, is an error") {
    CHECK_FALSE(readExeCursor(program("TARGET"), "ARROW", "test.exe").ok());
    CHECK_FALSE(readExeCursor(std::vector<std::byte>(16), "TARGET", "test.exe").ok());
    auto cut = program("TARGET");
    cut.resize(cut.size() - 4);
    CHECK_FALSE(readExeCursor(cut, "TARGET", "test.exe").ok());
}

TEST_CASE("Chinese bitmap fonts require all three complete strikes even with English resource tags") {
    using mm6r::data::chineseFonts;
    CHECK_FALSE(chineseFonts({}).has_value());
    auto exe = program("FNT");
    CHECK_FALSE(chineseFonts(exe).has_value());

    // Reuse the PE header and UTF-16 name, replacing the cursor directory with FNT.
    constexpr unsigned root = 0x200;
    constexpr unsigned sub = 0x80000000U;
    constexpr unsigned section = 0x40 + 24 + 0xE0;
    constexpr unsigned cells = 87 * 94;
    constexpr std::array<unsigned, 3> ids{120, 121, 124};
    constexpr std::array<unsigned, 3> sizes{cells * 72, cells * 32, cells * 120};
    put(exe, root + 12, 1, 4);
    put(exe, root + 16, sub | 0xA0, 4);
    put(exe, root + 20, sub | 0x20, 4);
    put(exe, root + 0x2C, 3U << 16, 4);
    unsigned offset = 0x200;
    for (unsigned i = 0; i < ids.size(); ++i) {
        const unsigned lang = 0xB0 + 24 * i;
        const unsigned data = 0x100 + 16 * i;
        put(exe, root + 0x30 + 8 * i, ids[i], 4);
        put(exe, root + 0x34 + 8 * i, sub | lang, 4);
        put(exe, root + lang + 12, 1U << 16, 4);
        put(exe, root + lang + 16, 1033, 4);
        put(exe, root + lang + 20, data, 4);
        put(exe, root + data, 0x1000 + offset, 4);
        put(exe, root + data + 4, sizes[i], 4);
        offset += sizes[i];
    }
    exe.resize(root + offset);
    put(exe, section + 8, offset, 4);
    put(exe, section + 16, offset, 4);
    REQUIRE(chineseFonts(exe).has_value());
    for (unsigned i = 0; i < sizes.size(); ++i) {
        put(exe, root + 0x104 + 16 * i, sizes[i] - 1, 4);
        CHECK_FALSE(chineseFonts(exe).has_value());
        put(exe, root + 0x104 + 16 * i, sizes[i], 4);
    }
}

TEST_CASE("readExeCursor reads the arrow and target of the player's MM6.exe") {
    const auto data = mm6r::test::dataPath();
    if (!data) {
        return;
    }
    std::filesystem::path exe;
    for (const auto& file : std::filesystem::directory_iterator(*data)) {
        auto name = file.path().filename().string();
        for (auto& ch : name) {
            ch = (ch >= 'A' && ch <= 'Z') ? static_cast<char>(ch - 'A' + 'a') : ch;
        }
        if (name == "mm6.exe") {
            exe = file.path();
        }
    }
    REQUIRE_FALSE(exe.empty());
    std::ifstream in(exe, std::ios::binary);
    std::vector<char> raw((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    std::vector<std::byte> bytes(raw.size());
    for (std::size_t i = 0; i < raw.size(); ++i) {
        bytes[i] = static_cast<std::byte>(raw[i]);
    }
    for (const auto* name : {"ARROW", "TARGET"}) {
        CAPTURE(name);
        const auto cursor = readExeCursor(bytes, name, exe.filename().string());
        REQUIRE(cursor.ok());
        CHECK_FALSE(cursor.value().image.empty());
        CHECK(cursor.value().hotX >= 0);
        CHECK(cursor.value().hotY >= 0);
        CHECK(cursor.value().hotX < static_cast<int>(cursor.value().image.width()));
        CHECK(cursor.value().hotY < static_cast<int>(cursor.value().image.height()));
    }
}
