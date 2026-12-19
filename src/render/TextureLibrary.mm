#include "TextureLibrary.hpp"

#include "PixelImage.hpp"
#include "StaticRenderer.hpp"
#include "errors/RuntimeError.hpp"

#include <types/types.h>

#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>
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

const TextureBinding& TextureLibrary::get(const std::filesystem::path& path) {
  const auto found = textures_.find(path.native());
  if (found != textures_.end()) return found->second;
  TextureBinding binding{readTexture(device_, path), [device_ newArgumentTableWithDescriptor:tables_ error:nil]};
  if (!binding.arguments) throw RuntimeError("Could not bind texture: {}", path.string());
  [binding.arguments setTexture:binding.texture.gpuResourceID atIndex:0];
  [residency_ addAllocation:binding.texture];
  changed_ = true;
  return textures_.emplace(path.native(), std::move(binding)).first->second;
}

void TextureLibrary::commit() {
  if (changed_) [residency_ commit];
  changed_ = false;
}

}
