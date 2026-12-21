#include "scene/Text.hpp"
#include <types/types.h>
#include <gtest/gtest.h>

namespace oh::test {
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
  // A lost first byte, two cut letters, a letter with too many bytes, and half of a pair from UTF-16.
  for (const std::string_view text : {"\xb6", "\xd0", "\xe2\x80", "\xc0\x80", "\xed\xa0\x80"}) {
    for (auto rest = text; !rest.empty();) {
      const auto before = rest.size();
      EXPECT_EQ(takeLetter(rest), '?');
      EXPECT_LT(rest.size(), before);
    }
  }
  std::string_view text = "\xd0" "A";
  EXPECT_EQ(takeLetter(text), '?');
  EXPECT_EQ(takeLetter(text), 'A');
}

TEST(TextTest, UpperCaseKnowsMoreThanEnglish) {
  EXPECT_EQ(upperCase("hold {look} - 5x"), "HOLD {LOOK} - 5X");
  EXPECT_EQ(upperCase("ёлка, щётка – ça łódź"), "ЁЛКА, ЩЁТКА – ÇA ŁÓDŹ");
}

TEST(TextTest, ValuesReplaceTheirNames) {
  EXPECT_EQ(withValue("{points}/{par}pts", "points", 120), "120/{par}pts");
  EXPECT_EQ(withValue("{key}, {key}", "key", "{key}"), "{key}, {key}") << "A value is not searched again";
  EXPECT_EQ(withValue("no names", "key", "R"), "no names");
}

TEST(TextTest, DrawsOneGlyphForEachLetter) {
  const auto font = fontWith(U" ?AЖЯ");
  EXPECT_EQ(textWidth(font, "AЖ Я"), 3 + 4 + 1 + 5);
  std::vector<SpriteDraw> draws;
  appendText(draws, font, "AЖ Я", {}, 0xffffffff);
  EXPECT_EQ(draws.size(), 3u) << "The space has no picture";
  EXPECT_EQ(textWidth(font, "Ю"), 2) << "The question mark stands for a missing letter";
}

TEST(TextTest, TextWithAMissingLetterUsesTheOtherFont) {
  auto font = fontWith(U" ?A=");
  font.texture = "english";
  auto other = fontWith(U" AЖ");
  other.texture = "international";
  font.fallback = std::make_shared<const Font>(other);
  const auto textures = [&](std::string_view text) {
    std::vector<SpriteDraw> draws;
    appendText(draws, font, text, {}, 0xffffffff);
    std::string names;
    for (const auto& draw : draws) names += draw.texture.string().front();
    return names;
  };
  EXPECT_EQ(textures("A A"), "ee");
  EXPECT_EQ(textures("AЖ A"), "iii") << "One text has one font";
  EXPECT_EQ(textures("Ж=Ю"), "iee") << "The first font helps out with signs, and a question mark stands for the rest";
  EXPECT_EQ(textWidth(font, "AЖ "), 2 + 3 + 1);
  other.rise = 2;
  font.fallback = std::make_shared<const Font>(other);
  std::vector<SpriteDraw> draws;
  appendText(draws, font, "Ж", {}, 0xffffffff);
  EXPECT_EQ(draws.front().origin.y, 2) << "The accents lie above the line";
  EXPECT_EQ(&font.covering("A"), &font);
  EXPECT_EQ(&font.covering("Ж"), font.fallback.get());
}

TEST(TextTest, FallbacksFormAChain) {
  auto font = fontWith(U" ?1");
  font.texture = "english";
  auto international = fontWith(U" 1Ж");
  international.texture = "international";
  auto first = fontWith(U" あ");
  first.texture = "japanese";
  auto second = fontWith(U" 字");
  second.texture = "kanji";
  first.fallback = std::make_shared<const Font>(second);
  international.fallback = std::make_shared<const Font>(first);
  font.fallback = std::make_shared<const Font>(international);
  const auto textures = [&](std::string_view text) {
    std::vector<SpriteDraw> draws;
    appendText(draws, font, text, {}, 0xffffffff);
    std::string names;
    for (const auto& draw : draws) names += draw.texture.string().front();
    return names;
  };
  EXPECT_EQ(textures("あ"), "j") << "The first font that has all letters";
  EXPECT_EQ(textures("1あ字Ю"), "ijke") << "The first fallback, then the others, then a question mark";
  EXPECT_EQ(&font.covering("字"), font.fallback->fallback->fallback.get());
  EXPECT_EQ(&font.covering("あ字"), font.fallback.get()) << "No font has both";
}

}
}
