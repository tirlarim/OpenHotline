#pragma once

#include <absl/container/node_hash_map.h>

#import <Metal/Metal.h>

#include <filesystem>
#include <span>
#include <string>

namespace openhotline {

// A texture with an argument table that has room for the address of the vertices.
// Metal copies the table at each draw, so every renderer and every frame in flight can share it.
struct TextureBinding {
  id<MTLTexture> texture;
  id<MTL4ArgumentTable> arguments;
};

// Loads each texture once and keeps it for all rooms and screens. Neighboring rooms share almost all of their sprites,
// and the textures of the whole game need less than 40 MB.
class TextureLibrary {
public:
  TextureLibrary(id<MTLDevice> device, id<MTL4CommandQueue> queue);
  ~TextureLibrary();
  TextureLibrary(const TextureLibrary&) = delete;
  TextureLibrary& operator=(const TextureLibrary&) = delete;

  // Loads textures on several threads. The game does this once at the start, so it never reads an image later.
  void load(std::span<const std::filesystem::path> paths);
  // An empty path has one white pixel. The references stay valid.
  const TextureBinding& get(const std::filesystem::path& path);
  // Shows new textures to the GPU. Call this before the submission that uses them.
  void commit();

  id<MTLDevice> device() const { return device_; }
  id<MTL4CommandQueue> queue() const { return queue_; }

private:
  TextureBinding read(const std::filesystem::path& path) const;
  const TextureBinding& keep(const std::filesystem::path& path, TextureBinding binding);

  id<MTLDevice> device_;
  id<MTL4CommandQueue> queue_;
  id<MTLResidencySet> residency_;
  MTL4ArgumentTableDescriptor* tables_;
  // Keyed by the path string. Comparing path objects splits them into components and is too slow per sprite.
  absl::node_hash_map<std::string, TextureBinding> textures_;
  bool changed_ = false;
};

}
