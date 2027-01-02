#include "mm6r/data/numbered_text.h"

#include <zlib.h>

#include <charconv>
#include <optional>

namespace mm6r::data {

namespace {

constexpr std::size_t kNumberColumn = 0;
constexpr std::size_t kTextColumn = 1;

} // namespace

NumberedText NumberedText::parse(const TabTable& table) {
    NumberedText text;
    for (std::size_t r = 0; r < table.rowCount(); ++r) {
        const auto id = cellNumber(table.cell(r, kNumberColumn));
        if (!id || *id < 0) {
            continue;
        }
        const auto index = static_cast<std::size_t>(*id);
        if (index >= text.m_strings.size()) {
            text.m_strings.resize(index + 1);
        }
        text.m_strings[index] = std::string(table.cell(r, kTextColumn));
    }
    return text;
}

std::string_view NumberedText::at(std::size_t number) const {
    return number < m_strings.size() ? std::string_view(m_strings[number]) : std::string_view{};
}

bool isChineseEdition(const NumberedText& global) {
    // CRC-32 of individual raw GBK labels in the Simplified Chinese release.
    // A replacement executable or an edited label need not change the edition.
    const auto matches = [&global](std::size_t id, std::size_t length, uLong expected) {
        const auto text = global.at(id);
        return text.size() == length &&
               crc32(0, reinterpret_cast<const Bytef*>(text.data()), static_cast<uInt>(length)) == expected;
    };
    return matches(1, 6, 0xA7B13DF2UL) || matches(3, 6, 0x79363239UL) || matches(5, 4, 0x09983355UL);
}

} // namespace mm6r::data
