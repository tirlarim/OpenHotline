#include "Sauna.hpp"

#include "Palette.hpp"

#include <glm/common.hpp>

namespace openhotline {
namespace {

// Each cloud turns into the next one in this time.
constexpr i32 cloudSteps = 100;

}

void appendSteam(std::vector<SpriteDraw>& draws, const Steam& steam, i32 ticks) {
  const auto light = glm::mix(gm::gray, gm::lightGray, 0.5F + 0.5F * gm::cosine(static_cast<f32>(ticks) * 3));
  const auto next = static_cast<f32>(ticks % cloudSteps) / cloudSteps;
  const auto index = static_cast<usize>(ticks / cloudSteps);
  const auto append = [&](usize cloud, f32 strength) {
    auto pose = steam.clouds[cloud % steam.clouds.size()];
    pose.color = gm::pack(light * strength);
    draws.push_back(std::move(pose));
  };
  append(index, 1 - next);
  append(index + 1, next);
}

}
