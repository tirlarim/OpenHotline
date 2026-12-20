#include "VignetteFlicker.hpp"
#include "SpriteQuads.hpp"
#include <glm/trigonometric.hpp>
#include <cmath>

namespace oh {

void VignetteFlicker::append(std::vector<SpriteVertex>& vertices, const SceneVignette& vignette, u64 step) {
  if (step_ != step) {
    std::uniform_real_distribution<f32> amount(0, 1);
    radius_ = amount(random_);
    tint_ = amount(random_);
    step_ = step;
  }
  const auto radius = (vignette.radius + radius_ * vignette.radiusVariation) * 2.0F / vignette.view;
  const auto start = rgba(vignette.edgeColor);
  const auto color = start + (rgba(vignette.maxEdgeColor) - start) * tint_;
  const auto center = rgba(vignette.centerColor);
  const auto edge = [&](usize segment) {
    const auto angle = glm::radians(360.0F * static_cast<f32>(segment) / static_cast<f32>(segments));
    return SpriteVertex{{std::cos(angle) * radius.x, std::sin(angle) * radius.y}, {}, color, 1, 0, 0, 0};
  };
  for (usize segment = 0; segment < segments; ++segment) {
    vertices.push_back({{}, {}, center, 1, 0, 0, 0});
    vertices.push_back(edge(segment));
    vertices.push_back(edge(segment + 1));
  }
}

}
