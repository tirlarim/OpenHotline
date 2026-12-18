#pragma once

#include <cstdint>
#include <filesystem>
#include <vector>

namespace openhotline {

struct Point {
  float x = 0;
  float y = 0;
};

struct PixelRect {
  int x = 0;
  int y = 0;
  int width = 0;
  int height = 0;
};

struct SpriteDraw {
  std::filesystem::path texture;
  PixelRect source;
  Point position;
  Point origin;
  Point scale{1, 1};
  float rotation = 0;
  std::uint32_t color = 0xffffffff;
  int depth = 0;
};

struct GmxScene {
  PixelRect camera;
  std::uint32_t clearColor = 0xff000000;
  std::vector<SpriteDraw> draws;
};

GmxScene loadGmxScene(const std::filesystem::path& room);

}
