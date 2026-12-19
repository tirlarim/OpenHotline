#include "PixelImage.hpp"

#include "errors/RuntimeError.hpp"
#include "gmx/BinaryFile.hpp"

#include <compression.h>

#include <array>
#include <cstring>

namespace openhotline {
namespace {

// The start of every KTX2 file, with the index of its only mip level. The file is little-endian, like all Macs.
struct Header {
  std::array<u8, 12> identifier;
  u32 format, typeSize, width, height, depth, layers, faces, levels, compression;
  u32 descriptorOffset, descriptorSize, keysOffset, keysSize;
  u64 globalsOffset, globalsSize;
  u64 offset, size, pixelSize;
};
static_assert(sizeof(Header) == 104);

constexpr std::array<u8, 12> ktx2{0xAB, 'K', 'T', 'X', ' ', '2', '0', 0xBB, '\r', '\n', 0x1A, '\n'};
constexpr u32 rgba8 = 37; // VK_FORMAT_R8G8B8A8_UNORM
constexpr u32 zlib = 3;
// The stream header and the checksum around the deflate data that libcompression reads.
constexpr usize zlibHeader = 2;
constexpr usize zlibChecksum = 4;
// The transfer function and the flags in the data format descriptor.
constexpr usize transferOffset = 14;
constexpr u8 linear = 1;
constexpr u8 premultiplied = 1;

}

PixelImage readImage(const std::filesystem::path& path) {
  const auto file = gmx::readBinaryFile(path);
  Header header{};
  if (file.size() < sizeof(header)) throw RuntimeError("Invalid KTX2 texture: {}", path.string());
  std::memcpy(&header, file.data(), sizeof(header));
  const auto inside = [&](u64 offset, u64 size) { return offset <= file.size() && size <= file.size() - offset; };
  if (header.identifier != ktx2 || !inside(header.offset, header.size) ||
      !inside(header.descriptorOffset, header.descriptorSize) || header.descriptorSize < transferOffset + 2) {
    throw RuntimeError("Invalid KTX2 texture: {}", path.string());
  }
  const auto* const descriptor = file.data() + header.descriptorOffset;
  if (header.format != rgba8 || header.compression != zlib || header.depth != 0 || header.layers != 0 || header.faces != 1 ||
      header.levels != 1 || descriptor[transferOffset] != linear || (descriptor[transferOffset + 1] & premultiplied) == 0) {
    throw RuntimeError("Expected one premultiplied RGBA8 image with zlib compression: {}", path.string());
  }

  // Metal does not accept larger textures.
  constexpr u32 limit = 16'384;
  if (header.width == 0 || header.height == 0 || header.width > limit || header.height > limit ||
      header.pixelSize != static_cast<u64>(header.width) * header.height * 4 || header.size <= zlibHeader + zlibChecksum) {
    throw RuntimeError("Invalid KTX2 texture size: {}", path.string());
  }
  PixelImage image{header.width, header.height, std::vector<u8>(header.pixelSize)};
  const auto decoded = compression_decode_buffer(image.pixels.data(), image.pixels.size(), file.data() + header.offset + zlibHeader,
                                                 header.size - zlibHeader - zlibChecksum, nullptr, COMPRESSION_ZLIB);
  if (decoded != image.pixels.size()) throw RuntimeError("Damaged KTX2 texture: {}", path.string());
  return image;
}

}
