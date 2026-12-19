#pragma once

#include "GmxScene.hpp"

#include <types/types.h>

#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace openhotline {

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

  // A question mark stands for a letter that the font does not have.
  const Glyph& glyph(i32 letter) const;
};

// The anchor is the point of the text at the alignment, from (0, 0) for its top-left corner to (1, 1).
struct TextPlace {
  glm::vec2 anchor;
  glm::vec2 alignment{0, 0};
  glm::vec2 scale{1, 1};
  f32 angle = 0;
};

// All texts are UTF-8, so a letter can have several bytes. Takes the first code point off the text.
// A damaged byte becomes a question mark.
i32 takeLetter(std::string_view& text);
// The letters one by one, for effects that move each of them.
std::vector<std::string_view> splitLetters(std::string_view text);
std::string upperCase(std::string_view text);
// Replaces every {name} with the value.
std::string withValue(std::string_view text, std::string_view name, std::string_view value);
std::string withValue(std::string_view text, std::string_view name, i64 value);

f32 textWidth(const Font& font, std::string_view value);
f32 lineHeight(const Font& font);
void appendText(std::vector<SpriteDraw>& draws, const Font& font, std::string_view value, const TextPlace& place, u32 color);

}
