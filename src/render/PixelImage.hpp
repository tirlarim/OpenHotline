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

// Reads a PNG file of a GMX checkout, or the KTX2 file with the same pixels from the app bundle.
PixelImage readImage(const std::filesystem::path& path);
// Reads the files that resources/pack_assets.py writes: one lossless RGBA8 image, compressed with zlib.
PixelImage readKtxImage(const std::filesystem::path& path);

}
