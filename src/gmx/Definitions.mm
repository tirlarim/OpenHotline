#include "Definitions.hpp"

#include "AssetFiles.hpp"
#include "Catalog.hpp"
#include "GmxXml.hpp"

namespace openhotline::gmx {
namespace {

Object importObject(const std::filesystem::path& root, std::string_view name) {
  auto* object = readXML(resourcePath(root / "objects", name, ".object.gmx"), @"object");
  return {text(field(object, @"spriteName")), text(field(object, @"maskName")), text(field(object, @"parentName")),
          number<i32>(field(object, @"depth")), number<i32>(field(object, @"visible"), 1) != 0,
          number<i32>(field(object, @"solid")) != 0};
}

Sprite importSprite(const std::filesystem::path& root, std::string_view name) {
  const auto directory = root / "sprites";
  auto* sprite = readXML(resourcePath(directory, name, ".sprite.gmx"), @"sprite");
  Sprite result;
  result.source = {0, 0, number<i32>(field(sprite, @"width")), number<i32>(field(sprite, @"height"))};
  auto* originY = field(sprite, @"yorigin");
  if (!originY) originY = field(sprite, @"yorig");
  result.origin = {number<f32>(field(sprite, @"xorig")), number<f32>(originY)};
  if (result.source.width <= 0 || result.source.height <= 0) {
    throw RuntimeError("Invalid GMX sprite dimensions: {}", name);
  }
  result.mask = {
      number<f32>(field(sprite, @"bbox_left")) - result.origin.x,
      number<f32>(field(sprite, @"bbox_top")) - result.origin.y,
      number<f32>(field(sprite, @"bbox_right"), static_cast<f32>(result.source.width - 1)) + 1 - result.origin.x,
      number<f32>(field(sprite, @"bbox_bottom"), static_cast<f32>(result.source.height - 1)) + 1 - result.origin.y
  };

  auto* frames = [[sprite elementsForName:@"frames"] firstObject];
  for (NSXMLElement* frame in [frames elementsForName:@"frame"]) {
    if (number<usize>(attribute(frame, @"index")) != result.frames.size()) {
      throw RuntimeError("The frames of the GMX sprite {} are out of order", name);
    }
    result.frames.push_back(directory / localPath(text(frame.stringValue)));
  }
  return result;
}

std::filesystem::path importBackground(const std::filesystem::path& root, std::string_view name) {
  const auto directory = root / "background";
  auto* xml = readXML(resourcePath(directory, name, ".background.gmx"), @"background");
  return directory / localPath(text(field(xml, @"data")));
}

Font importFont(const std::filesystem::path& root, std::string_view name) {
  const auto directory = root / "fonts";
  auto* definition = readXML(resourcePath(directory, name, ".font.gmx"), @"font");
  Font font;
  font.texture = directory / localPath(text(field(definition, @"image")));
  auto* glyphs = [[definition elementsForName:@"glyphs"] firstObject];
  for (NSXMLElement* glyph in [glyphs elementsForName:@"glyph"]) {
    const PixelRect source{number<i32>(attribute(glyph, @"x")), number<i32>(attribute(glyph, @"y")),
                           number<i32>(attribute(glyph, @"w")), number<i32>(attribute(glyph, @"h"))};
    font.glyphs.emplace(number<i32>(attribute(glyph, @"character")),
                        Glyph{source, number<f32>(attribute(glyph, @"shift")), number<f32>(attribute(glyph, @"offset"))});
  }
  return font;
}

SoundFile importSound(const std::filesystem::path& root, std::string_view name) {
  const auto directory = root / "sound";
  auto* xml = readXML(resourcePath(directory, name, ".sound.gmx"), @"sound");
  auto* volume = [[xml elementsForName:@"volume"] firstObject];
  return {directory / "audio" / localPath(text(field(xml, @"data"))), number<f32>(field(volume, @"volume"), 1)};
}

// Reads the catalog of a packed game, or else the XML file. The asset packer collects what the loaders read from XML.
template<typename T>
T read(const std::filesystem::path& root, std::string_view name, T (Catalog::*packed)(std::string_view) const,
       T (*import)(const std::filesystem::path&, std::string_view), std::map<std::string, T> Definitions::*collected) {
  if (const auto* const catalog = Catalog::of(root)) return (catalog->*packed)(name);
  @autoreleasepool {
    auto definition = import(root, name);
    if (auto* const assets = AssetFiles::current()) (assets->definitions.*collected).insert_or_assign(std::string(name), definition);
    return definition;
  }
}

}

Object readObject(const std::filesystem::path& root, std::string_view name) {
  return read(root, name, &Catalog::object, &importObject, &Definitions::objects);
}

Sprite readSprite(const std::filesystem::path& root, std::string_view name) {
  return read(root, name, &Catalog::sprite, &importSprite, &Definitions::sprites);
}

std::filesystem::path readBackground(const std::filesystem::path& root, std::string_view name) {
  return read(root, name, &Catalog::background, &importBackground, &Definitions::backgrounds);
}

Font loadFont(const std::filesystem::path& root, std::string_view name) {
  return read(root, name, &Catalog::font, &importFont, &Definitions::fonts);
}

SoundFile readSound(const std::filesystem::path& root, std::string_view name) {
  return read(root, name, &Catalog::sound, &importSound, &Definitions::sounds);
}

}
