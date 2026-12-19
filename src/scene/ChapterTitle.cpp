#include "ChapterTitle.hpp"

#include "Film.hpp"
#include "Palette.hpp"
#include "ScreenFade.hpp"

#include <glm/common.hpp>

#include <string_view>

namespace openhotline {
namespace {

using namespace gm;

constexpr std::string_view number = "PRELUDE";
constexpr std::string_view title = "THE METRO";
constexpr std::array<std::string_view, 14> tips{
    "TIP: MELEE WEAPONS ARE SILENT", "TIP: GUNS ATTRACT ATTENTION", "TIP: YOU CAN THROW WEAPONS",
    "TIP: DON'T BE AFRAID OF DYING", "TIP: RECKLESSNESS IS REWARDED", "TIP: ENEMIES ARE PREDICTABLE",
    "TIP: USE DOORS STRATEGICALLY", "TIP: VARIATION IS REWARDING", "TIP: HIGH SCORES UNLOCK MASKS",
    "TIP: FOLLOW THE RED ARROWS", "TIP: PAY ATTENTION TO DETAILS", "TIP: BE FAST AND EFFICIENT",
    "TIP: YOU CAN SHOOT THROUGH SOME WALLS", "TIP: FINISH OFF FALLEN ENEMIES"};

// A position that moves to the left and comes back on the other side of the view.
f32 passing(f32 start, f32 distance, f32 width, f32 margin) {
  const auto lap = width + 2 * margin;
  const auto position = std::fmod(start * lap - distance, lap);
  return (position < 0 ? position + lap : position) - margin;
}

}

ChapterTitle::ChapterTitle(ChapterTitleArt art) : art_(std::move(art)) {
  std::uniform_real_distribution<f32> share(0, 1);
  tip_ = random_() % tips.size();
  for (auto& house : houses_) house = {share(random_), 0.75F + 0.25F * share(random_)};
}

void ChapterTitle::step() {
  ++steps_;
  previousFade_ = fade_;
  fade_ = steps_ > duration ? std::min(1.0F, fade_ + 1.0F / 36) : std::max(0.0F, fade_ - 1.0F / 18);
  for (auto& value : flicker_) value = std::uniform_real_distribution<f32>(0, 1)(random_);
}

GmxScene ChapterTitle::scene(f32 amount, f32 visibleWidth) const {
  GmxScene scene{.camera = {0, 0, std::max(480, static_cast<i32>(std::ceil(visibleWidth - 0.01F))), 270}, .vignette = viewVignette};
  const glm::vec2 view{scene.camera.width, scene.camera.height};
  const auto middle = view.x * 0.5F;
  auto& draws = scene.draws;
  const auto time = static_cast<f32>(steps_) + amount - 1;
  const auto dir = 90 + time * 0.25F;
  const auto sky = glm::mix(black, glm::mix(glm::mix(purple, teal, 0.5F + 0.5F * cosine(dir * 3.12F)), maroon, 0.125F - 0.125F * sine(dir * 1.73F)),
                            0.25F - 0.25F * sine(dir * 1.73F));
  draws.push_back(filledRectangle({0, 54}, {view.x, view.y - 64}, pack(sky), Gradient{pack(black), false}));
  for (const auto& house : houses_) {
    const auto x = passing(house.start, house.scale * house.scale * house.scale * 3 * time, view.x, 100);
    // The frames turn the house as it passes.
    const auto frame = std::clamp(std::round(9 - x * 9 / view.x), 0.0F, static_cast<f32>(art_.houses.size() - 1));
    auto pose = art_.houses[static_cast<usize>(frame)];
    pose.position = {x, 80 - house.scale * 32};
    pose.scale = glm::vec2(house.scale);
    pose.color = pack(black);
    draws.push_back(std::move(pose));
  }
  for (usize index = 0; index < 5; ++index) {
    auto pose = art_.palms[index * 3 % art_.palms.size()];
    pose.position = {passing(static_cast<f32>(index) / 5, 8 * time, view.x, 60), view.y + 65};
    pose.color = pack(black);
    draws.push_back(std::move(pose));
  }

  // A light moves along the words from the left. Each letter burns in its light and cools down behind it.
  const auto light = -192 + 3 * time;
  std::vector<SpriteDraw> words;
  const auto center = glm::vec2(middle, 128);
  const auto line = [&](glm::vec2 offset, f32 level) {
    appendText(words, art_.number, number, {.anchor = center + offset, .alignment = {0.5F, 0.5F}}, pack(glm::mix(white, black, level)));
  };
  line({1, -35}, 0.5F - 0.5F * sine(light * 2));
  line({0, -36}, 0.5F + 0.5F * cosine(light * 2));
  auto x = -textWidth(art_.title, title) * 0.5F;
  for (usize index = 0; index < title.size(); ++index) {
    const auto letter = title.substr(index, 1);
    const auto place = center.x + x;
    // The light of GMX starts at the edge of its own view.
    const auto distance = light + center.x - 240 - place;
    const auto glow = std::round(15 - std::abs(distance) * 0.1F);
    const auto passed = distance > 0;
    x += textWidth(art_.title, letter);
    if (!passed && glow < 1) continue;
    const auto direction = glm::degrees(std::atan2(64.0F, -distance));
    const auto flicker = flicker_[index];
    const auto ember = glm::mix(orange, maroon, flicker);
    const auto dark = glm::mix(glm::mix(black, maroon, flicker), glm::mix(red, orange, 1 - flicker), 0.5F - 0.5F * cosine((place - center.x) * 0.25F - light * 1.5F));
    const auto cooled = std::clamp((distance - 140) / 3 * 0.025F, 0.0F, 1.0F);
    for (f32 layer = 0; layer < std::max(1.0F, glow); ++layer) {
      const auto color = glow > 1 ? glm::mix(orange, white, layer / 15) : glm::mix(ember, dark, cooled);
      appendText(words, art_.title, letter, {.anchor = glm::vec2(place, center.y) + layer * glm::vec2(cosine(direction), -sine(direction)),
                                             .alignment = {0, 0.5F}}, pack(color));
    }
  }
  const auto first = draws.size();
  appendOutlined(draws, std::move(words));
  turn(std::span(draws).subspan(first), view * 0.5F, -3 * sine(dir * 3.33F));

  draws.push_back(filledRectangle({0, 0}, {view.x, 55}, pack(black)));
  draws.push_back(filledRectangle({0, view.y - 65}, view, pack(black)));
  std::vector<SpriteDraw> tip;
  appendText(tip, art_.tip, tips[tip_], {.anchor = {middle, view.y - 58}, .alignment = {0.5F, 0.5F}}, pack(darkGray));
  appendOutlined(draws, std::move(tip));
  const auto fade = glm::mix(previousFade_, fade_, amount);
  if (fade > 0) draws.push_back(screenFade(steps_ > duration ? -fade : fade, view));
  return scene;
}

}
