#include "mm6r/core/text_encoding.h"

#include <doctest/doctest.h>

using namespace mm6r::core;

TEST_CASE("GBK boundaries preserve pairs, ASCII and malformed trailing bytes") {
    std::string_view text = "\xD6\xD0\xCE\xC4 A\x81";
    CHECK(takeTextUnit(text, TextEncoding::Gbk) == 0xD6D0);
    CHECK(takeTextUnit(text, TextEncoding::Gbk) == 0xCEC4);
    CHECK(takeTextUnit(text, TextEncoding::Gbk) == ' ');
    CHECK(takeTextUnit(text, TextEncoding::Gbk) == 'A');
    CHECK(takeTextUnit(text, TextEncoding::Gbk) == 0x81);
    CHECK(text.empty());
    CHECK(textUnitSize("\x81\x1F", TextEncoding::Gbk) == 1);
    CHECK(textUnitSize("\x81\x7F", TextEncoding::Gbk) == 1);
    CHECK(textUnitSize("\xD6\xD0", TextEncoding::Western) == 1);
}

#ifdef _WIN32
TEST_CASE("UTF-8 translations become GBK without replacement or split deletion") {
    setTextEncoding(TextEncoding::Gbk);
    const auto text = encodeGameText("\xE4\xB8\xAD\xE6\x96\x87");
    CHECK(text.ok());
    if (text) {
        CHECK(text.value() == "\xD6\xD0\xCE\xC4");
        auto edited = text.value();
        eraseLastTextUnit(edited);
        CHECK(edited == "\xD6\xD0");
        eraseLastTextUnit(edited);
        CHECK(edited.empty());
    }
    CHECK_FALSE(encodeGameText("\xFF").ok());
    CHECK_FALSE(encodeGameText("\xF0\x9F\x98\x80").ok());
    setTextEncoding(TextEncoding::Western);
}
#endif
