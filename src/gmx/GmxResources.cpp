#include "GmxResources.hpp"

#include "AssetFiles.hpp"
#include "errors/RuntimeError.hpp"

namespace openhotline::gmx {

const Object& Resources::object(std::string_view name) {
  auto found = objects_.find(name);
  if (found == objects_.end()) found = objects_.emplace(name, readObject(root_, name)).first;
  return found->second;
}

const Sprite& Resources::sprite(std::string_view name) {
  auto found = sprites_.find(name);
  if (found == sprites_.end()) found = sprites_.emplace(name, readSprite(root_, name)).first;
  return found->second;
}

const std::filesystem::path& Resources::background(std::string_view name) {
  auto found = backgrounds_.find(name);
  if (found == backgrounds_.end()) found = backgrounds_.emplace(name, readBackground(root_, name)).first;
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
  if (index < 0 || static_cast<usize>(index) >= source.frames.size()) throw RuntimeError("GMX sprite {} has no frame {}", name, index);
  const auto& frame = source.frames[static_cast<usize>(index)];
  recordAssetFile(frame);
  draw.texture = frame;
  draw.source = source.source;
  draw.origin = source.origin;
}

std::vector<SpriteDraw> Resources::animation(std::string_view name, i32 depth) {
  const auto& source = sprite(name);
  std::vector<SpriteDraw> frames;
  frames.reserve(source.frames.size());
  for (const auto& texture : source.frames) {
    recordAssetFile(texture);
    frames.push_back({texture, source.source, {}, source.origin, {1, 1}, 0, 0xffffffff, depth});
  }
  return frames;
}

CollisionBox placedMask(CollisionBox mask, const SpriteDraw& draw) {
  return enclosingBox(collisionShape(mask, draw.position, draw.rotation, draw.scale));
}

}
