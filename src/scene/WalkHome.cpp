#include "WalkHome.hpp"

#include "Film.hpp"
#include "Palette.hpp"
#include "ScreenFade.hpp"

#include <glm/common.hpp>

#include <algorithm>

namespace openhotline {
using namespace gm;
namespace {

// How far the eyelids move, how fast, and for how many steps they stay there.
struct Lids {
  f32 height;
  f32 speed;
  i32 wait = 0;
};
constexpr std::array lids{Lids{110, 0.25F}, Lids{140, 1}, Lids{60, 0.5F, 60}, Lids{140, 1},
                          Lids{80, 0.25F}, Lids{140, 0.5F}, Lids{119, 0.25F}, Lids{140, 0.5F}};

}

WalkHome::WalkHome(CityArt art)
    : art_(std::move(art)), phase_(std::uniform_real_distribution<f32>(0, 360)(random_)), noise_(std::uniform_real_distribution<f32>(0, 1)(random_)) {}

void WalkHome::step() {
  ++steps_;
  previousFade_ = fade_;
  fade_ = std::max(0.0F, fade_ - 1.0F / 18);
  previousHeight_ = height_;
  if (stage_ < lids.size()) {
    const auto& [height, speed, wait] = lids[stage_];
    if (height_ != height) height_ += std::clamp(height - height_, -speed, speed);
    else if (waited_++ >= wait) {
      finished_ = ++stage_ == lids.size();
      waited_ = 0;
    }
  }
  const auto below = [&](f32 limit) { return std::uniform_real_distribution<f32>(0, limit)(random_); };
  noise_ = std::clamp(noise_ + 0.05F - below(0.1F), 0.0F, 1.0F);
  // make_color_hsv with a random hue, saturation and value.
  const auto hue = below(1);
  const auto saturation = below(1);
  const auto value = below(1);
  const auto channel = [&](f32 shift) {
    const auto pure = std::clamp(std::abs(std::fmod(hue + shift, 1.0F) * 6 - 3) - 1, 0.0F, 1.0F);
    return value * (1 - saturation * (1 - pure)) * noise_;
  };
  noiseColor_ = pack({channel(1), channel(2.0F / 3), channel(1.0F / 3)});
}

GmxScene WalkHome::scene(f32 amount, f32 visibleWidth) const {
  GmxScene scene{.camera = {0, 0, std::max(480, static_cast<i32>(std::ceil(visibleWidth - 0.01F))), 270}, .vignette = viewVignette};
  const glm::vec2 view{scene.camera.width, scene.camera.height};
  auto& draws = scene.draws;
  const auto time = static_cast<f32>(steps_) + amount - 1;
  const auto dir = phase_ + time * 0.25F;
  const auto wave = sine(dir * 1.73F);
  const auto top = glm::mix(red, orange, 0.7F + 0.25F * cosine(dir));
  const auto bottom = glm::mix(yellow, glm::mix(glm::mix(white, fuchsia, 0.25F + 0.2F * cosine(dir * 3.12F)), white, 0.625F - 0.225F * wave), 0.5F - 0.5F * wave);
  draws.push_back(filledRectangle({0, 60}, {view.x, view.y - 60}, pack(top), Gradient{pack(bottom), false}));
  const auto first = draws.size();
  // He is five times slower than his car, and the city sways with him.
  street_.append(draws, art_, view, time, 0.6F, 2);
  turn(std::span(draws).subspan(first), view * 0.5F, 3.5F * cosine(dir * 4));

  const auto fade = glm::mix(previousFade_, fade_, amount);
  if (fade > 0) draws.push_back(screenFade(fade, view));
  const auto& noise = art_.noise[static_cast<usize>(dir) % art_.noise.size()];
  for (f32 y = 0; y < view.y; y += static_cast<f32>(noise.source.height)) {
    for (f32 x = 0; x < view.x; x += static_cast<f32>(noise.source.width)) {
      auto& tile = draws.emplace_back(noise);
      tile.position = {x, y};
      tile.color = noiseColor_;
      tile.additive = true;
    }
  }
  appendBars(draws, view, glm::mix(previousHeight_, height_, amount));
  return scene;
}

}
