#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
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

struct ShadowGradient {
  std::uint32_t endColor;
  bool horizontal;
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
  std::optional<ShadowGradient> shadow;
};

struct GmxScene {
  PixelRect camera;
  std::uint32_t clearColor = 0xff000000;
  std::vector<SpriteDraw> draws;
};

enum class SceneView { Camera, Room };

GmxScene loadGmxScene(const std::filesystem::path& room, SceneView view = SceneView::Camera);

}
