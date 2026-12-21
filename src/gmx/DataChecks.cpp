#include "DataChecks.hpp"
#include "errors/RuntimeError.hpp"
#include <algorithm>
#include <cmath>
#include <string>
#include <string_view>

namespace oh::gmx {
namespace {

// FlatBuffers checks the structure of a file, but its schemas have no limits for the values. Only the game knows them, so
// they are here. Each is several times as large as the largest value in resources/.
constexpr i32 pictureLimit = 4'096;
// The international font and the pages of the Japanese one.
constexpr i32 fallbackLimit = 8;
constexpr u32 frameLimit = 1'000;
constexpr usize allFramesLimit = 100'000;
constexpr i32 ancestorLimit = 32;
constexpr i32 roomLimit = 8'192;
constexpr f32 placeLimit = 32'768;
constexpr f32 scaleLimit = 256;
constexpr f32 angleLimit = 36'000;
constexpr usize tileLimit = 50'000;
constexpr usize placementLimit = 5'000;

class Checks {
public:
  Checks(std::string_view kind, const std::filesystem::path& path) : kind_(kind), path_(path) {}

  // The name says what is wrong, such as a sprite.
  void expect(bool right, std::string_view what, std::string_view name) const {
    if (!right) throw RuntimeError("Invalid {} {}: {} of {}", kind_, path_.string(), what, name);
  }
  // NaN is not inside of any limit.
  void expectWithin(f32 value, f32 limit, std::string_view what, std::string_view name) const {
    expect(std::abs(value) <= limit, what, name);
  }
  // Names become names of files, so they must not lead to another directory.
  std::string_view name(const flatbuffers::String* value) const {
    const auto name = value ? value->string_view() : std::string_view{};
    expect(!name.empty() && name.size() <= 128 && name.find_first_of(std::string_view("/\\\0", 3)) == name.npos && !name.starts_with('.'), "the name", name);
    return name;
  }
  void optionalName(const flatbuffers::String* value) const {
    if (value && value->size() > 0) name(value);
  }

private:
  std::string_view kind_;
  const std::filesystem::path& path_;
};

bool isSize(i32 width, i32 height, i32 limit) { return width > 0 && height > 0 && width <= limit && height <= limit; }

// A part of a picture. Only a letter without pixels may be empty.
bool isPart(i32 x, i32 y, i32 width, i32 height) {
  const auto inside = [](i32 value) { return value >= 0 && value <= pictureLimit; };
  return inside(x) && inside(y) && inside(width) && inside(height);
}

void checkSprites(const Checks& checks, const catalogdata::Catalog& catalog) {
  if (!catalog.sprites()) return;
  usize frames = 0;
  for (const auto* sprite : *catalog.sprites()) {
    const auto name = checks.name(sprite->name());
    const auto& origin = *sprite->origin();
    const auto& mask = *sprite->mask();
    checks.expect(isSize(sprite->size()->width(), sprite->size()->height(), pictureLimit), "the size", name);
    checks.expect(std::abs(static_cast<f32>(origin.x())) <= pictureLimit && std::abs(static_cast<f32>(origin.y())) <= pictureLimit, "the origin", name);
    checks.expect(isPart(mask.x(), mask.y(), mask.width(), mask.height()) && mask.width() > 0 && mask.height() > 0, "the mask", name);
    checks.expect(sprite->frames() > 0 && sprite->frames() <= frameLimit, "the number of frames", name);
    const auto inside = [&](const catalogdata::Rect* box) {
      return box->width() > 0 && box->height() > 0 && box->x() >= mask.x() && box->y() >= mask.y() &&
             box->x() + box->width() <= mask.x() + mask.width() && box->y() + box->height() <= mask.y() + mask.height();
    };
    if (sprite->shapes()) {
      checks.expect(sprite->precise() && sprite->shapes()->size() == sprite->frames() && std::ranges::all_of(*sprite->shapes(), [&](const catalogdata::FrameShape* frame) {
        return !frame->boxes() || std::ranges::all_of(*frame->boxes(), inside);
      }), "the shapes inside the mask", name);
    }
    if (sprite->steady()) {
      checks.expect(sprite->precise() && (!sprite->steady()->boxes() || std::ranges::all_of(*sprite->steady()->boxes(), inside)), "the steady shape inside the mask", name);
    }
    frames += sprite->frames();
    checks.expect(frames <= allFramesLimit, "the number of all frames at the sprite", name);
  }
}

void checkObjects(const Checks& checks, const catalogdata::Catalog& catalog) {
  if (!catalog.objects()) return;
  for (const auto* object : *catalog.objects()) {
    const auto name = checks.name(object->name());
    checks.optionalName(object->sprite());
    checks.optionalName(object->mask());
    // A circle of parents would never end.
    i32 ancestors = 0;
    for (const auto* parent = object->parent(); parent && parent->size() > 0; ++ancestors) {
      checks.expect(ancestors < ancestorLimit, "the number of ancestors", name);
      const auto* const next = catalog.objects()->LookupByKey(parent->c_str());
      checks.expect(next, "the parent", name);
      parent = next->parent();
    }
  }
}

void checkFonts(const Checks& checks, const catalogdata::Catalog& catalog) {
  if (!catalog.fonts()) return;
  for (const auto* font : *catalog.fonts()) {
    const auto name = checks.name(font->name());
    checks.expect(font->rise() >= 0 && font->rise() <= pictureLimit, "the rise", name);
    // The fallbacks form a short chain, so a font cannot lead back to itself.
    const auto* next = font;
    for (i32 depth = 0; next && next->fallback(); ++depth) {
      next = catalog.fonts()->LookupByKey(next->fallback()->c_str());
      checks.expect(next && depth < fallbackLimit, "the fallback", name);
    }
    bool space = false;
    for (const auto* glyph : *font->glyphs()) {
      const auto& source = glyph->source();
      checks.expect(isPart(source.x(), source.y(), source.width(), source.height()), "a letter", name);
      checks.expectWithin(glyph->advance(), pictureLimit, "the width of a letter", name);
      checks.expectWithin(glyph->offset(), pictureLimit, "the offset of a letter", name);
      space = space || glyph->character() == ' ';
    }
    // It has the height of the lines.
    checks.expect(space, "the space", name);
  }
}

void checkSounds(const Checks& checks, const catalogdata::Catalog& catalog) {
  if (catalog.sounds()) {
    for (const auto* sound : *catalog.sounds()) {
      const auto name = checks.name(sound->name());
      // More than this would hurt the ears.
      checks.expect(sound->volume() >= 0 && sound->volume() <= 4, "the volume", name);
    }
  }
  if (catalog.music()) {
    for (const auto* track : *catalog.music()) checks.name(track);
  }
}

}

const catalogdata::Catalog& checkedCatalog(std::span<const u8> bytes, const std::filesystem::path& path) {
  flatbuffers::Verifier verifier(bytes.data(), bytes.size());
  if (!catalogdata::VerifyCatalogBuffer(verifier)) throw RuntimeError("Invalid game catalog: {}", path.string());
  const auto& catalog = *catalogdata::GetCatalog(bytes.data());
  const Checks checks("game catalog", path);
  checkSprites(checks, catalog);
  checkObjects(checks, catalog);
  checkFonts(checks, catalog);
  checkSounds(checks, catalog);
  return catalog;
}

const atlasdata::Atlas& checkedAtlas(std::span<const u8> bytes, const std::filesystem::path& path) {
  flatbuffers::Verifier verifier(bytes.data(), bytes.size());
  if (!atlasdata::VerifyAtlasBuffer(verifier)) throw RuntimeError("Invalid atlas index: {}", path.string());
  const auto& atlas = *atlasdata::GetAtlas(bytes.data());
  const Checks checks("atlas index", path);
  for (const auto* image : *atlas.images()) {
    const auto name = checks.name(image->name());
    const auto& place = *image->place();
    const auto& offset = *image->offset();
    const auto& size = *image->size();
    checks.expect(isPart(place.x(), place.y(), place.width(), place.height()) && place.width() > 0 && place.height() > 0, "the place", name);
    checks.expect(isSize(size.x(), size.y(), pictureLimit), "the size", name);
    // TextureAtlas::copy writes the pixels to this place in memory.
    checks.expect(isPart(offset.x(), offset.y(), 0, 0) && offset.x() + place.width() <= size.x() && offset.y() + place.height() <= size.y(),
                  "the offset", name);
  }
  return atlas;
}

const roomdata::Room& checkedRoom(std::span<const u8> bytes, const std::filesystem::path& path) {
  flatbuffers::Verifier verifier(bytes.data(), bytes.size());
  if (!roomdata::VerifyRoomBuffer(verifier)) throw RuntimeError("Invalid packed room: {}", path.string());
  const auto& room = *roomdata::GetRoom(bytes.data());
  const Checks checks("packed room", path);
  const auto isPlace = [](const roomdata::Point& point) { return std::abs(point.x()) <= placeLimit && std::abs(point.y()) <= placeLimit; };
  const auto isScale = [](const roomdata::Point& scale) { return std::abs(scale.x()) <= scaleLimit && std::abs(scale.y()) <= scaleLimit; };
  const auto isArea = [](const roomdata::Rect& rect) {
    return isSize(rect.width(), rect.height(), roomLimit) && std::abs(static_cast<f32>(rect.x())) <= placeLimit && std::abs(static_cast<f32>(rect.y())) <= placeLimit;
  };
  // The navigation grid and the picture of the scenery are as large as the room.
  checks.expect(isArea(*room.bounds()), "the bounds", "the room");
  checks.expect(isArea(*room.camera()), "the camera", "the room");
  for (const auto* background : *room.backgrounds()) {
    const auto name = checks.name(background->tileset());
    checks.expect(isPlace(*background->position()), "the position", name);
    checks.expectWithin(background->speed(), placeLimit, "the speed", name);
  }
  usize tiles = 0;
  for (const auto* layer : *room.tile_layers()) {
    const auto name = checks.name(layer->tileset());
    tiles += layer->tiles()->size();
    checks.expect(tiles <= tileLimit, "the number of all tiles at the layer", name);
    for (const auto* tile : *layer->tiles()) {
      const auto& source = tile->source();
      checks.expect(isPart(source.x(), source.y(), source.width(), source.height()) && isPlace(tile->position()) && isScale(tile->scale()), "a tile", name);
    }
  }
  checks.expect(room.objects()->size() <= placementLimit, "the number of objects", "the room");
  for (const auto* placement : *room.objects()) {
    const auto name = checks.name(placement->object());
    checks.optionalName(placement->sprite());
    checks.optionalName(placement->destination());
    checks.expect(isPlace(*placement->position()) && isScale(*placement->scale()), "the place", name);
    checks.expectWithin(placement->rotation(), angleLimit, "the rotation", name);
    checks.expectWithin(placement->angle_override().value_or(0), angleLimit, "the angle", name);
    checks.expectWithin(placement->direction().value_or(0), angleLimit, "the direction", name);
    const auto frame = placement->frame().value_or(0);
    checks.expect(frame >= 0 && frame <= static_cast<f32>(frameLimit), "the frame", name);
    for (const auto* point : {placement->stair_direction(), placement->stair_shift()}) checks.expect(!point || isPlace(*point), "the way of the stairs", name);
    checks.expect(!placement->light() || (placement->light()->radius() >= 0 && placement->light()->radius() <= roomLimit), "the light", name);
    checks.expect(!placement->area() || isArea(*placement->area()), "the area", name);
  }
  return room;
}

}
