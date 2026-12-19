#include "GmxResources.hpp"

#include "AssetFiles.hpp"
#include "GmxXml.hpp"

namespace openhotline::gmx {
namespace {

Object readObject(const std::filesystem::path& root, std::string_view name) {
  auto* object = readXML(resourcePath(root / "objects", name, ".object.gmx"), @"object");
  return {text(field(object, @"spriteName")), text(field(object, @"maskName")), text(field(object, @"parentName")),
          number<i32>(field(object, @"depth")), number<i32>(field(object, @"visible"), 1) != 0,
          number<i32>(field(object, @"solid")) != 0};
}

Sprite readSprite(const std::filesystem::path& directory, std::string_view name) {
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
    result.frames.emplace(number<i32>(attribute(frame, @"index")), directory / localPath(text(frame.stringValue)));
  }
  return result;
}

}

const Object& Resources::object(std::string_view name) {
  auto found = objects_.find(name);
  if (found == objects_.end()) found = objects_.emplace(name, readObject(root_, name)).first;
  return found->second;
}

const Sprite& Resources::sprite(std::string_view name) {
  auto found = sprites_.find(name);
  if (found == sprites_.end()) found = sprites_.emplace(name, readSprite(root_ / "sprites", name)).first;
  return found->second;
}

const std::filesystem::path& Resources::background(std::string_view name) {
  auto found = backgrounds_.find(name);
  if (found == backgrounds_.end()) {
    const auto directory = root_ / "background";
    auto* xml = readXML(resourcePath(directory, name, ".background.gmx"), @"background");
    found = backgrounds_.emplace(name, directory / localPath(text(field(xml, @"data")))).first;
  }
  recordAssetFile(found->second);
  return found->second;
}

bool Resources::inherits(std::string_view name, std::string_view ancestor) {
  while (defined(name)) {
    if (name == ancestor) return true;
    name = object(name).parent;
  }
  return false;
}

void Resources::setSprite(SpriteDraw& draw, std::string_view name, i32 index) {
  const auto& source = sprite(name);
  const auto frame = source.frames.find(index);
  if (frame == source.frames.end()) throw RuntimeError("GMX sprite {} has no frame {}", name, index);
  recordAssetFile(frame->second);
  draw.texture = frame->second;
  draw.source = source.source;
  draw.origin = source.origin;
}

std::vector<SpriteDraw> Resources::animation(std::string_view name, i32 depth) {
  const auto& source = sprite(name);
  std::vector<SpriteDraw> frames;
  frames.reserve(source.frames.size());
  for (const auto& [index, texture] : source.frames) {
    recordAssetFile(texture);
    frames.push_back({texture, source.source, {}, source.origin, {1, 1}, 0, 0xffffffff, depth});
  }
  return frames;
}

CollisionBox placedMask(CollisionBox mask, const SpriteDraw& draw) {
  return enclosingBox(collisionShape(mask, draw.position, draw.rotation, draw.scale));
}

}
