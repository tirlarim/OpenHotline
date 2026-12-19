#pragma once

#include "GmxScene.hpp"

#include <types/types.h>

#include <map>
#include <string_view>

namespace openhotline {

struct Glyph {
  PixelRect source;
  f32 advance;
  f32 offset;
};

// A GMX bitmap font with the printable ASCII characters.
struct Font {
  std::filesystem::path texture;
  std::map<i32, Glyph> glyphs;
};

// The anchor is the point of the text at the alignment, from (0, 0) for its top-left corner to (1, 1).
struct TextPlace {
  glm::vec2 anchor;
  glm::vec2 alignment{0, 0};
  glm::vec2 scale{1, 1};
  f32 angle = 0;
};

f32 textWidth(const Font& font, std::string_view value);
f32 lineHeight(const Font& font);
void appendText(std::vector<SpriteDraw>& draws, const Font& font, std::string_view value, const TextPlace& place, u32 color);

}
