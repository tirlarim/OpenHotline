#include "ScreenFade.hpp"

#include <glm/common.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec3.hpp>

#include <algorithm>
#include <cmath>
#include <utility>

namespace openhotline {
namespace {

u32 pack(glm::vec3 rgb) {
  rgb = glm::clamp(rgb, 0.0F, 1.0F);
  return 0xff000000U | static_cast<u32>(std::lround(rgb.r * 255)) | (static_cast<u32>(std::lround(rgb.g * 255)) << 8) |
         (static_cast<u32>(std::lround(rgb.b * 255)) << 16);
}

}

SpriteDraw screenFade(f32 fade, glm::vec2 size) {
  constexpr glm::vec3 white{1, 1, 1}, aqua{0, 1, 1}, fuchsia{1, 0, 1};
  const auto amount = glm::radians(180.0F * (1 - std::abs(fade)));
  const auto level = 0.5F + 0.5F * std::cos(amount);
  const auto edge = std::abs(std::sin(amount));
  auto first = pack(glm::mix(aqua, white, level) * level);
  auto last = std::abs(fade) >= 0.5F ? pack(white) : pack(glm::mix(fuchsia, white, edge) * edge);
  if (fade < 0) std::swap(first, last);
  return {.source = {0, 0, 1, 1}, .scale = size, .color = first, .gradient = Gradient{last, true}, .subtract = true};
}

}
