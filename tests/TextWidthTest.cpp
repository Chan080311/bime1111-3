#include "Util/TextWidth.h"

#include <gtest/gtest.h>

#include <string>
#include <string_view>

namespace {

TEST(TextWidthTest, CountsAsciiWideCombiningAndInvalidBytes) {
    EXPECT_EQ(text::displayWidth("abc"), 3);
    EXPECT_EQ(text::displayWidth("\xE4\xB8\xAD"), 2);
    EXPECT_EQ(text::displayWidth("\xCC\x81"), 0);
    EXPECT_EQ(text::displayWidth("\xFF"), 1);
    EXPECT_EQ(text::displayWidth("e" "\xCC\x81" "\xE4\xB8\xAD" "Z"), 4);
}

TEST(TextWidthTest, ThaiVowelAndToneMarksTakeNoColumn) {
    // "khai" (egg): KHO KHAI, SARA AI MAIMALAI, then MAI EK above the consonant.
    EXPECT_EQ(text::displayWidth("\xE0\xB9\x84\xE0\xB8\x82\xE0\xB9\x88"), 2);
    // SARA I (U+0E34) and MAITAIKHU (U+0E47) sit on the consonant before them.
    EXPECT_EQ(text::displayWidth("\xE0\xB8\x81\xE0\xB8\xB4\xE0\xB8\x81\xE0\xB9\x87"), 2);
    // SARA AM (U+0E33) is a spacing vowel.
    EXPECT_EQ(text::displayWidth("\xE0\xB8\x81\xE0\xB8\xB3"), 2);
}

TEST(TextWidthTest, IgnoresCompleteAnsiCsiSequences) {
    EXPECT_EQ(text::displayWidth("\x1B[2J\x1B[H\x1B[1;97;48;5;198m" "\xE4\xB8\xAD" "\x1B[0m A"), 4);
    EXPECT_EQ(text::displayWidth("\x1B[31"), 3);
}

TEST(TextWidthTest, ReplacesControlsInDisplayText) {
    EXPECT_EQ(text::singleLine("a\t\n\x1B[31m" "\xE4\xB8\xAD"), "a   [31m" "\xE4\xB8\xAD");
}

TEST(TextWidthTest, CountsEachByteOfAnInvalidUtf8Encoding) {
    for (const std::string_view bytes : {
             "\xC0\xAF",          // Overlong two-byte encoding.
             "\xE0\x9F\xBF",      // Overlong three-byte encoding.
             "\xF0\x8F\xBF\xBF",  // Overlong four-byte encoding.
             "\xED\xA0\x80",      // U+D800.
             "\xED\xBF\xBF",      // U+DFFF.
             "\xF4\x90\x80\x80",  // U+110000.
         }) {
        SCOPED_TRACE(::testing::PrintToString(bytes));
        EXPECT_EQ(text::displayWidth(bytes), static_cast<int>(bytes.size()));
        EXPECT_EQ(text::fitWidth(bytes, 1), bytes.substr(0, 1));
    }
}

TEST(TextWidthTest, AcceptsValidUtf8AtEncodingAndScalarValueBoundaries) {
    EXPECT_EQ(text::displayWidth("\xC2\x80"), 0);          // U+0080 is a control.
    EXPECT_EQ(text::displayWidth("\xE0\xA0\x80"), 1);      // U+0800.
    EXPECT_EQ(text::displayWidth("\xF0\x90\x80\x80"), 1);  // U+10000.
    EXPECT_EQ(text::displayWidth("\xED\x9F\xBF"), 1);      // U+D7FF.
    EXPECT_EQ(text::displayWidth("\xEE\x80\x80"), 1);      // U+E000.
    EXPECT_EQ(text::displayWidth("\xF4\x8F\xBF\xBF"), 1);  // U+10FFFF.
}

TEST(TextWidthTest, FitsOnlyCompleteCodePoints) {
    const std::string mixed = "A" "\xE4\xB8\xAD" "B";
    EXPECT_EQ(text::fitWidth(mixed, 0), "");
    EXPECT_EQ(text::fitWidth(mixed, 2), "A");
    EXPECT_EQ(text::fitWidth(mixed, 3), "A" "\xE4\xB8\xAD");
    EXPECT_EQ(text::fitWidth(mixed, 4), mixed);
    EXPECT_EQ(text::fitWidth("e" "\xCC\x81" "Z", 1), "e" "\xCC\x81");
}

TEST(TextWidthTest, PadsOnTheRequestedSideToExactColumnWidths) {
    EXPECT_EQ(text::padRight("abc", 5), "abc  ");
    EXPECT_EQ(text::padLeft("abc", 5), "  abc");

    const std::string mixed = "\xE4\xB8\xAD" "A";
    const std::string right = text::padRight(mixed, 5);
    const std::string left = text::padLeft(mixed, 5);
    EXPECT_EQ(right, "\xE4\xB8\xAD" "A  ");
    EXPECT_EQ(left, "  " "\xE4\xB8\xAD" "A");
    EXPECT_EQ(text::displayWidth(right), 5);
    EXPECT_EQ(text::displayWidth(left), 5);

    const std::string shortRight = text::padRight(mixed, 1);
    const std::string shortLeft = text::padLeft(mixed, 1);
    EXPECT_EQ(shortRight, " ");
    EXPECT_EQ(shortLeft, " ");
    EXPECT_EQ(text::displayWidth(shortRight), 1);
    EXPECT_EQ(text::displayWidth(shortLeft), 1);
}

}  // namespace
