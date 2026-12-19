#pragma once

#include <types/types.h>

#include <glm/vec2.hpp>

#include <filesystem>
#include <optional>
#include <vector>

namespace openhotline {

struct PixelRect {
  i32 x = 0;
  i32 y = 0;
  i32 width = 0;
  i32 height = 0;
};

struct ShadowGradient {
  u32 endColor;
  bool horizontal;
};

struct SpriteDraw {
  std::filesystem::path texture;
  PixelRect source;
  glm::vec2 position{0, 0};
  glm::vec2 origin{0, 0};
  glm::vec2 scale{1, 1};
  f32 rotation = 0;
  u32 color = 0xffffffff;
  i32 depth = 0;
  std::optional<ShadowGradient> shadow;
};

struct SceneVignette {
  f32 radius;
  f32 radiusVariation;
  u32 edgeColor;
  u32 maxEdgeColor;
};

struct GmxScene {
  PixelRect camera;
  u32 clearColor = 0xff000000;
  std::vector<SpriteDraw> draws;
  std::optional<SceneVignette> vignette;
};

enum class SceneView { Camera, Room };

struct ScanlineArt {
  PixelRect gui;
  SpriteDraw tile;
};

GmxScene loadGmxScene(const std::filesystem::path& room, SceneView view = SceneView::Camera);
ScanlineArt loadGmxScanlines(const std::filesystem::path& rooms);

}
