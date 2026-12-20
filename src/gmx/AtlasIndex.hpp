#pragma once
#include "scene/Collision.hpp"
#include "scene/GmxScene.hpp"
#include <absl/container/flat_hash_map.h>
#include <types/types.h>
#include <glm/vec2.hpp>
#include <filesystem>
#include <string>

namespace oh::gmx {

// An image in the atlas.
struct AtlasImage {
  u32 layer = 0;
  // The pixels in the layer. Transparent edges of the original image are left out.
  PixelRect place;
  // Where these pixels are in the original image, and its size.
  glm::ivec2 offset{0, 0};
  glm::ivec2 size{0, 0};
};

// The places of all images by name, such as "sprToken_0".
class AtlasIndex {
public:
  // Opens the index once and keeps it. The root is the directory above the rooms. Call this from the main thread.
  static const AtlasIndex& of(const std::filesystem::path& root);

  const AtlasImage& image(const std::filesystem::path& name) const;
  // Throws if the pixels of an image are not in a texture with pages of this size, because the GPU must not read outside of it.
  void expectInside(glm::ivec2 page, u32 layers) const;
  bool contains(const std::filesystem::path& name) const { return images_.contains(name.native()); }

private:
  explicit AtlasIndex(const std::filesystem::path& root);

  absl::flat_hash_map<std::string, AtlasImage> images_;
};

// The bounds of the opaque pixels in a sprite frame.
CollisionBox opaqueBounds(const AtlasIndex& atlas, const SpriteDraw& frame);

}
