#include "KtxTexture.hpp"

#include "errors/RuntimeError.hpp"

#include <types/types.h>

#include <array>
#include <bit>
#include <cstring>

namespace openhotline {
namespace {

constexpr std::array<u8, 12> identifier{0xab, 0x4b, 0x54, 0x58, 0x20, 0x32, 0x30, 0xbb, 0x0d, 0x0a, 0x1a, 0x0a};
constexpr usize headerSize = 80;
constexpr usize levelIndexSize = 24;
constexpr u32 astc4x4Unorm = 157; // VK_FORMAT_ASTC_4x4_UNORM_BLOCK
constexpr u32 blockWidth = 4;
constexpr u32 blockBytes = 16;

template<typename T>
T littleEndian(const u8* bytes, usize offset) {
  static_assert(std::endian::native == std::endian::little);
  T value;
  std::memcpy(&value, bytes + offset, sizeof(value));
  return value;
}

}

id<MTLTexture> readAstcTexture(id<MTLDevice> device, const std::filesystem::path& path) {
  auto* url = [NSURL fileURLWithPath:@(path.c_str())];
  __attribute__((objc_precise_lifetime)) NSData* data =
      [NSData dataWithContentsOfURL:url options:NSDataReadingMappedIfSafe error:nil];
  const auto size = data.length;
  const auto* bytes = static_cast<const u8*>(data.bytes);
  if (size < headerSize + levelIndexSize || std::memcmp(bytes, identifier.data(), identifier.size()) != 0) {
    throw RuntimeError("Invalid KTX2 texture: {}", path.string());
  }

  // Only the asset packer's single-level, two-dimensional ASTC layout is used here.
  const auto width = littleEndian<u32>(bytes, 20);
  const auto height = littleEndian<u32>(bytes, 24);
  if (littleEndian<u32>(bytes, 12) != astc4x4Unorm || littleEndian<u32>(bytes, 16) != 1 ||
      width == 0 || height == 0 || width % blockWidth != 0 || height % blockWidth != 0 ||
      littleEndian<u32>(bytes, 28) != 0 || littleEndian<u32>(bytes, 32) != 0 || littleEndian<u32>(bytes, 36) != 1 ||
      littleEndian<u32>(bytes, 40) != 1 || littleEndian<u32>(bytes, 44) != 0) {
    throw RuntimeError("Unexpected KTX2 texture layout: {}", path.string());
  }
  const usize descriptorOffset = littleEndian<u32>(bytes, 48);
  const auto descriptorLength = littleEndian<u32>(bytes, 52);
  if (descriptorLength < 16 || descriptorOffset < headerSize + levelIndexSize ||
      descriptorOffset > size || descriptorLength > size - descriptorOffset ||
      (bytes[descriptorOffset + 15] & 1) == 0) {
    throw RuntimeError("KTX2 texture must use premultiplied alpha: {}", path.string());
  }

  const auto offset = littleEndian<u64>(bytes, headerSize);
  const auto length = littleEndian<u64>(bytes, headerSize + 8);
  const auto bytesPerRow = static_cast<usize>(width / blockWidth) * blockBytes;
  const auto expectedLength = bytesPerRow * (height / blockWidth);
  if (offset < headerSize + levelIndexSize || offset > size || length > size - offset ||
      length != expectedLength || littleEndian<u64>(bytes, headerSize + 16) != expectedLength) {
    throw RuntimeError("Invalid KTX2 image data: {}", path.string());
  }

  auto* descriptor = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatASTC_4x4_LDR
      width:width height:height mipmapped:NO];
  descriptor.usage = MTLTextureUsageShaderRead;
  descriptor.storageMode = MTLStorageModeShared;
  id<MTLTexture> texture = [device newTextureWithDescriptor:descriptor];
  if (!texture) throw RuntimeError("Could not allocate ASTC texture: {}", path.string());
  [texture replaceRegion:MTLRegionMake2D(0, 0, width, height) mipmapLevel:0 withBytes:bytes + offset bytesPerRow:bytesPerRow];
  texture.label = @(path.filename().c_str());
  return texture;
}

}
