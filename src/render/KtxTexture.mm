#include "KtxTexture.hpp"

#include "BasisTexture.hpp"
#include "errors/RuntimeError.hpp"

namespace openhotline {
namespace {

MTLPixelFormat metalFormat(TextureFormat format) {
  switch (format) {
    case TextureFormat::Astc4x4: return MTLPixelFormatASTC_4x4_LDR;
    case TextureFormat::Bc7: return MTLPixelFormatBC7_RGBAUnorm;
    case TextureFormat::Rgba8: return MTLPixelFormatRGBA8Unorm;
  }
  throw RuntimeError("Invalid Metal texture format");
}

}

id<MTLTexture> readKtxTexture(id<MTLDevice> device, const std::filesystem::path& path) {
  auto* url = [NSURL fileURLWithPath:@(path.c_str())];
  __attribute__((objc_precise_lifetime)) NSData* data =
      [NSData dataWithContentsOfURL:url options:NSDataReadingMappedIfSafe error:nil];
  if (!data) throw RuntimeError("Could not open KTX2 texture: {}", path.string());

  const auto format = selectTextureFormat([device supportsFamily:MTLGPUFamilyApple2], device.supportsBCTextureCompression);
  const auto pixels = transcodeUastc({static_cast<const u8*>(data.bytes), data.length}, format, path.string());
  auto* descriptor = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:metalFormat(format)
      width:pixels.width height:pixels.height mipmapped:NO];
  descriptor.usage = MTLTextureUsageShaderRead;
  descriptor.storageMode = MTLStorageModeShared;
  id<MTLTexture> texture = [device newTextureWithDescriptor:descriptor];
  if (!texture) throw RuntimeError("Could not allocate KTX2 texture: {}", path.string());
  [texture replaceRegion:MTLRegionMake2D(0, 0, pixels.width, pixels.height) mipmapLevel:0
               withBytes:pixels.bytes.data() bytesPerRow:pixels.bytesPerRow];
  texture.label = @(path.filename().c_str());
  return texture;
}

}
