#include "CityDrive.hpp"
#include "Film.hpp"
#include "Palette.hpp"
#include "ScreenFade.hpp"
#include <glm/common.hpp>

namespace oh {
namespace {

using namespace gm;

// A position that leaves the view on one side and comes back on the other.
f32 passing(f32 start, f32 distance, f32 width, f32 margin) {
  const auto lap = width + 2 * margin;
  const auto position = std::fmod(start * lap + distance, lap);
  return (position < 0 ? position + lap : position) - margin;
}

}

CityStreet::CityStreet(std::mt19937& random) {
  std::uniform_real_distribution<f32> share(0, 1);
  for (auto& house : houses_) house = {share(random), 0.75F + 0.25F * share(random)};
}

void CityStreet::append(std::vector<SpriteDraw>& draws, const CityArt& art, glm::vec2 view, f32 steps, f32 houses, f32 palms) const {
  for (const auto& house : houses_) {
    const auto x = passing(house.start, houses * house.scale * house.scale * house.scale * steps, view.x, 100);
    // The frames turn the house as it passes.
    const auto frame = std::clamp(std::round(9 - x * 9 / view.x), 0.0F, static_cast<f32>(art.houses.size() - 1));
    auto pose = art.houses[static_cast<usize>(frame)];
    // In a tall window they grow, so their roofs stay behind the upper bar and they still reach the lower one.
    pose.position = {x, 80 - house.scale * 32};
    pose.scale = {house.scale, house.scale + (view.y - 270) / static_cast<f32>(pose.source.height)};
    pose.color = pack(black);
    draws.push_back(std::move(pose));
  }
  for (usize index = 0; index < 5; ++index) {
    auto pose = art.palms[index * 3 % art.palms.size()];
    pose.position = {passing(static_cast<f32>(index) / 5, palms * steps, view.x, 60), view.y + 65};
    pose.color = pack(black);
    draws.push_back(std::move(pose));
  }
}

CityDrive::CityDrive(CityArt art) : art_(std::move(art)), phase_(std::uniform_real_distribution<f32>(0, 360)(random_)) {}

void CityDrive::step() {
  ++steps_;
  previousFade_ = fade_;
  fade_ = steps_ > duration ? std::min(1.0F, fade_ + 1.0F / 36) : std::max(0.0F, fade_ - 1.0F / 18);
}

GmxScene CityDrive::scene(f32 amount, glm::vec2 visible) const {
  GmxScene scene{.camera = sceneCamera(visible), .vignette = viewVignette};
  const glm::vec2 view{scene.camera.width, scene.camera.height};
  const auto time = static_cast<f32>(steps_) + amount - 1;
  const auto dir = phase_ + time * 0.25F;
  const auto top = glm::mix(navy, black, 0.7F + 0.25F * cosine(dir));
  const auto wave = sine(dir * 1.73F);
  const auto bottom = glm::mix(purple, glm::mix(glm::mix(fuchsia, red, 0.5F + 0.5F * cosine(dir * 3.12F)), black, 0.625F - 0.225F * wave), 0.5F - 0.5F * wave);
  scene.draws.push_back(filledRectangle({0, 60}, {view.x, view.y - 60}, pack(top), Gradient{pack(bottom), false}));
  street_.append(scene.draws, art_, view, time, 1);
  appendBars(scene.draws, view, 60);
  const auto fade = glm::mix(previousFade_, fade_, amount);
  if (fade > 0) scene.draws.push_back(screenFade(steps_ > duration ? -fade : fade, view));
  return scene;
}

}
