#include "PixelImage.hpp"

#include "errors/RuntimeError.hpp"

#include <CoreGraphics/CoreGraphics.h>
#include <ImageIO/ImageIO.h>
#include <compression.h>

#include <array>
#include <cstring>
#include <fstream>
#include <memory>
#include <type_traits>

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

template<typename T>
using Reference = std::unique_ptr<std::remove_pointer_t<T>, decltype([](T object) { CFRelease(object); })>;

PixelImage readPng(const std::filesystem::path& path) {
  const auto& name = path.native();
  const Reference<CFURLRef> url(CFURLCreateFromFileSystemRepresentation(nullptr, reinterpret_cast<const u8*>(name.data()),
                                                                        static_cast<CFIndex>(name.size()), false));
  const Reference<CGImageSourceRef> source(url ? CGImageSourceCreateWithURL(url.get(), nullptr) : nullptr);
  const Reference<CGImageRef> picture(source ? CGImageSourceCreateImageAtIndex(source.get(), 0, nullptr) : nullptr);
  if (!picture) throw RuntimeError("Could not read image: {}", path.string());

  const auto width = CGImageGetWidth(picture.get());
  const auto height = CGImageGetHeight(picture.get());
  PixelImage image{static_cast<u32>(width), static_cast<u32>(height), std::vector<u8>(width * height * 4)};
  const Reference<CGColorSpaceRef> space(CGColorSpaceCreateWithName(kCGColorSpaceSRGB));
  const Reference<CGContextRef> context(CGBitmapContextCreate(image.pixels.data(), width, height, 8, width * 4, space.get(),
                                                              static_cast<u32>(kCGImageAlphaPremultipliedLast)));
  if (!context) throw RuntimeError("Could not decode image: {}", path.string());
  CGContextSetBlendMode(context.get(), kCGBlendModeCopy);
  CGContextDrawImage(context.get(), CGRectMake(0, 0, static_cast<f64>(width), static_cast<f64>(height)), picture.get());
  return image;
}

}

PixelImage readImage(const std::filesystem::path& png) {
  auto packed = png;
  packed.replace_extension(".ktx2");
  return std::filesystem::is_regular_file(packed) ? readKtxImage(packed) : readPng(png);
}

PixelImage readKtxImage(const std::filesystem::path& path) {
  std::ifstream stream(path, std::ios::binary | std::ios::ate);
  const auto length = stream.tellg();
  if (length < 0) throw RuntimeError("Could not open texture: {}", path.string());
  std::vector<u8> file(static_cast<usize>(length));
  stream.seekg(0);
  if (!stream.read(reinterpret_cast<char*>(file.data()), length)) throw RuntimeError("Could not read texture: {}", path.string());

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
