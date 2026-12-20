#include "Decoration.hpp"

#include <glm/trigonometric.hpp>

#include <algorithm>
#include <cmath>
#include <utility>

namespace oh {
namespace {

// objSurveillanceCamera turns by 30 degrees to each side and waits for two seconds there.
f32 cameraTurn(i32 steps) {
  constexpr i32 way = 300;
  constexpr i32 rest = 120;
  const auto phase = steps % (2 * (way + rest));
  const auto turn = -30 + 0.2F * static_cast<f32>(std::min(phase % (way + rest), way));
  return phase < way + rest ? turn : -turn;
}

}

void appendDecoration(std::vector<SpriteDraw>& draws, const Decoration& decoration, i32 ticks) {
  const auto length = static_cast<f32>(decoration.frames.size());
  auto frame = decoration.firstFrame + decoration.frameSpeed * static_cast<f32>(ticks);
  if (decoration.pause > 0) frame = std::max(0.0F, std::fmod(frame, length + decoration.pause * decoration.frameSpeed) - decoration.pause * decoration.frameSpeed);
  auto pose = decoration.frames[static_cast<usize>(frame) % decoration.frames.size()];
  if (const auto& drift = decoration.drift) {
    // The way there and back along each side of the area.
    const auto glide = [&](f32 start, f32 velocity, f32 low, f32 high) {
      const auto length = high - low;
      const auto way = std::fmod(start - low + velocity * static_cast<f32>(ticks), 2 * length);
      const auto passed = way < 0 ? way + 2 * length : way;
      return low + (passed < length ? passed : 2 * length - passed);
    };
    pose.position = {glide(pose.position.x, drift->velocity.x, drift->area.left, drift->area.right),
                     glide(pose.position.y, drift->velocity.y, drift->area.top, drift->area.bottom)};
    pose.rotation -= std::abs(drift->velocity.x) * static_cast<f32>(ticks);
  }
  if (decoration.tour) pose.rotation += cameraTurn(ticks + *decoration.tour);
  if (decoration.shadow) {
    auto shade = pose;
    shade.position += *decoration.shadow;
    shade.color = 0x80000000;
    draws.push_back(std::move(shade));
  }
  draws.push_back(pose);
}

}
