#pragma once

#include <types/types.h>

#include <filesystem>
#include <vector>

namespace openhotline {

// Premultiplied RGBA8 pixels without padding, from the top row down.
struct PngImage {
  i32 width = 0;
  i32 height = 0;
  std::vector<u8> pixels;
};

// The build and the tests read PNG files. The game has only the atlas.
PngImage readPng(const std::filesystem::path& path);

}
