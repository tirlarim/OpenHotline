#include "Text.hpp"

#include <bit>
#include <cwctype>
#include <xlocale.h>

namespace openhotline {
namespace {

void appendLetter(std::string& text, u32 letter) {
  if (letter < 0x80) {
    text += static_cast<char>(letter);
    return;
  }
  const u32 following = letter < 0x800 ? 1 : letter < 0x10000 ? 2 : 3;
  // The first byte begins with one set bit for each byte of the letter.
  text += static_cast<char>((0xf00U >> (following + 1) & 0xffU) | letter >> (6 * following));
  for (auto index = following; index-- > 0;) text += static_cast<char>(0x80U | (letter >> (6 * index) & 0x3fU));
}

struct FoundGlyph {
  const Font& font;
  const Glyph& glyph;
};

// Some keys have signs that the fallback does not have. A question mark stands for a letter that is in neither font.
FoundGlyph find(const Font& covering, const Font& font, i32 letter) {
  for (const auto* const source : {&covering, &font}) {
    if (const auto glyph = source->glyphs.find(letter); glyph != source->glyphs.end()) return {*source, glyph->second};
  }
  return {font, font.glyphs.at('?')};
}

}

const Font& Font::covering(std::string_view text) const {
  if (!fallback) return *this;
  while (!text.empty()) {
    if (!glyphs.contains(takeLetter(text))) return *fallback;
  }
  return *this;
}

i32 takeLetter(std::string_view& text) {
  const auto first = static_cast<u8>(text.front());
  text.remove_prefix(1);
  if (first < 0x80) return first;
  const auto length = static_cast<usize>(std::countl_one(first));
  if (length < 2 || length > 4 || text.size() < length - 1) return '?';
  auto letter = static_cast<u32>(first) & (0x7fU >> length);
  for (usize index = 0; index < length - 1; ++index) {
    const auto byte = static_cast<u8>(text[index]);
    if (byte >> 6 != 0b10) return '?';
    letter = letter << 6 | (byte & 0x3fU);
  }
  text.remove_prefix(length - 1);
  return static_cast<i32>(letter);
}

std::vector<std::string_view> splitLetters(std::string_view text) {
  std::vector<std::string_view> letters;
  while (!text.empty()) {
    auto rest = text;
    takeLetter(rest);
    letters.push_back(text.substr(0, text.size() - rest.size()));
    text = rest;
  }
  return letters;
}

std::string upperCase(std::string_view text) {
  // The "C" locale of the app knows only the letters of ASCII.
  static const locale_t unicode = newlocale(LC_CTYPE_MASK, "UTF-8", nullptr);
  std::string result;
  result.reserve(text.size());
  while (!text.empty()) appendLetter(result, static_cast<u32>(towupper_l(takeLetter(text), unicode)));
  return result;
}

std::string withValue(std::string_view text, std::string_view name, std::string_view value) {
  std::string result(text);
  const auto token = fmt::format("{{{}}}", name);
  for (auto at = result.find(token); at != result.npos; at = result.find(token, at + value.size())) result.replace(at, token.size(), value);
  return result;
}

std::string withValue(std::string_view text, std::string_view name, i64 value) {
  return withValue(text, name, std::to_string(value));
}

f32 textWidth(const Font& font, std::string_view value) {
  const auto& covering = font.covering(value);
  f32 width = 0;
  while (!value.empty()) width += find(covering, font, takeLetter(value)).glyph.advance;
  return width;
}

f32 lineHeight(const Font& font) {
  return static_cast<f32>(font.glyphs.at(' ').source.height);
}

void appendText(std::vector<SpriteDraw>& draws, const Font& font, std::string_view value, const TextPlace& place, u32 color) {
  const auto top = lineHeight(font) * place.alignment.y;
  const auto& covering = font.covering(value);
  auto x = -textWidth(font, value) * place.alignment.x;
  while (!value.empty()) {
    const auto letter = takeLetter(value);
    const auto& [source, glyph] = find(covering, font, letter);
    if (letter != ' ') {
      draws.push_back({source.texture, glyph.source, place.anchor, {-x - glyph.offset, top + source.rise}, place.scale, place.angle, color});
    }
    x += glyph.advance;
  }
}

}
