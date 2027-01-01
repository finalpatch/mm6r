#pragma once

#include "mm6r/core/result.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace mm6r::core {

enum class TextEncoding { Western, Gbk };
// Set once at startup, before loading fonts or text; no live switching.
void setTextEncoding(TextEncoding encoding) noexcept;
[[nodiscard]] TextEncoding textEncoding() noexcept;
[[nodiscard]] std::size_t textUnitSize(std::string_view text, TextEncoding encoding) noexcept;
[[nodiscard]] std::uint16_t takeTextUnit(std::string_view& text, TextEncoding encoding) noexcept;
// JSON and SDL text input are UTF-8; game data and saves retain their code page.
[[nodiscard]] Result<std::string> encodeGameText(std::string_view utf8);
[[nodiscard]] Result<std::string> decodeGameText(std::string_view gameText);
void eraseLastTextUnit(std::string& text);

} // namespace mm6r::core
