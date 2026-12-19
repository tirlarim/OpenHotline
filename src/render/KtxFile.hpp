#pragma once

#include <types/types.h>

#include <filesystem>
#include <vector>

namespace openhotline {

// Premultiplied RGBA8 pixels without padding. The rows go from the top down, and the layers follow one another.
struct PixelLayers {
  u32 width = 0;
  u32 height = 0;
  u32 layers = 0;
  std::vector<u8> pixels;
};

// A KTX2 file with one lossless 2D array texture, compressed with zlib.
PixelLayers readKtx(const std::filesystem::path& path);
void writeKtx(const std::filesystem::path& path, const PixelLayers& image);

}
