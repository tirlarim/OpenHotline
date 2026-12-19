#include "TextureLibrary.hpp"

#include "PixelImage.hpp"
#include "StaticRenderer.hpp"
#include "errors/RuntimeError.hpp"

#include <types/types.h>

#include <glm/geometric.hpp>
#include <taskflow/algorithm/for_each.hpp>
#include <taskflow/taskflow.hpp>

#include <algorithm>
#include <cmath>
#include <thread>
#include <vector>

namespace openhotline {
namespace {

id<MTLTexture> generateTexture(id<MTLDevice> device, NSUInteger size, const std::vector<u32>& pixels) {
  auto* descriptor = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:scenePixelFormat width:size height:size mipmapped:NO];
  descriptor.usage = MTLTextureUsageShaderRead;
  descriptor.storageMode = MTLStorageModeShared;
  id<MTLTexture> texture = [device newTextureWithDescriptor:descriptor];
  if (!texture) throw RuntimeError("Could not allocate a generated texture");
  [texture replaceRegion:MTLRegionMake2D(0, 0, size, size) mipmapLevel:0 withBytes:pixels.data() bytesPerRow:size * 4];
  return texture;
}

// With premultiplied blending, a pixel with color but no alpha adds to the picture.
std::vector<u32> lightPixels() {
  constexpr auto size = lightTextureSize;
  std::vector<u32> pixels;
  pixels.reserve(static_cast<usize>(size * size));
  for (i32 y = 0; y < size; ++y) {
    for (i32 x = 0; x < size; ++x) {
      const auto offset = glm::vec2(x, y) + 0.5F - static_cast<f32>(size) * 0.5F;
      const auto level = std::max(0.0F, 1 - glm::length(offset) * 2 / static_cast<f32>(size));
      pixels.push_back(static_cast<u32>(std::lround(level * 255)) * 0x010101U);
    }
  }
  return pixels;
}

id<MTLTexture> readTexture(id<MTLDevice> device, const std::filesystem::path& path) {
  if (path.empty() || path == solidTexture) return generateTexture(device, 1, {0xffffffff});
  if (path == additiveTexture) return generateTexture(device, 1, {0x00ffffff});
  if (path == lightTexture) return generateTexture(device, lightTextureSize, lightPixels());
  const auto image = readImage(path);
  auto* descriptor = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
      width:image.width height:image.height mipmapped:NO];
  descriptor.usage = MTLTextureUsageShaderRead;
  descriptor.storageMode = MTLStorageModeShared;
  id<MTLTexture> texture = [device newTextureWithDescriptor:descriptor];
  if (!texture) throw RuntimeError("Could not allocate texture: {}", path.string());
  [texture replaceRegion:MTLRegionMake2D(0, 0, image.width, image.height) mipmapLevel:0
               withBytes:image.pixels.data() bytesPerRow:static_cast<NSUInteger>(image.width) * 4];
  texture.label = @(path.filename().c_str());
  return texture;
}

}

TextureLibrary::TextureLibrary(id<MTLDevice> device, id<MTL4CommandQueue> queue)
    : device_(device), queue_(queue), tables_([MTL4ArgumentTableDescriptor new]) {
  tables_.maxBufferBindCount = 1;
  tables_.maxTextureBindCount = 1;
  residency_ = [device newResidencySetWithDescriptor:[MTLResidencySetDescriptor new] error:nil];
  if (!residency_) throw RuntimeError("Could not create the texture residency set");
  [queue addResidencySet:residency_];
}

TextureLibrary::~TextureLibrary() {
  [queue_ removeResidencySet:residency_];
}

TextureBinding TextureLibrary::read(const std::filesystem::path& path) const {
  TextureBinding binding{readTexture(device_, path), [device_ newArgumentTableWithDescriptor:tables_ error:nil]};
  if (!binding.arguments) throw RuntimeError("Could not bind texture: {}", path.string());
  [binding.arguments setTexture:binding.texture.gpuResourceID atIndex:0];
  return binding;
}

const TextureBinding& TextureLibrary::keep(const std::filesystem::path& path, TextureBinding binding) {
  const auto [entry, added] = textures_.try_emplace(path.native(), std::move(binding));
  if (added) [residency_ addAllocation:entry->second.texture];
  changed_ |= added;
  return entry->second;
}

void TextureLibrary::load(std::span<const std::filesystem::path> paths) {
  std::vector<TextureBinding> bindings(paths.size());
  // Metal allows any thread to create textures. The map and the residency set belong to this one.
  // More workers only wait for each other to open the files: 16 take 22 ms on an M3 Max and 6 take 15 ms.
  tf::Executor executor(std::clamp<usize>(std::thread::hardware_concurrency(), 1, 6));
  tf::Taskflow tasks;
  tasks.for_each_index(usize{0}, paths.size(), usize{1}, [&](usize index) {
    @autoreleasepool {
      bindings[index] = read(paths[index]);
    }
  }).name("Textures");
  executor.run(tasks).get();
  for (usize index = 0; index < paths.size(); ++index) keep(paths[index], std::move(bindings[index]));
  commit();
}

const TextureBinding& TextureLibrary::get(const std::filesystem::path& path) {
  const auto found = textures_.find(path.native());
  return found != textures_.end() ? found->second : keep(path, read(path));
}

void TextureLibrary::commit() {
  if (changed_) [residency_ commit];
  changed_ = false;
}

}
