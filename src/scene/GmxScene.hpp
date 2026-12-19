#pragma once

#include <glm/vec2.hpp>

#include <cstdint>
#include <filesystem>
#include <optional>
#include <vector>

namespace openhotline {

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
  glm::vec2 position{0, 0};
  glm::vec2 origin{0, 0};
  glm::vec2 scale{1, 1};
  float rotation = 0;
  std::uint32_t color = 0xffffffff;
  int depth = 0;
  std::optional<ShadowGradient> shadow;
};

struct SceneVignette {
  float radius;
  std::uint32_t edgeColor;
};

struct GmxScene {
  PixelRect camera;
  std::uint32_t clearColor = 0xff000000;
  std::vector<SpriteDraw> draws;
  std::optional<SceneVignette> vignette;
};

enum class SceneView { Camera, Room };

GmxScene loadGmxScene(const std::filesystem::path& room, SceneView view = SceneView::Camera);

}
