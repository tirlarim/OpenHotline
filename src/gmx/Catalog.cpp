#include "Catalog.hpp"

#include "BinaryFile.hpp"
#include "catalog_generated.h"
#include "errors/RuntimeError.hpp"

#include <map>
#include <memory>
#include <string>

namespace openhotline::gmx {
namespace {

namespace packed = catalogdata;

template<typename Table>
const Table& find(const flatbuffers::Vector<flatbuffers::Offset<Table>>* tables, std::string_view name) {
  const auto* const found = tables->LookupByKey(std::string(name).c_str());
  if (!found) throw RuntimeError("The game catalog has no {}", name);
  return *found;
}

std::string packedPath(std::filesystem::path file, const std::filesystem::path& root) {
  if (file.extension() == ".png") file.replace_extension(".ktx2");
  return file.lexically_relative(root).generic_string();
}

}

Catalog::Catalog(std::filesystem::path root) : root_(std::move(root)), bytes_(readBinaryFile(root_ / fileName)) {
  flatbuffers::Verifier verifier(bytes_.data(), bytes_.size());
  if (!packed::VerifyCatalogBuffer(verifier)) throw RuntimeError("Invalid game catalog: {}", (root_ / fileName).string());
}

const Catalog* Catalog::of(const std::filesystem::path& root) {
  static std::map<std::filesystem::path, std::unique_ptr<const Catalog>> opened;
  auto [entry, added] = opened.try_emplace(root);
  if (added && std::filesystem::is_regular_file(root / fileName)) entry->second.reset(new Catalog(root));
  return entry->second.get();
}

Object Catalog::object(std::string_view name) const {
  const auto& data = find(packed::GetCatalog(bytes_.data())->objects(), name);
  return {data.sprite()->str(), data.mask()->str(), data.parent()->str(), data.depth(), data.visible(), data.solid()};
}

Sprite Catalog::sprite(std::string_view name) const {
  const auto& data = find(packed::GetCatalog(bytes_.data())->sprites(), name);
  const auto& source = *data.source();
  const auto& mask = *data.mask();
  Sprite sprite{{}, {source.x(), source.y(), source.width(), source.height()}, {data.origin()->x(), data.origin()->y()},
                {mask.left(), mask.top(), mask.right(), mask.bottom()}};
  sprite.frames.reserve(data.frames()->size());
  for (const auto* frame : *data.frames()) sprite.frames.push_back(root_ / frame->string_view());
  return sprite;
}

std::filesystem::path Catalog::background(std::string_view name) const {
  return root_ / find(packed::GetCatalog(bytes_.data())->backgrounds(), name).texture()->string_view();
}

Font Catalog::font(std::string_view name) const {
  const auto& data = find(packed::GetCatalog(bytes_.data())->fonts(), name);
  Font font{root_ / data.texture()->string_view(), {}};
  for (const auto* glyph : *data.glyphs()) {
    const auto& source = glyph->source();
    font.glyphs.emplace_hint(font.glyphs.end(), glyph->character(),
                             Glyph{{source.x(), source.y(), source.width(), source.height()}, glyph->advance(), glyph->offset()});
  }
  return font;
}

SoundFile Catalog::sound(std::string_view name) const {
  const auto& data = find(packed::GetCatalog(bytes_.data())->sounds(), name);
  return {root_ / data.file()->string_view(), data.volume()};
}

std::vector<std::filesystem::path> Catalog::textures() const {
  const auto& data = *packed::GetCatalog(bytes_.data());
  std::vector<std::filesystem::path> textures;
  for (const auto* sprite : *data.sprites()) {
    for (const auto* frame : *sprite->frames()) textures.push_back(root_ / frame->string_view());
  }
  for (const auto* background : *data.backgrounds()) textures.push_back(root_ / background->texture()->string_view());
  for (const auto* font : *data.fonts()) textures.push_back(root_ / font->texture()->string_view());
  return textures;
}

std::vector<u8> packCatalog(const Definitions& definitions, const std::filesystem::path& root) {
  // The maps are in the order of the names, which LookupByKey needs.
  packed::CatalogT catalog;
  for (const auto& [name, object] : definitions.objects) {
    auto& entry = *catalog.objects.emplace_back(std::make_unique<packed::ObjectT>());
    entry.name = name;
    entry.sprite = object.sprite;
    entry.mask = object.mask;
    entry.parent = object.parent;
    entry.depth = object.depth;
    entry.visible = object.visible;
    entry.solid = object.solid;
  }
  for (const auto& [name, sprite] : definitions.sprites) {
    auto& entry = *catalog.sprites.emplace_back(std::make_unique<packed::SpriteT>());
    entry.name = name;
    entry.source = std::make_unique<packed::Rect>(sprite.source.x, sprite.source.y, sprite.source.width, sprite.source.height);
    entry.origin = std::make_unique<packed::Point>(sprite.origin.x, sprite.origin.y);
    entry.mask = std::make_unique<packed::Box>(sprite.mask.left, sprite.mask.top, sprite.mask.right, sprite.mask.bottom);
    for (const auto& frame : sprite.frames) entry.frames.push_back(packedPath(frame, root));
  }
  for (const auto& [name, texture] : definitions.backgrounds) {
    auto& entry = *catalog.backgrounds.emplace_back(std::make_unique<packed::BackgroundT>());
    entry.name = name;
    entry.texture = packedPath(texture, root);
  }
  for (const auto& [name, font] : definitions.fonts) {
    auto& entry = *catalog.fonts.emplace_back(std::make_unique<packed::FontT>());
    entry.name = name;
    entry.texture = packedPath(font.texture, root);
    for (const auto& [character, glyph] : font.glyphs) {
      const auto& source = glyph.source;
      entry.glyphs.emplace_back(character, packed::Rect{source.x, source.y, source.width, source.height}, glyph.advance, glyph.offset);
    }
  }
  for (const auto& [name, sound] : definitions.sounds) {
    auto& entry = *catalog.sounds.emplace_back(std::make_unique<packed::SoundT>());
    entry.name = name;
    entry.file = packedPath(sound.file, root);
    entry.volume = sound.volume;
  }
  flatbuffers::FlatBufferBuilder builder;
  packed::FinishCatalogBuffer(builder, packed::Catalog::Pack(builder, &catalog));
  return {builder.GetBufferPointer(), builder.GetBufferPointer() + builder.GetSize()};
}

}
