#pragma once
#include "GmxScene.hpp"
#include <types/types.h>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace oh {

struct Glyph {
  PixelRect source;
  f32 advance;
  f32 offset;
};

// A bitmap font. The fonts of GMX have the printable ASCII characters.
struct Font {
  std::filesystem::path texture;
  // By Unicode code point.
  std::map<i32, Glyph> glyphs;

  // The pictures of the letters begin this far above the line.
  f32 rise = 0;
  // The fonts of GMX know only English. This one has the letters of other alphabets and is as high. It can have a
  // fallback of its own, for the Japanese letters, which need more than one picture.
  std::shared_ptr<const Font> fallback;

  // The font for the whole text: this one, or the first fallback that has all its letters. Effects that move single
  // letters need it, because every letter has to come from the same font. A text that no font covers, such as Japanese
  // with digits, takes the first fallback and the missing letters from the others.
  const Font& covering(std::string_view text) const;
};

// The anchor is the point of the text at the alignment, from (0, 0) for its top-left corner to (1, 1).
struct TextPlace {
  glm::vec2 anchor;
  glm::vec2 alignment{0, 0};
  glm::vec2 scale{1, 1};
  f32 angle = 0;
};

// All texts are UTF-8, so a letter can have several bytes. Takes the first code point off the text.
// Damaged bytes become question marks.
i32 takeLetter(std::string_view& text);
// The letters one by one, for effects that move each of them.
std::vector<std::string_view> splitLetters(std::string_view text);
std::string upperCase(std::string_view text);
// Replaces every {name} with the value.
std::string withValue(std::string_view text, std::string_view name, std::string_view value);
std::string withValue(std::string_view text, std::string_view name, i64 value);

// One name on each line, with "&" before the last one of several.
std::vector<std::string> nameLines(std::vector<std::string> names);
f32 textWidth(const Font& font, std::string_view value);
f32 lineHeight(const Font& font);
void appendText(std::vector<SpriteDraw>& draws, const Font& font, std::string_view value, const TextPlace& place, u32 color);

}
