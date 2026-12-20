#include "TextureAtlas.hpp"
#include "KtxFile.hpp"
#include "errors/RuntimeError.hpp"
#include <types/types.h>
#include <glm/geometric.hpp>
#include <algorithm>
#include <cmath>
#include <vector>

namespace oh {
namespace {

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

void upload(id<MTLTexture> texture, usize layer, MTLRegion region, const void* pixels) {
  const auto stride = region.size.width * 4;
  [texture replaceRegion:region mipmapLevel:0 slice:layer withBytes:pixels bytesPerRow:stride bytesPerImage:stride * region.size.height];
}

}

id<MTL4ArgumentTable> makeSpriteArguments(id<MTLDevice> device, id<MTLTexture> texture) {
  auto* descriptor = [MTL4ArgumentTableDescriptor new];
  descriptor.maxBufferBindCount = 1;
  descriptor.maxTextureBindCount = 1;
  id<MTL4ArgumentTable> arguments = [device newArgumentTableWithDescriptor:descriptor error:nil];
  if (!arguments) throw RuntimeError("Could not bind the sprites");
  [arguments setTexture:texture.gpuResourceID atIndex:0];
  return arguments;
}

TextureAtlas::TextureAtlas(id<MTLDevice> device, id<MTL4CommandQueue> queue, const std::filesystem::path& root)
    : device_(device), queue_(queue), index_(gmx::AtlasIndex::of(root)) {
  const auto pages = readKtx(root / "atlas.ktx2");
  index_.expectInside({static_cast<i32>(pages.width), static_cast<i32>(pages.height)}, pages.layers);
  if (std::min(pages.width, pages.height) < static_cast<u32>(lightTextureSize + 4)) throw RuntimeError("The pages of the atlas are too small for the light");
  auto* descriptor = [MTLTextureDescriptor new];
  descriptor.textureType = MTLTextureType2DArray;
  descriptor.pixelFormat = MTLPixelFormatRGBA8Unorm;
  descriptor.width = pages.width;
  descriptor.height = pages.height;
  descriptor.arrayLength = pages.layers + 1;
  descriptor.usage = MTLTextureUsageShaderRead;
  descriptor.storageMode = MTLStorageModeShared;
  texture_ = [device newTextureWithDescriptor:descriptor];
  residency_ = [device newResidencySetWithDescriptor:[MTLResidencySetDescriptor new] error:nil];
  if (!texture_ || !residency_) throw RuntimeError("Could not allocate the texture atlas");
  texture_.label = @"Atlas";
  const auto pageBytes = static_cast<usize>(pages.width) * pages.height * 4;
  for (usize layer = 0; layer < pages.layers; ++layer) {
    upload(texture_, layer, MTLRegionMake2D(0, 0, pages.width, pages.height), &pages.pixels[layer * pageBytes]);
  }

  // The generated images stand side by side in the last layer, with an empty column between them.
  NSUInteger left = 0;
  const auto generate = [&](i32 size, const std::vector<u32>& pixels) {
    const auto side = static_cast<NSUInteger>(size);
    upload(texture_, pages.layers, MTLRegionMake2D(left, 0, side, side), pixels.data());
    const gmx::AtlasImage image{pages.layers, {static_cast<i32>(left), 0, size, size}, {0, 0}, {size, size}};
    left += side + 1;
    return image;
  };
  solid_ = generate(1, {0xffffffff});
  additive_ = generate(1, {0x00ffffff});
  light_ = generate(lightTextureSize, lightPixels());

  arguments_ = makeSpriteArguments(device, texture_);
  [residency_ addAllocation:texture_];
  [residency_ commit];
  [queue addResidencySet:residency_];
}

TextureAtlas::~TextureAtlas() {
  [queue_ removeResidencySet:residency_];
}

const gmx::AtlasImage& TextureAtlas::image(const std::filesystem::path& name) const {
  if (name.empty() || name.native() == solidTexture.native()) return solid_;
  if (name.native() == additiveTexture.native()) return additive_;
  if (name.native() == lightTexture.native()) return light_;
  return index_.image(name);
}

id<MTLTexture> TextureAtlas::copy(const std::filesystem::path& name) const {
  const auto& source = image(name);
  const auto width = static_cast<NSUInteger>(source.size.x);
  const auto height = static_cast<NSUInteger>(source.size.y);
  auto* descriptor = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:texture_.pixelFormat width:width height:height mipmapped:NO];
  descriptor.usage = MTLTextureUsageShaderRead;
  descriptor.storageMode = MTLStorageModeShared;
  id<MTLTexture> texture = [device_ newTextureWithDescriptor:descriptor];
  if (!texture) throw RuntimeError("Could not allocate texture: {}", name.string());
  // The atlas has no transparent edges, so start with an empty image.
  std::vector<u32> pixels(width * height);
  const auto offset = static_cast<usize>(source.offset.y) * width + static_cast<usize>(source.offset.x);
  const auto& place = source.place;
  [texture_ getBytes:&pixels[offset] bytesPerRow:width * 4 bytesPerImage:width * height * 4
          fromRegion:MTLRegionMake2D(static_cast<NSUInteger>(place.x), static_cast<NSUInteger>(place.y),
                                     static_cast<NSUInteger>(place.width), static_cast<NSUInteger>(place.height))
         mipmapLevel:0 slice:source.layer];
  [texture replaceRegion:MTLRegionMake2D(0, 0, width, height) mipmapLevel:0 withBytes:pixels.data() bytesPerRow:width * 4];
  texture.label = @(name.c_str());
  return texture;
}

}
