#include "Text.hpp"

namespace openhotline {

f32 textWidth(const Font& font, std::string_view value) {
  f32 width = 0;
  for (const char letter : value) width += font.glyphs.at(letter).advance;
  return width;
}

f32 lineHeight(const Font& font) {
  return static_cast<f32>(font.glyphs.at(' ').source.height);
}

void appendText(std::vector<SpriteDraw>& draws, const Font& font, std::string_view value, const TextPlace& place, u32 color) {
  const auto top = lineHeight(font) * place.alignment.y;
  auto x = -textWidth(font, value) * place.alignment.x;
  for (const char letter : value) {
    const auto& glyph = font.glyphs.at(letter);
    if (letter != ' ') {
      draws.push_back({font.texture, glyph.source, place.anchor, {-x - glyph.offset, top}, place.scale, place.angle, color});
    }
    x += glyph.advance;
  }
}

}
