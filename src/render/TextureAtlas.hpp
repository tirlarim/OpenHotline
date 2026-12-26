#pragma once
#include "gmx/AtlasIndex.hpp"
#import <Metal/Metal.h>
#include <filesystem>

namespace oh {

// All images of the game in one array texture, and one more layer with the generated images. The game loads it once at the start.
// The renderers keep a reference to it. It stays resident for the queue, so it lasts as long as the queue.
class TextureAtlas {
public:
  // The root is the directory above the rooms.
  TextureAtlas(id<MTLDevice> device, id<MTL4CommandQueue> queue, const std::filesystem::path& root);
  TextureAtlas(const TextureAtlas&) = delete;
  TextureAtlas& operator=(const TextureAtlas&) = delete;

  const gmx::AtlasImage& image(const std::filesystem::path& name) const;
  // An argument table with the atlas and with room for the address of the vertices.
  // Metal copies the table at each draw, so every renderer and every frame in flight can share it.
  id<MTL4ArgumentTable> arguments() const { return arguments_; }
  // A texture with only this image, for a shader that repeats it.
  id<MTLTexture> copy(const std::filesystem::path& name) const;

  id<MTLDevice> device() const { return device_; }
  id<MTL4CommandQueue> queue() const { return queue_; }

private:
  id<MTLDevice> device_;
  id<MTL4CommandQueue> queue_;
  const gmx::AtlasIndex& index_;
  id<MTLTexture> texture_;
  id<MTLResidencySet> residency_;
  id<MTL4ArgumentTable> arguments_;
  gmx::AtlasImage solid_;
  gmx::AtlasImage additive_;
  gmx::AtlasImage light_;
};

// An argument table for sprites with an array texture.
id<MTL4ArgumentTable> makeSpriteArguments(id<MTLDevice> device, id<MTLTexture> texture);

}
