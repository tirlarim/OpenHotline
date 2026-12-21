#include "Text.hpp"
#include <absl/strings/str_replace.h>
#include <unicode/uchar.h>
#include <unicode/utf8.h>
#include <array>

namespace oh {
namespace {

struct FoundGlyph {
  const Font& font;
  const Glyph& glyph;
};

bool hasAll(const Font& font, std::string_view text) {
  while (!text.empty()) {
    if (!font.glyphs.contains(takeLetter(text))) return false;
  }
  return true;
}

// Some keys have signs that the fallbacks do not have, and a Japanese text keeps its digits in the first fallback. A
// question mark stands for a letter that is in none of the fonts.
FoundGlyph find(const Font& covering, const Font& font, i32 letter) {
  if (const auto glyph = covering.glyphs.find(letter); glyph != covering.glyphs.end()) return {covering, glyph->second};
  for (const auto* source = &font; source; source = source->fallback.get()) {
    if (const auto glyph = source->glyphs.find(letter); glyph != source->glyphs.end()) return {*source, glyph->second};
  }
  return {font, font.glyphs.at('?')};
}

}

const Font& Font::covering(std::string_view text) const {
  if (!fallback || hasAll(*this, text)) return *this;
  for (const auto* other = fallback.get(); other; other = other->fallback.get()) {
    if (hasAll(*other, text)) return *other;
  }
  return *fallback;
}

i32 takeLetter(std::string_view& text) {
  i32 length = 0;
  UChar32 letter = 0;
  U8_NEXT(text.data(), length, static_cast<i32>(text.size()), letter);
  text.remove_prefix(static_cast<usize>(length));
  return letter < 0 ? '?' : letter;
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
  std::string result;
  result.reserve(text.size());
  while (!text.empty()) {
    std::array<char, U8_MAX_LENGTH> bytes{};
    i32 length = 0;
    U8_APPEND_UNSAFE(bytes.data(), length, u_toupper(takeLetter(text)));
    result.append(bytes.data(), static_cast<usize>(length));
  }
  return result;
}

std::string withValue(std::string_view text, std::string_view name, std::string_view value) {
  return absl::StrReplaceAll(text, {{fmt::format("{{{}}}", name), value}});
}

std::string withValue(std::string_view text, std::string_view name, i64 value) {
  return withValue(text, name, std::to_string(value));
}

std::vector<std::string> nameLines(std::vector<std::string> names) {
  if (names.size() > 1) names.back().insert(0, "& ");
  return names;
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
