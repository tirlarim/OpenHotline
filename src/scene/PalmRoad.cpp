#include "PalmRoad.hpp"

#include "Palette.hpp"

namespace openhotline {
namespace {

constexpr f32 growth = 1.01F;
constexpr i32 interval = 45;
// Far outside of a wide window.
constexpr f32 limit = 1'000;

}

PalmRoad::PalmRoad(f32 start) : start_(start) {
  for (auto distance = start; distance < limit; distance *= std::pow(growth, static_cast<f32>(interval))) {
    palms_.push_back({distance, random_()});
  }
}

void PalmRoad::step() {
  for (auto& palm : palms_) palm.distance *= growth;
  std::erase_if(palms_, [](const Palm& palm) { return palm.distance > limit; });
  if (++steps_ % interval == 0) palms_.push_back({start_, random_()});
}

void PalmRoad::append(std::vector<SpriteDraw>& draws, std::span<const SpriteDraw> art, glm::vec2 horizon, f32 height,
                      glm::vec3 color, f32 amount) const {
  for (const auto& palm : palms_) {
    const auto distance = palm.distance * std::pow(growth, amount - 1);
    const auto size = distance / 240;
    for (const auto side : {-1.0F, 1.0F}) {
      auto pose = art[palm.frame % art.size()];
      pose.origin = {0, 0};
      pose.position = {horizon.x + side * distance, horizon.y - height * size};
      pose.scale = {side * size, size * 2};
      pose.color = gm::pack(color);
      pose.gradient = Gradient{gm::pack(gm::black), false};
      pose.additive = true;
      draws.push_back(std::move(pose));
    }
  }
}

}
