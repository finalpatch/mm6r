#include "mm6r/app/typed_text.h"

#include "mm6r/core/text_encoding.h"

#include <algorithm>

namespace mm6r::app {

namespace {

// How many bytes the UTF-8 character `text` begins with takes (1 for a byte
// that begins none).
std::size_t utf8Length(std::string_view text) {
    const auto lead = static_cast<unsigned char>(text.front());
    std::size_t length = 1;
    if (lead >= 0xF0) {
        length = 4;
    } else if (lead >= 0xE0) {
        length = 3;
    } else if (lead >= 0xC0) {
        length = 2;
    }
    return std::min(length, text.size());
}

} // namespace

std::string withTyped(std::string name, std::string_view text, std::size_t longest) {
    while (!text.empty()) {
        const auto length = utf8Length(text);
        // Each character as the game's encoding writes it; one it has not, left out.
        if (const auto encoded = core::encodeGameText(text.substr(0, length))) {
            const std::string& unit = encoded.value();
            if (name.size() + unit.size() > longest) {
                break;
            }
            const auto first = static_cast<unsigned char>(unit.front());
            if (first >= 0x20 && first != 0x7F) {
                name += unit;
            }
        }
        text.remove_prefix(length);
    }
    return name;
}

} // namespace mm6r::app
