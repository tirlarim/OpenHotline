#include "EndCredits.hpp"
#include "Angles.hpp"
#include "Film.hpp"
#include "Palette.hpp"
#include "ScreenFade.hpp"
#include <glm/common.hpp>
#include <array>
#include <cmath>
#include <ranges>
#include <span>
#include <string>

namespace oh {
namespace {

using namespace gm;

constexpr i32 pageDuration = 320;
constexpr i32 fadeLimit = 180;
// In the view of GMX, and in the largest one.
constexpr f32 blotCount = 24;
constexpr usize blotLimit = 120;
constexpr glm::vec2 gmxView{480, 270};
constexpr f32 lastBlotFrame = 28;
// GMX covers 60 pixels above and below, which leaves only half of the picture. The other pages have this height.
constexpr f32 barHeight = 15;
// The list rolls by one pixel in six steps and stops when its last line is in the middle.
constexpr f32 rollSpeed = 1.0F / 6;
constexpr f32 rollLength = 70;
// The picture of the blots is three times as fine as the view, unless the window is so narrow that no texture is as tall.
constexpr f32 trailScale = 3;
constexpr f32 trailLimit = 8'192;

void appendLines(std::vector<SpriteDraw>& draws, const Font& font, std::span<const std::string> lines, glm::vec2 top, u32 color, f32 low, f32 high) {
  const auto height = lineHeight(font);
  for (const auto& line : lines) {
    if (top.y > low - height && top.y < high) appendText(draws, font, line, {.anchor = top, .alignment = {0.5F, 0}}, color);
    top.y += height;
  }
}

}

EndCredits::EndCredits(EndCreditsArt art)
    : art_(std::move(art)), listHeight_(lineHeight(art_.list) * static_cast<f32>(art_.words.list.size())) {
  for (usize index = 0; index < blotLimit; ++index) {
    blots_.push_back(makeBlot());
    blots_.back().frame = below(27);
  }
}

f32 EndCredits::below(f32 limit) { return std::uniform_real_distribution<f32>(0, limit)(random_); }

EndCredits::Blot EndCredits::makeBlot() {
  return {.place = {below(1), below(1)}, .moved = {0, 0}, .angle = below(360), .scale = 0.7F + below(0.4F), .growth = below(0.02F), .frame = 0, .speed = 0.2F + below(0.1F),
          .drift = 0.2F * directionVector(below(360)), .yellow = below(1)};
}

bool EndCredits::rolledOut() const { return rolled_ >= listHeight_ + rollLength; }

f32 EndCredits::volume() const { return leaving_ ? static_cast<f32>(fadeSteps_) / fadeLimit : 1; }

void EndCredits::step(bool pressed) {
  ++steps_;
  flicker_ = below(0.05F);
  previousFade_ = fadeSteps_;
  fadeSteps_ = leaving_ ? std::max(0, fadeSteps_ - 5) : std::min(fadeLimit, fadeSteps_ + 10);
  if (pressed && rolledOut()) leave();
  for (auto& blot : blots_) {
    blot.angle += 0.1F - below(0.2F);
    blot.scale += blot.growth;
    blot.frame += blot.speed;
    blot.moved += blot.drift;
    blot.yellow = below(1);
    if (blot.frame >= lastBlotFrame) blot = makeBlot();
  }

  const auto& pages = art_.words.pages;
  if (--wait_ == 0) {
    wait_ = pageDuration;
    fades_ = true;
    const bool last = page_ + 1 == pages.size();
    topicFades_ = last || pages[page_ + 1]->topic != pages[page_]->topic;
    rolls_ = rolls_ || last;
  }
  constexpr f32 fadeSpeed = 0.01F;
  if (!fades_) {
    topicAlpha_ = std::min(1.0F, topicAlpha_ + fadeSpeed);
    nameAlpha_ = std::min(1.0F, nameAlpha_ + fadeSpeed);
  } else {
    if (topicFades_) topicAlpha_ = std::max(0.0F, topicAlpha_ - fadeSpeed);
    nameAlpha_ = std::max(0.0F, nameAlpha_ - fadeSpeed);
    if (nameAlpha_ == 0 && page_ + 1 < pages.size()) {
      ++page_;
      fades_ = topicFades_ = false;
    }
  }
  previousRolled_ = rolled_;
  if (rolls_ && !rolledOut()) rolled_ += rollSpeed;
}

GmxScene EndCredits::scene(f32 amount, glm::vec2 visible) const {
  GmxScene scene{.camera = sceneCamera(visible), .vignette = viewVignette};
  const glm::vec2 view{scene.camera.width, scene.camera.height};
  const auto middle = view.x * 0.5F;
  const auto dir = (static_cast<f32>(steps_) + amount - 1) * 2;
  auto& draws = scene.draws;

  auto sky = filledRectangle({0, barHeight}, {view.x, view.y - barHeight}, pack(black));
  const auto night = [&](f32 speed) { return pack(glm::mix(black, navy, 0.1F + 0.1F * cosine(dir * speed))); };
  const auto glow = pack(glm::mix(maroon, red, 0.4F + 0.3F * cosine(dir * 0.76F) + flicker_));
  sky.corners = std::array{night(0.5F), night(2), glow, glow};
  draws.push_back(std::move(sky));

  const auto& pages = art_.words.pages;
  const auto angle = rolls_ && topicAlpha_ <= 0.05F ? 0.0F : 2 * cosine((rolls_ ? static_cast<f32>(pages.size()) * pageDuration * 2 : dir) * 0.2F);
  const auto tint = glm::mix(glm::mix(fuchsia, aqua, 0.5F + 0.5F * cosine(dir * 0.4F)), glm::mix(yellow, lime, 0.5F + 0.5F * cosine(dir)), 0.5F + 0.5F * cosine(dir * 0.1F));
  // Every window has its own picture, so the blots stay round and as dense as in GMX.
  const auto fineness = std::min(trailScale, trailLimit / std::max(view.x, view.y));
  scene.trail = PictureTrail{.size = glm::ivec2(view * fineness), .draws = {}, .step = static_cast<u64>(steps_), .place = draws.size(),
                             .angle = angle, .color = pack(tint, 0.4F)};
  const auto shown = std::lround(blotCount * view.x * view.y / (gmxView.x * gmxView.y));
  for (const auto& blot : blots_ | std::views::take(shown)) {
    auto pose = art_.blot[std::min(static_cast<usize>(blot.frame), art_.blot.size() - 1)];
    pose.position = (blot.place * view + blot.moved) * fineness;
    pose.rotation = blot.angle;
    pose.scale = glm::vec2(blot.scale * fineness);
    pose.color = pack(glm::mix(white, yellow, blot.yellow));
    scene.trail->draws.push_back(std::move(pose));
  }

  const auto back = glm::mix(yellow, orange, 0.5F + 0.5F * cosine(dir));
  const auto front = glm::mix(lime, aqua, 0.5F + 0.5F * cosine(dir * 1.24F));
  std::vector<SpriteDraw> words;
  if (topicAlpha_ > 0) {
    const auto& topic = pages[page_]->topic;
    const glm::vec2 place{middle, view.y * 0.3F + 12};
    appendText(words, art_.topic, topic, {.anchor = place + glm::vec2(2), .alignment = {0.5F, 0}}, pack(back, topicAlpha_));
    appendText(words, art_.topic, topic, {.anchor = place, .alignment = {0.5F, 0}}, pack(front, topicAlpha_));
  }
  // Twelve copies of the names come together from both sides.
  const auto names = nameLines(pages[page_]->names);
  constexpr i32 layers = 12;
  for (i32 layer = 0; layer < layers && nameAlpha_ > 0; ++layer) {
    const auto level = static_cast<f32>(layer);
    const auto spread = (1 - nameAlpha_) * (60 + level * 4) * (layer % 2 == 1 ? 1.0F : -1.0F);
    const auto color = glm::mix(glm::mix(teal, aqua, 0.5F + 0.5F * cosine(dir)), glm::mix(fuchsia, white, 0.5F + 0.5F * cosine(dir * 1.72F)), level / layers);
    appendLines(words, art_.name, names, {middle + 6 - level + spread, view.y * 0.4F + 18 - level}, pack(color, nameAlpha_), 0, view.y);
  }
  if (rolls_) {
    // From below the picture until the last line is in its middle, in every window in the same time.
    const auto share = std::min(1.0F, glm::mix(previousRolled_, rolled_, amount) / (listHeight_ + rollLength));
    const glm::vec2 top{middle, glm::mix(view.y - barHeight + 2, view.y * 0.5F + 7 - listHeight_, share)};
    for (const auto& [offset, color] : {std::pair{1.0F, back}, std::pair{0.0F, front}}) {
      appendLines(words, art_.list, art_.words.list, top + glm::vec2(offset), pack(color), 0, view.y);
    }
  }
  const auto first = draws.size();
  appendOutlined(draws, std::move(words));
  turn(std::span(draws).subspan(first), view * 0.5F, angle);
  appendBars(draws, view, barHeight);
  const auto fade = 1 - glm::mix(static_cast<f32>(previousFade_), static_cast<f32>(fadeSteps_), amount) / fadeLimit;
  if (fade > 0) draws.push_back(screenFade(leaving_ ? -fade : fade, view));
  return scene;
}

}
