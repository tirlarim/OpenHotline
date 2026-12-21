#include "Results.hpp"
#include "Film.hpp"
#include "Palette.hpp"
#include "Texts.hpp"
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <algorithm>
#include <array>
#include <cmath>

// objMaskUnlock and objWeaponUnlock: the pages with a new mask or a new weapon.
namespace oh {
namespace {

using namespace gm;

// The first pictures show the weapons that nobody has to unlock.
constexpr i32 knownWeapons = 7;
constexpr f32 weaponDistance = 100;

f32 pulse(f32 degrees) { return 0.5F + 0.5F * cosine(degrees); }

// merge_color with an amount that can leave its range.
glm::vec3 merge(glm::vec3 from, glm::vec3 to, f32 amount) { return glm::mix(from, to, std::clamp(amount, 0.0F, 1.0F)); }

// make_color_hsv, with channels up to 255.
glm::vec3 hsv(f32 hue, f32 saturation, f32 value) {
  const auto channel = [&](f32 shift) {
    const auto distance = std::abs(std::fmod(hue / 255 + shift, 1.0F) * 6 - 3) - 1;
    return value / 255 * glm::mix(1.0F, std::clamp(distance, 0.0F, 1.0F), std::clamp(saturation / 255, 0.0F, 1.0F));
  };
  return {channel(1), channel(2.0F / 3), channel(1.0F / 3)};
}

// GMX darkens the picture with a wide circle: it takes nothing away in the middle, and gray at the edge. A grid of quads with a
// color in each corner stands in for it. Its lines cross in the middle, where the circle has its point.
void appendDarkCircle(std::vector<SpriteDraw>& draws, glm::vec2 view, glm::vec2 middle) {
  constexpr i32 cells = 4;
  const auto radius = view.x * 0.8F;
  // Lines 0 to cells reach the middle, and the others go on to the edge.
  const auto line = [&](f32 extent, f32 center, i32 index) {
    return index <= cells ? center * static_cast<f32>(index) / cells : center + (extent - center) * static_cast<f32>(index - cells) / cells;
  };
  const auto shade = [&](glm::vec2 point) { return pack(gray * std::min(1.0F, glm::distance(point, middle) / radius)); };
  for (i32 row = 0; row < 2 * cells; ++row) {
    for (i32 column = 0; column < 2 * cells; ++column) {
      const glm::vec2 first{line(view.x, middle.x, column), line(view.y, middle.y, row)};
      const glm::vec2 last{line(view.x, middle.x, column + 1), line(view.y, middle.y, row + 1)};
      draws.push_back({.source = {0, 0, 1, 1}, .position = first, .scale = last - first,
                       .corners = std::array{shade(first), shade({last.x, first.y}), shade({first.x, last.y}), shade(last)}, .subtract = true});
    }
  }
}

}

void ResultsScreen::appendMaskPage(GmxScene& scene, f32 steps, f32 revealed) const {
  auto& draws = scene.draws;
  const glm::vec2 view{scene.camera.width, scene.camera.height};
  const auto dir = steps * 0.5F;
  // 180 hides the mask, and 0 shows it.
  const auto hidden = std::max(0.0F, 180 - 5 * revealed);
  const auto opening = cosine(hidden);
  const auto lift = 10 + 10 * opening;
  const auto glow = -0.1F - 0.1F * opening;
  const auto above = merge(merge(black, purple, 0.2F + 0.2F * cosine(dir * 0.623F)), black, 0.95F + glow + 0.05F * cosine(dir * 0.9F));
  const auto below = merge(merge(fuchsia, red, 0.5F - 0.3F * opening + 0.2F * cosine(dir * 0.832F)), black, 0.9F + glow + 0.1F * cosine(dir * 1.32F));
  // GMX leaves black bars above and below a low strip. The port fills the whole screen.
  draws.push_back(filledRectangle({0, 0}, view, pack(above), Gradient{pack(below), false}));

  const auto middle = glm::vec2(view.x * 0.5F, view.y * 0.5F - lift);
  const auto ray = hsv(25 + 10 * cosine(dir * 4), 155 + 100 * cosine(dir * 2.523F), 25 + 5 * cosine(dir * 5.545F));
  constexpr i32 rays = 32;
  for (i32 index = 0; index < rays; ++index) {
    const auto i = static_cast<f32>(index);
    const auto length = view.x / 2.5F + 32 * cosine(dir * 3 + i * 60) + 50 * opening;
    const auto angle = dir + i * (360.0F / rays);
    const glm::vec2 end{length * 1.25F * cosine(angle), -length * sine(angle)};
    const auto width = 5 + 2 * opening + 2 * cosine(dir * 10 + i * (360.0F / rays * 5));
    draws.push_back({.texture = additiveTexture, .source = {0, 0, 1, 1}, .position = middle, .origin = {0, 0.5F}, .scale = {glm::length(end), width},
                     .rotation = glm::degrees(std::atan2(-end.y, end.x)), .color = pack(ray), .gradient = Gradient{pack(black), true}});
  }
  appendDarkCircle(draws, view, middle);

  // The light moves over the mask from corner to corner.
  const auto lit = [&](f32 limit) { return pack(hidden < limit ? glm::mix(black, white, pulse(hidden * 180 / limit)) : black); };
  auto mask = art_.masks.at(reward());
  const auto scale = 2 + 0.5F * opening + (0.05F + 0.025F * opening) * cosine(dir * 10);
  mask.origin = {55, 65};
  mask.scale = glm::vec2(scale);
  mask.position = middle;
  auto shadow = mask;
  shadow.position += glm::vec2(2, 2);
  shadow.color = 0x80000000;
  mask.corners = std::array{lit(180), lit(135), lit(45), lit(90)};
  const auto first = draws.size();
  draws.push_back(std::move(shadow));
  draws.push_back(std::move(mask));
  turn(std::span(draws).subspan(first), view * 0.5F, 3 * cosine(dir * 12));

  const auto text = rewardRevealed_ ? maskInfo(static_cast<i32>(reward())).name : std::string_view(texts().results->new_mask);
  const auto hue = 0.2F + 0.2F * cosine(dir * 3.33F);
  const auto base = rewardRevealed_ ? glm::mix(teal, navy, hue) : glm::mix(maroon, purple, hue);
  const auto copies = std::max(2.0F, 16 + 10 * cosine(dir * 8));
  std::vector<SpriteDraw> words;
  for (i32 layer = 0; layer < std::lround(copies); ++layer) {
    const auto i = static_cast<f32>(layer);
    appendText(words, art_.fonts.at("fntUnlock"), text,
               {.anchor = {view.x * 0.5F - copies * 0.5F + i, view.y * 0.75F + 6 + 6 * opening + i * 0.5F}, .alignment = {0.5F, 0.5F},
                .scale = {0.9F + i * 0.01F, 0.9F + i * 0.03F}, .angle = 3 * cosine(dir * 6)},
               pack(merge(base, white, i / copies)));
  }
  appendOutlined(draws, std::move(words));
  if (maskFlash_ == 0) return;
  draws.push_back(filledRectangle({0, 0}, view, static_cast<u32>(maskFlash_ * 255 / 10) << 24 | 0x00ffffff));
}

void ResultsScreen::appendWeaponPage(GmxScene& scene, f32 steps, f32 revealed, f32 amount) const {
  auto& draws = scene.draws;
  const glm::vec2 view{scene.camera.width, scene.camera.height};
  const auto dir = steps;
  const auto [factor, shine] = weaponReveal(revealed);
  const auto above = merge(black, glm::mix(red, maroon, pulse(dir * 2.21F)), factor * 0.6F + factor * 0.1F * cosine(dir));
  const auto below = merge(merge(black, navy, 0.2F + 0.1F * cosine(dir)), black, factor);
  draws.push_back(filledRectangle({0, 45}, {view.x, view.y - 45}, pack(above), Gradient{pack(below), false}));
  const auto bar = 45 + factor * 40;
  for (const auto top : {0.0F, view.y - bar}) {
    draws.push_back(filledRectangle({0, top}, {view.x, top + bar}, pack(glm::mix(black, darkGray, shine))));
  }

  const auto start = glm::mix(previousWeaponScroll_, weaponScroll_, amount) + (view.x - 480) * 0.5F;
  const auto current = weaponIndex() + knownWeapons;
  for (i32 index = 0; index < static_cast<i32>(art_.weapons.size()); ++index) {
    const auto i = static_cast<f32>(index);
    const bool chosen = index == current;
    auto pose = art_.weapons[static_cast<usize>(index)];
    pose.position = {start + i * weaponDistance, view.y * 0.5F};
    pose.scale = glm::vec2(chosen ? 2 + factor : 2 - factor * 0.5F);
    pose.rotation = 25 + 4 * cosine(dir * 3 - i * 70);
    pose.color = pack(index > current ? black : chosen ? glm::mix(black, white, factor) : glm::mix(white, black, factor * 0.2F));
    draws.push_back(pose);
    if (!chosen || shine <= 0) continue;
    pose.white = pose.additive = true;
    pose.color = pack(white * shine);
    draws.push_back(std::move(pose));
  }

  std::vector<SpriteDraw> words;
  const auto stack = [&](std::string_view text, f32 y, f32 direction, f32 count, glm::vec3 color) {
    for (i32 layer = 0; layer < std::lround(count); ++layer) {
      const auto i = static_cast<f32>(layer);
      appendText(words, art_.fonts.at("fntPointShow"), text,
                 {.anchor = {view.x * 0.5F, y + direction * i * 0.5F}, .alignment = {0.5F, 0.5F}, .scale = glm::vec2(1 + i * 0.01F)},
                 pack(glm::mix(color, white, i / 22)));
    }
  };
  const auto blend = pulse(dir * 3.232F);
  stack(texts().results->new_weapon, view.y * 0.15F, -1, std::clamp(7 + 15 * cosine(dir * 3), 1.0F, 22.0F), glm::mix(purple, fuchsia, blend));
  if (factor > 0) {
    stack(texts().weapons.at(static_cast<usize>(weaponIndex())), view.y * 0.85F, 1, std::clamp((7 - 15 * cosine(dir * 3)) * factor, 1.0F, 22.0F),
          glm::mix(aqua, teal, blend));
  }
  appendOutlined(draws, std::move(words));
}

std::pair<f32, f32> ResultsScreen::weaponReveal(f32 revealed) const {
  if (!rewardRevealed_) return {0.0F, 0.0F};
  // The first weapon grows before it shines. The second one takes its place at once.
  const auto growth = weaponOffset_ == 0 ? static_cast<f32>(weaponRevealSteps) : 0.0F;
  const auto factor = growth > 0 ? std::min(1.0F, revealed / growth) : 1.0F;
  const auto shine = revealed >= growth ? std::max(0.0F, 1 - 0.05F * (revealed - growth)) : 0.0F;
  return {factor, shine};
}

void ResultsScreen::scrollWeapons() {
  previousWeaponScroll_ = weaponScroll_;
  // The row comes in from the right after the page has faded in.
  if (pageTicks_ < 18) return;
  const auto target = 200 - static_cast<f32>(weaponIndex() + knownWeapons) * weaponDistance;
  weaponScroll_ += (target - weaponScroll_) * 0.05F;
}

}
