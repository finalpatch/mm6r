#include "mm6r/app/typed_text.h"

#include "mm6r/core/text_encoding.h"

namespace mm6r::app {

std::string withTyped(std::string name, std::string_view text, std::size_t longest) {
    if (core::textEncoding() == core::TextEncoding::Gbk) {
        // Limits are bytes in the original save fields, not Unicode characters.
        const auto converted = core::encodeGameText(text);
        if (!converted) {
            return name;
        }
        std::string_view remaining = converted.value();
        while (!remaining.empty()) {
            const auto size = core::textUnitSize(remaining, core::TextEncoding::Gbk);
            if (name.size() + size > longest) {
                break;
            }
            if (static_cast<unsigned char>(remaining.front()) >= 0x20 && remaining.front() != 0x7F) {
                name.append(remaining.substr(0, size));
            }
            remaining.remove_prefix(size);
        }
        return name;
    }
    for (std::size_t i = 0; i < text.size();) {
        const auto lead = static_cast<unsigned char>(text[i]);
        unsigned code = lead;
        std::size_t length = 1;
        if (lead >= 0xC0 && lead < 0xE0 && i + 1 < text.size()) {
            code = ((lead & 0x1FU) << 6U) | (static_cast<unsigned char>(text[i + 1]) & 0x3FU);
            length = 2;
        } else if (lead >= 0xE0) {
            code = 0x100; // beyond the font
            length = lead >= 0xF0 ? 4 : 3;
        }
        if (code >= 0x20 && code < 0x100 && code != 0x7F && name.size() < longest) {
            name += static_cast<char>(code);
        }
        i += length;
    }
    return name;
}

} // namespace mm6r::app
