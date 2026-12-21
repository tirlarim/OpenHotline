#include "Catalog.hpp"
#include "BinaryFile.hpp"
#include "DataChecks.hpp"
#include "catalog_generated.h"
#include "errors/RuntimeError.hpp"
#include <concepts>
#include <map>
#include <memory>

namespace oh::gmx {
namespace {

namespace packed = catalogdata;

// A table with a name for its key, so LookupByKey can search for it.
template<typename Table>
concept NamedTable = requires(const Table& table, const char* name) {
  { table.KeyCompareWithValue(name) } -> std::same_as<i32>;
};

template<NamedTable Table>
using Tables = flatbuffers::Vector<flatbuffers::Offset<Table>>;

template<NamedTable Table>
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
  checkedCatalog(bytes, root_ / file);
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
  for (u32 frame = 0; frame < data.frames(); ++frame) sprite.frames.emplace_back(fmt::format("{}_{}", name, frame));
  const auto relative = [&](const catalogdata::Rect& box) {
    const auto low = glm::vec2(box.x(), box.y()) - origin;
    return CollisionBox{low.x, low.y, low.x + static_cast<f32>(box.width()), low.y + static_cast<f32>(box.height())};
  };
  if (data.shapes()) {
    for (const auto* frame : *data.shapes()) {
      auto& boxes = sprite.shapes.emplace_back();
      if (frame->boxes()) {
        for (const auto* box : *frame->boxes()) boxes.push_back(relative(*box));
      }
    }
  }
  if (data.steady()) {
    auto& boxes = sprite.steady.emplace();
    if (data.steady()->boxes()) {
      for (const auto* box : *data.steady()->boxes()) boxes.push_back(relative(*box));
    }
  }
  return sprite;
}

Font Catalog::font(std::string_view name) const {
  const auto& data = find(catalog(fonts_).fonts(), name);
  Font font{.texture = name, .rise = static_cast<f32>(data.rise())};
  if (data.fallback()) font.fallback = std::make_shared<const Font>(this->font(data.fallback()->string_view()));
  for (const auto* glyph : *data.glyphs()) {
    const auto& source = glyph->source();
    font.glyphs.emplace(glyph->character(), Glyph{{source.x(), source.y(), source.width(), source.height()}, glyph->advance(), glyph->offset()});
  }
  return font;
}

SoundFile Catalog::sound(std::string_view name) const {
  return {root_ / "sounds" / fmt::format("{}.wav", name), find(catalog(sounds_).sounds(), name).volume()};
}

std::filesystem::path Catalog::music(std::string_view name) const {
  return root_ / "music" / fmt::format("{}.m4a", name);
}

Font loadFont(const std::filesystem::path& root, std::string_view name) {
  return Catalog::of(root).font(name);
}

}
