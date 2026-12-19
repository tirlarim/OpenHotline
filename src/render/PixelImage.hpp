#pragma once

#include <types/types.h>

#include <filesystem>
#include <vector>

namespace openhotline {

// Premultiplied RGBA8 pixels without padding, from the top row down.
struct PixelImage {
  u32 width = 0;
  u32 height = 0;
  std::vector<u8> pixels;
};

// Reads the KTX2 files that resources/pack_assets.py writes: one lossless RGBA8 image, compressed with zlib.
PixelImage readImage(const std::filesystem::path& path);

}
