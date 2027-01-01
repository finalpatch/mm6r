#include "mm6r/core/text_encoding.h"

#include <limits>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <iconv.h>
#endif

namespace mm6r::core {
namespace {
TextEncoding currentEncoding = TextEncoding::Western;

#ifndef _WIN32
// UTF-8 and GBK are stateless. Four output bytes per input byte cover either direction.
Result<std::string> convert(std::string_view input, const char* from, const char* to) {
    if (input.size() > std::string{}.max_size() / 4) {
        return makeError("text is too long");
    }
    std::string source(input);
    std::string out(input.size() * 4, '\0');
    auto converter = iconv_open(to, from);
    if (converter == reinterpret_cast<iconv_t>(-1)) {
        return makeError("GBK conversion is unavailable");
    }
    auto* src = source.data();
    auto* dst = out.data();
    auto remaining = source.size();
    auto space = out.size();
    const auto result = iconv(converter, &src, &remaining, &dst, &space);
    iconv_close(converter);
    if (result != 0 || remaining != 0) {
        return makeError("invalid or unrepresentable game text");
    }
    out.resize(out.size() - space);
    return out;
}
#endif
} // namespace

void setTextEncoding(TextEncoding encoding) noexcept {
    currentEncoding = encoding;
}
TextEncoding textEncoding() noexcept {
    return currentEncoding;
}

std::size_t textUnitSize(std::string_view text, TextEncoding encoding) noexcept {
    if (text.empty()) {
        return 0;
    }
    const auto lead = static_cast<unsigned char>(text.front());
    if (encoding == TextEncoding::Gbk && lead >= 0x81 && lead <= 0xFE && text.size() >= 2) {
        const auto trail = static_cast<unsigned char>(text[1]);
        if (trail >= 0x40 && trail <= 0xFE && trail != 0x7F) {
            return 2;
        }
    }
    return 1;
}

std::uint16_t takeTextUnit(std::string_view& text, TextEncoding encoding) noexcept {
    const auto size = textUnitSize(text, encoding);
    if (size == 0) {
        return 0;
    }
    auto code = static_cast<std::uint16_t>(static_cast<unsigned char>(text[0]));
    if (size == 2) {
        code = static_cast<std::uint16_t>((code << 8U) | static_cast<unsigned char>(text[1]));
    }
    text.remove_prefix(size);
    return code;
}

Result<std::string> encodeGameText(std::string_view utf8) {
    if (utf8.empty()) {
        return std::string();
    }
#ifdef _WIN32
    if (utf8.size() > static_cast<std::size_t>(std::numeric_limits<int>::max())) {
        return makeError("text is too long");
    }
    const auto size = static_cast<int>(utf8.size());
    const int count = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8.data(), size, nullptr, 0);
    if (count == 0) {
        return makeError("invalid UTF-8 text");
    }
    std::wstring wide(static_cast<std::size_t>(count), L'\0');
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8.data(), size, wide.data(), count);
    const UINT page = currentEncoding == TextEncoding::Gbk ? 936 : 1252;
    BOOL replaced = FALSE;
    const int bytes =
        WideCharToMultiByte(page, WC_NO_BEST_FIT_CHARS, wide.data(), count, nullptr, 0, nullptr, &replaced);
    if (bytes == 0 || replaced) {
        return makeError("text cannot be represented in the game's encoding");
    }
    std::string out(static_cast<std::size_t>(bytes), '\0');
    if (WideCharToMultiByte(page, WC_NO_BEST_FIT_CHARS, wide.data(), count, out.data(), bytes, nullptr,
                            &replaced) == 0 ||
        replaced) {
        return makeError("text cannot be represented in the game's encoding");
    }
    return out;
#else
    return currentEncoding == TextEncoding::Western ? Result<std::string>(std::string(utf8))
                                                    : convert(utf8, "UTF-8", "GBK");
#endif
}

Result<std::string> decodeGameText(std::string_view gameText) {
    if (gameText.empty()) {
        return std::string();
    }
#ifdef _WIN32
    if (gameText.size() > static_cast<std::size_t>(std::numeric_limits<int>::max())) {
        return makeError("text is too long");
    }
    const auto size = static_cast<int>(gameText.size());
    const UINT page = currentEncoding == TextEncoding::Gbk ? 936 : 1252;
    const int count = MultiByteToWideChar(page, 0, gameText.data(), size, nullptr, 0);
    if (count == 0) {
        return makeError("invalid game text");
    }
    std::wstring wide(static_cast<std::size_t>(count), L'\0');
    if (MultiByteToWideChar(page, 0, gameText.data(), size, wide.data(), count) == 0) {
        return makeError("invalid game text");
    }
    const int bytes =
        WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, wide.data(), count, nullptr, 0, nullptr, nullptr);
    if (bytes == 0) {
        return makeError("game text cannot be converted to UTF-8");
    }
    std::string out(static_cast<std::size_t>(bytes), '\0');
    if (WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, wide.data(), count, out.data(), bytes, nullptr,
                            nullptr) == 0) {
        return makeError("game text cannot be converted to UTF-8");
    }
    return out;
#else
    return currentEncoding == TextEncoding::Western ? Result<std::string>(std::string(gameText))
                                                    : convert(gameText, "GBK", "UTF-8");
#endif
}

void eraseLastTextUnit(std::string& text) {
    std::size_t previous = 0;
    for (std::size_t at = 0; at < text.size();) {
        previous = at;
        at += textUnitSize(std::string_view(text).substr(at), currentEncoding);
    }
    text.resize(previous);
}

} // namespace mm6r::core
