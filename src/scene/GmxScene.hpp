#pragma once
#include <types/types.h>
#include <glm/vec2.hpp>
#include <array>
#include <filesystem>
#include <optional>
#include <vector>

namespace oh {

struct PixelRect {
  i32 x = 0;
  i32 y = 0;
  i32 width = 0;
  i32 height = 0;
};

struct Gradient {
  u32 endColor;
  bool horizontal;
};

struct SpriteDraw {
  // The name of an image in the atlas, such as "sprToken_0", or one of the generated images below.
  std::filesystem::path texture;
  PixelRect source;
  glm::vec2 position{0, 0};
  glm::vec2 origin{0, 0};
  glm::vec2 scale{1, 1};
  f32 rotation = 0;
  u32 color = 0xffffffff;
  i32 depth = 0;
  // Blends from the color to another one across the rectangle.
  std::optional<Gradient> gradient;
  // Separate colors for the top-left, top-right, bottom-left and bottom-right corners.
  std::optional<std::array<u32, 4>> corners;
  // Moves the bottom-left corner to the right, which leans the left edge.
  f32 slant = 0;
  // Adds the sprite to the picture instead of covering it.
  bool additive = false;
  // Keeps only the shape of the sprite and fills it with white, before the color.
  bool white = false;
  // One of many layers on a GMX surface. Each layer has a dark edge there, which keeps the letters of a thick text apart.
  bool surface = false;
  // Uses BlendMode::Subtract: the picture loses the colors of the image and of the draw.
  bool subtract = false;
  // Blends neighboring pixels, for a picture that is no pixel art. Its source must leave out the edge of the image.
  bool smooth = false;
};

// Images that the renderer generates.
// White pixels, to fill a rectangle with the draw color.
inline const std::filesystem::path solidTexture{"builtin:solid"};
// White pixels that add the draw color to the picture.
inline const std::filesystem::path additiveTexture{"builtin:additive"};
// A 128-pixel circle that adds the draw color and fades to its edge.
inline const std::filesystem::path lightTexture{"builtin:light"};
inline constexpr i32 lightTextureSize = 128;

// A circle that takes its colors out of the picture.
struct SceneVignette {
  // The view that the radius belongs to. The circle stretches with a view of another shape.
  glm::vec2 view;
  f32 radius;
  f32 radiusVariation;
  u32 edgeColor;
  u32 maxEdgeColor;
  // What the middle of the circle takes away.
  u32 centerColor = 0xff000000;
};

// objEffector and drawVignette darken every view with this circle.
inline constexpr SceneVignette viewVignette{.view = {480, 270}, .radius = 288, .radiusVariation = 24, .edgeColor = 0xff9f3f00, .maxEdgeColor = 0xffbf7f00};

// A picture that is drawn into itself again in every step, a little larger and around its middle, with new sprites on top.
struct PictureTrail {
  // The picture fills the whole view. With another size, it goes on from the stretched picture before it.
  glm::ivec2 size;
  // In pixels of the trail.
  std::vector<SpriteDraw> draws;
  u64 step = 0;
  // The trail adds its light to the scene after this many draws of it.
  usize place = 0;
  f32 angle = 0;
  u32 color = 0xffffffff;
};

struct GmxScene {
  PixelRect camera;
  u32 clearColor = 0xff000000;
  std::vector<SpriteDraw> draws;
  std::optional<SceneVignette> vignette;
  std::optional<PictureTrail> trail;
};

// The cameras of the full-screen scenes. They get what the window shows, in GMX pixels, which is never less than the GMX view.
// The whole window.
PixelRect fullCamera(glm::vec2 visible);
// More to the sides, but the height of GMX. A window taller than 16:9 keeps empty edges above and below.
PixelRect wideCamera(glm::vec2 visible);

enum class SceneView { Camera, Room };

struct ScanlineArt {
  PixelRect gui;
  SpriteDraw tile;
};

GmxScene loadGmxScene(const std::filesystem::path& room, SceneView view = SceneView::Camera);
ScanlineArt loadGmxScanlines(const std::filesystem::path& rooms);

}
