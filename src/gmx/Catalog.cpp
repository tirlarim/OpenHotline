#include "Catalog.hpp"

#include "BinaryFile.hpp"
#include "catalog_generated.h"
#include "errors/RuntimeError.hpp"

#include <map>
#include <memory>

namespace openhotline::gmx {
namespace {

namespace packed = catalogdata;

template<typename Table>
using Tables = flatbuffers::Vector<flatbuffers::Offset<Table>>;

template<typename Table>
const Table& find(const Tables<Table>* tables, std::string_view name) {
  const auto* const found = tables ? tables->LookupByKey(std::string(name).c_str()) : nullptr;
  if (!found) throw RuntimeError("The game has no {}. Add it to the JSON files in resources/.", name);
  return *found;
}

const packed::Catalog& catalog(const std::vector<u8>& bytes) {
  return *packed::GetCatalog(bytes.data());
}

std::string text(const flatbuffers::String* value) {
  return value ? value->str() : std::string{};
}

}

Catalog::Catalog(std::filesystem::path root)
    : root_(std::move(root)), sprites_(read("sprites.bin")), objects_(read("objects.bin")), fonts_(read("fonts.bin")),
      sounds_(read("sounds.bin")) {}

std::vector<u8> Catalog::read(std::string_view file) const {
  auto bytes = readBinaryFile(root_ / file);
  flatbuffers::Verifier verifier(bytes.data(), bytes.size());
  if (!packed::VerifyCatalogBuffer(verifier)) throw RuntimeError("Invalid game catalog: {}", (root_ / file).string());
  return bytes;
}

const Catalog& Catalog::of(const std::filesystem::path& root) {
  static std::map<std::filesystem::path, std::unique_ptr<const Catalog>> opened;
  auto& catalog = opened[root];
  if (!catalog) catalog.reset(new Catalog(root));
  return *catalog;
}

Object Catalog::object(std::string_view name) const {
  const auto& data = find(catalog(objects_).objects(), name);
  return {text(data.sprite()), text(data.mask()), text(data.parent()), data.depth(), data.visible(), data.solid()};
}

Sprite Catalog::sprite(std::string_view name) const {
  const auto& data = find(catalog(sprites_).sprites(), name);
  const glm::vec2 origin(data.origin()->x(), data.origin()->y());
  const glm::vec2 corner(data.mask()->x(), data.mask()->y());
  const glm::vec2 size(data.mask()->width(), data.mask()->height());
  const auto start = corner - origin;
  const auto end = start + size;
  Sprite sprite{{}, {0, 0, data.size()->width(), data.size()->height()}, origin, {start.x, start.y, end.x, end.y}};
  sprite.frames.reserve(data.frames());
  for (u32 frame = 0; frame < data.frames(); ++frame) sprite.frames.push_back(root_ / "sprites" / fmt::format("{}_{}.ktx2", name, frame));
  return sprite;
}

Font Catalog::font(std::string_view name) const {
  const auto& data = find(catalog(fonts_).fonts(), name);
  Font font{root_ / "fonts" / fmt::format("{}.ktx2", name), {}};
  for (const auto* glyph : *data.glyphs()) {
    const auto& source = glyph->source();
    font.glyphs.emplace(glyph->character(), Glyph{{source.x(), source.y(), source.width(), source.height()}, glyph->advance(), glyph->offset()});
  }
  return font;
}

SoundFile Catalog::sound(std::string_view name) const {
  return {root_ / "sounds" / fmt::format("{}.wav", name), find(catalog(sounds_).sounds(), name).volume()};
}

std::filesystem::path Catalog::tileset(std::string_view name) const {
  return root_ / "tilesets" / fmt::format("{}.ktx2", name);
}

std::filesystem::path Catalog::music(std::string_view name) const {
  return root_ / "music" / fmt::format("{}.ogg", name);
}

std::vector<std::filesystem::path> Catalog::textures() const {
  std::vector<std::filesystem::path> textures;
  for (const auto* data : *catalog(sprites_).sprites()) {
    auto frames = sprite(data->name()->string_view()).frames;
    textures.insert(textures.end(), std::make_move_iterator(frames.begin()), std::make_move_iterator(frames.end()));
  }
  for (const auto* data : *catalog(fonts_).fonts()) textures.push_back(root_ / "fonts" / fmt::format("{}.ktx2", data->name()->string_view()));
  for (const auto& image : std::filesystem::directory_iterator(root_ / "tilesets")) textures.push_back(image.path());
  return textures;
}

Font loadFont(const std::filesystem::path& root, std::string_view name) {
  return Catalog::of(root).font(name);
}

}
