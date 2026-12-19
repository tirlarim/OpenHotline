#include "scene/Text.hpp"

#include <types/types.h>

#include <gtest/gtest.h>

namespace openhotline::test {
namespace {

// Every letter is as wide as its place in the list.
Font fontWith(std::u32string_view letters) {
  Font font;
  for (const auto letter : letters) {
    font.glyphs.emplace(static_cast<i32>(letter), Glyph{{0, 0, 8, 12}, static_cast<f32>(font.glyphs.size() + 1), 0});
  }
  return font;
}

TEST(TextTest, SplitsLettersOfEveryLength) {
  EXPECT_EQ(splitLetters("Aж–😀"), (std::vector<std::string_view>{"A", "ж", "–", "😀"}));
  std::string_view text = "Aж–😀";
  for (const i32 letter : {0x41, 0x436, 0x2013, 0x1f600}) EXPECT_EQ(takeLetter(text), letter);
  EXPECT_TRUE(text.empty());
  EXPECT_TRUE(splitLetters("").empty());
}

TEST(TextTest, DamagedBytesBecomeQuestionMarks) {
  // A lost first byte, a cut letter, and a letter that ends too early.
  for (const std::string_view text : {"\xb6", "\xd0", "\xe2\x80"}) {
    auto rest = text;
    EXPECT_EQ(takeLetter(rest), '?');
    EXPECT_EQ(rest.size(), text.size() - 1);
  }
  std::string_view text = "\xd0" "A";
  EXPECT_EQ(takeLetter(text), '?');
  EXPECT_EQ(takeLetter(text), 'A');
}

TEST(TextTest, UpperCaseKnowsMoreThanEnglish) {
  EXPECT_EQ(upperCase("hold {look} - 5x"), "HOLD {LOOK} - 5X");
  EXPECT_EQ(upperCase("ёлка, щётка – ça łódź"), "ЁЛКА, ЩЁТКА – ÇA ŁÓDŹ");
}

TEST(TextTest, DrawsOneGlyphForEachLetter) {
  const auto font = fontWith(U" ?AЖЯ");
  EXPECT_EQ(textWidth(font, "AЖ Я"), 3 + 4 + 1 + 5);
  std::vector<SpriteDraw> draws;
  appendText(draws, font, "AЖ Я", {}, 0xffffffff);
  EXPECT_EQ(draws.size(), 3u) << "The space has no picture";
  EXPECT_EQ(textWidth(font, "Ю"), 2) << "The question mark stands for a missing letter";
}

}
}
