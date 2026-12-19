#include "Fonts.hpp"

#include "AssetFiles.hpp"
#include "GmxXml.hpp"

namespace openhotline::gmx {

Font loadFont(const std::filesystem::path& root, std::string_view name) {
  const auto directory = root / "fonts";
  auto* definition = readXML(resourcePath(directory, name, ".font.gmx"), @"font");
  Font font;
  font.texture = directory / localPath(text(field(definition, @"image")));
  recordAssetFile(font.texture, AssetUse::ExactPixels);
  auto* glyphs = [[definition elementsForName:@"glyphs"] firstObject];
  for (NSXMLElement* glyph in [glyphs elementsForName:@"glyph"]) {
    const PixelRect source{number<i32>(attribute(glyph, @"x")), number<i32>(attribute(glyph, @"y")),
                           number<i32>(attribute(glyph, @"w")), number<i32>(attribute(glyph, @"h"))};
    font.glyphs.emplace(number<i32>(attribute(glyph, @"character")),
                        Glyph{source, number<f32>(attribute(glyph, @"shift")), number<f32>(attribute(glyph, @"offset"))});
  }
  return font;
}

}
