#include "KtxFile.hpp"
#include "errors/RuntimeError.hpp"
#include "gmx/BinaryFile.hpp"
#include <compression.h>
#include <algorithm>
#include <array>
#include <cstring>
#include <string_view>
#include <type_traits>

namespace oh {
namespace {

// The start of every KTX2 file, with the index of its only mip level. The file is little-endian, like all Macs.
struct Header {
  std::array<u8, 12> identifier{0xAB, 'K', 'T', 'X', ' ', '2', '0', 0xBB, '\r', '\n', 0x1A, '\n'};
  u32 format = 37; // VK_FORMAT_R8G8B8A8_UNORM
  u32 typeSize = 1;
  u32 width = 0;
  u32 height = 0;
  u32 depth = 0;
  u32 layers = 0;
  u32 faces = 1;
  u32 levels = 1;
  u32 compression = 3; // zlib
  u32 descriptorOffset = 0, descriptorSize = 0, keysOffset = 0, keysSize = 0;
  u64 globalsOffset = 0, globalsSize = 0;
  u64 offset = 0, size = 0, pixelSize = 0;
};
static_assert(sizeof(Header) == 104);

// The Khronos description of premultiplied RGBA8 pixels with linear values, so other tools show them correctly.
constexpr std::array<u32, 23> descriptor{
    92, 0, 0x0058'0002, 0x0101'0101, 0, 4, 0, 0x0007'0000, 0, 0, 255, 0x0107'0008, 0, 0, 255, 0x0207'0010, 0, 0, 255, 0x0F07'0018, 0, 0, 255};
static_assert(sizeof(descriptor) == 92);

// A stream of zlib has a header and a checksum around the deflate data that libcompression reads.
constexpr std::array<u8, 2> zlibHeader{0x78, 0x9C};
constexpr usize zlibChecksum = 4;

u32 adler32(const std::vector<u8>& bytes) {
  // The sums of 5552 bytes fit into 32 bits.
  constexpr usize block = 5'552;
  constexpr u32 prime = 65'521;
  u32 low = 1;
  u32 high = 0;
  for (usize start = 0; start < bytes.size(); start += block) {
    const auto end = std::min(bytes.size(), start + block);
    for (usize index = start; index < end; ++index) {
      low += bytes[index];
      high += low;
    }
    low %= prime;
    high %= prime;
  }
  return high << 16 | low;
}

// Only values without gaps between their fields, because the bytes of a gap are random.
template<typename T>
  requires std::has_unique_object_representations_v<T>
void append(std::vector<u8>& file, const T& value) {
  const auto* const bytes = reinterpret_cast<const u8*>(&value);
  file.insert(file.end(), bytes, bytes + sizeof(value));
}

}

PixelLayers readKtx(const std::filesystem::path& path) {
  const auto file = gmx::readBinaryFile(path);
  Header header;
  if (file.size() < sizeof(header)) throw RuntimeError("Invalid KTX2 texture: {}", path.string());
  std::memcpy(&header, file.data(), sizeof(header));
  const auto inside = [&](u64 offset, u64 size) { return offset <= file.size() && size <= file.size() - offset; };
  constexpr Header expected;
  if (header.identifier != expected.identifier || !inside(header.offset, header.size) ||
      !inside(header.descriptorOffset, header.descriptorSize)) {
    throw RuntimeError("Invalid KTX2 texture: {}", path.string());
  }
  if (header.format != expected.format || header.compression != expected.compression || header.depth != 0 || header.layers == 0 ||
      header.faces != 1 || header.levels != 1 || header.descriptorSize != sizeof(descriptor) ||
      std::memcmp(file.data() + header.descriptorOffset, descriptor.data(), sizeof(descriptor)) != 0) {
    throw RuntimeError("Expected an array of premultiplied RGBA8 layers with zlib compression: {}", path.string());
  }
  // Metal does not accept larger textures.
  constexpr u32 sizeLimit = 16'384;
  constexpr u32 layerLimit = 2'048;
  // The atlas has 64 MB now. A wrong header must not take all the memory.
  constexpr u64 pixelLimit = 512 << 20;
  if (header.width == 0 || header.height == 0 || header.width > sizeLimit || header.height > sizeLimit || header.layers > layerLimit || header.pixelSize > pixelLimit ||
      header.pixelSize != static_cast<u64>(header.width) * header.height * header.layers * 4 ||
      header.size <= zlibHeader.size() + zlibChecksum) {
    throw RuntimeError("Invalid KTX2 texture size: {}", path.string());
  }
  PixelLayers image{header.width, header.height, header.layers, std::vector<u8>(header.pixelSize)};
  const auto decoded = compression_decode_buffer(image.pixels.data(), image.pixels.size(), file.data() + header.offset + zlibHeader.size(),
                                                 header.size - zlibHeader.size() - zlibChecksum, nullptr, COMPRESSION_ZLIB);
  if (decoded != image.pixels.size()) throw RuntimeError("Damaged KTX2 texture: {}", path.string());
  return image;
}

void writeKtx(const std::filesystem::path& path, const PixelLayers& image) {
  std::vector<u8> deflated(image.pixels.size() + 4'096);
  deflated.resize(compression_encode_buffer(deflated.data(), deflated.size(), image.pixels.data(), image.pixels.size(), nullptr, COMPRESSION_ZLIB));
  if (deflated.empty()) throw RuntimeError("Could not compress {}", path.string());

  // Each entry has its length, a name, a value, and padding to four bytes.
  std::vector<u8> keys;
  for (const auto entry : {std::string_view("KTXorientation\0rd\0", 18), std::string_view("KTXwriter\0OpenHotline\0", 22)}) {
    append(keys, static_cast<u32>(entry.size()));
    keys.insert(keys.end(), entry.begin(), entry.end());
    keys.resize((keys.size() + 3) / 4 * 4);
  }

  Header header;
  header.width = image.width;
  header.height = image.height;
  header.layers = image.layers;
  header.descriptorOffset = sizeof(header);
  header.descriptorSize = sizeof(descriptor);
  header.keysOffset = header.descriptorOffset + header.descriptorSize;
  header.keysSize = static_cast<u32>(keys.size());
  header.offset = header.keysOffset + header.keysSize;
  header.size = zlibHeader.size() + deflated.size() + zlibChecksum;
  header.pixelSize = image.pixels.size();

  std::vector<u8> file;
  file.reserve(header.offset + header.size);
  append(file, header);
  append(file, descriptor);
  file.insert(file.end(), keys.begin(), keys.end());
  append(file, zlibHeader);
  file.insert(file.end(), deflated.begin(), deflated.end());
  append(file, __builtin_bswap32(adler32(image.pixels)));
  gmx::writeBinaryFile(path, file);
}

}
