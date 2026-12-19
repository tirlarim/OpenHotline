#pragma once

#include "GmxScene.hpp"

#include <types/types.h>

#include <glm/vec2.hpp>

#include <algorithm>
#include <cmath>

namespace openhotline {

// The part of a window that shows a scene, in pixels, and the size of that scene in GMX units.
struct ViewFit {
  glm::dvec2 origin;
  glm::dvec2 size;
  glm::vec2 view;
};

enum class ViewMode {
  // Show the whole scene and nothing else. Other window shapes get empty edges.
  Contain,
  // Keep the height and show more to the sides of a wide window. A tall window gets empty top and bottom edges.
  ExtendWidth,
  // Fill the window and show more of the world in the longer direction.
  Fill
};

// The scale is not rounded, so a resized window never leaves a border that the scene could fill.
inline ViewFit fitView(glm::dvec2 window, PixelRect scene, ViewMode mode) {
  const glm::dvec2 base(scene.width, scene.height);
  const auto scale = std::min(window.x / base.x, window.y / base.y);
  auto view = base;
  if (mode != ViewMode::Contain) view.x = window.x / scale;
  if (mode == ViewMode::Fill) view.y = window.y / scale;
  const auto size = view * scale;
  return {(window - size) * 0.5, size, glm::vec2(view)};
}

}
