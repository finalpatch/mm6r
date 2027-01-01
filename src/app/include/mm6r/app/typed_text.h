#pragma once

#include <cstddef>
#include <string>
#include <string_view>

namespace mm6r::app {

// `name` (in the game's encoding: Windows-1252, or GBK in a Chinese
// edition, as its fonts and files) with the typed `text` (UTF-8) after it,
// each character as that encoding writes it, up to `longest` bytes (the
// save's field) and never a character split; a character the encoding has
// not, or a control, is left out.
[[nodiscard]] std::string withTyped(std::string name, std::string_view text, std::size_t longest);

} // namespace mm6r::app
