#pragma once

#include <cstddef>
#include <string>
#include <string_view>

namespace mm6r::app {

// Append UTF-8 input to a name in the game's selected encoding. `longest`
// is the save field's byte limit; GBK characters are never split.
[[nodiscard]] std::string withTyped(std::string name, std::string_view text, std::size_t longest);

} // namespace mm6r::app
