#include "MaskMenu.hpp"

#include <glm/common.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec3.hpp>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <string>

namespace openhotline {
namespace {

constexpr f32 spacing = 80;
// The masks start and end below the view.
constexpr f32 hiddenScroll = 417;

constexpr glm::vec3 orange{1, 160.0F / 255, 64.0F / 255};
constexpr glm::vec3 yellow{1, 1, 0};
constexpr glm::vec3 red{1, 0, 0};
constexpr glm::vec3 fuchsia{1, 0, 1};
constexpr glm::vec3 purple{0.5F, 0, 0.5F};
constexpr glm::vec3 maroon{0.5F, 0, 0};
constexpr glm::vec3 aqua{0, 1, 1};
constexpr glm::vec3 white{1, 1, 1};
constexpr u32 blackColor = 0xff000000;
constexpr u32 whiteColor = 0xffffffff;

f32 sine(f32 degrees) { return std::sin(glm::radians(degrees)); }
f32 cosine(f32 degrees) { return std::cos(glm::radians(degrees)); }

u32 pack(glm::vec3 rgb) {
  const auto channel = [](f32 value) { return static_cast<u32>(std::lround(std::clamp(value, 0.0F, 1.0F) * 255)); };
  return blackColor | channel(rgb.r) | (channel(rgb.g) << 8) | (channel(rgb.b) << 16);
}

SpriteDraw rectangle(glm::vec2 first, glm::vec2 last, u32 start, u32 end, bool horizontal) {
  return {.texture = solidTexture, .source = {0, 0, 1, 1}, .position = first, .scale = last - first, .color = start,
          .gradient = Gradient{end, horizontal}};
}

}

MaskMenu::MaskMenu(UnlockedMasks unlocked, i32 selected)
    : unlocked_(unlocked), selected_(std::clamp(selected, 0, maskCount - 1)), scroll_(hiddenScroll) {
  unlocked_.set(richardMask);
}

std::string_view MaskMenu::name() const {
  return unlocked(selected_) ? maskInfo(selected_).name : "Unavailable";
}

std::optional<i32> MaskMenu::step(f32 vertical, bool confirm) {
  ++steps_;
  if (!choosing_) {
    if (scroll_ < hiddenScroll) {
      scroll_ += exitSpeed_;
      exitSpeed_ += 0.5F;
    } else if (slide_ > -10) {
      slide_ -= 2;
    } else if (bars_ > 0) {
      bars_ -= 4;
    } else {
      finished_ = true;
    }
    return std::nullopt;
  }

  if (slide_ < 32) slide_ += 8;
  else scroll_ += (-static_cast<f32>(selected_) * spacing - scroll_) * 0.1F;
  const auto direction = vertical > 0 ? 1 : vertical < 0 ? -1 : 0;
  if (direction != 0 && direction != direction_) selected_ = (selected_ + direction + maskCount) % maskCount;
  direction_ = direction;
  if (!confirm || !unlocked(selected_)) return std::nullopt;
  choosing_ = false;
  return selected_;
}

void MaskMenu::append(std::vector<SpriteDraw>& draws, const HudArt& art, glm::vec2 view) const {
  const auto phase = static_cast<f32>(steps_);
  draws.push_back(rectangle({0, 0}, {view.x, bars_}, blackColor, blackColor, true));
  draws.push_back(rectangle({0, view.y - bars_}, view, blackColor, blackColor, true));

  const auto column = -48 + slide_ * 4;
  const auto left = glm::mix(glm::mix(orange, yellow, 0.5F + 0.5F * cosine(phase * 1.6436F)), red, 0.25F - 0.25F * sine(phase * 2.3234F));
  const auto right = glm::mix(glm::mix(fuchsia, purple, 0.5F + 0.5F * cosine(phase * 2.55F)), maroon, 0.4F + 0.4F * cosine(phase * 1.567F));
  draws.push_back(rectangle({column - 32, -2}, {column + 32, view.y + 2}, pack(left), pack(right), true));
  for (const auto side : {-32.0F, 32.0F}) {
    auto line = art.phoneLine;
    line.position = {column + side, 0};
    // The cord is 384 pixels long with 40 of them above its origin. A tall window needs a longer one.
    line.scale.y = std::max(1.0F, view.y / 344);
    draws.push_back(std::move(line));
  }

  const auto top = view.y * 0.5F + scroll_;
  const auto append = [&](i32 mask, glm::vec2 position, f32 scale, f32 angle, u32 color) {
    auto pose = art.masks.at(static_cast<usize>(mask));
    pose.position = position;
    pose.scale = glm::vec2(scale);
    pose.rotation = angle;
    pose.color = color;
    draws.push_back(std::move(pose));
  };
  f32 offset = 0;
  f32 selectedOffset = 0;
  f32 sway = 0;
  for (i32 mask = 0; mask < maskCount; ++mask) {
    if (mask == selected_) {
      selectedOffset = offset;
      sway = 5 * cosine(offset * 1.765F + phase * 2);
      append(mask, {81, top + offset + 22}, 1.5F, sway, 0x80000000);
      offset += spacing * 1.5F;
      continue;
    }
    append(mask, {81, top + offset + 2}, 1, 0, 0x80000000);
    append(mask, {80, top + offset}, 1, 0, unlocked(mask) ? 0xffc0c0c0 : blackColor);
    offset += spacing;
  }
  append(selected_, {80, top + selectedOffset + 20}, 1.5F, sway, unlocked(selected_) ? whiteColor : blackColor);

  // Darken the edges of the view while the column is open.
  const auto darken = [&](glm::vec2 first, glm::vec2 last, u32 start, u32 end, bool horizontal) {
    auto shade = rectangle(first, last, start, end, horizontal);
    shade.subtract = true;
    draws.push_back(std::move(shade));
  };
  if (const auto open = std::max(0.0F, slide_); open > 0) {
    const auto edge = open + std::fmod(phase * 2.7F, 4.0F);
    darken({0, 0}, {view.x, edge}, whiteColor, blackColor, false);
    darken({0, view.y - edge}, view, blackColor, whiteColor, false);
    darken({view.x - open * 7, 0}, view, blackColor, whiteColor, true);
  }

  const auto x = 438 - slide_ * 9;
  const auto text = [&](const Font& font, std::string_view value, glm::vec2 position, u32 color) {
    appendText(draws, font, value, {.anchor = position, .alignment = {0, 0.5F}}, color);
  };
  const glm::vec2 title{x, view.y * 0.5F + 12};
  for (const auto shift : {glm::vec2{-1, 0}, glm::vec2{1, 0}, glm::vec2{2, 0}, glm::vec2{0, -1}, glm::vec2{0, 1}, glm::vec2{0, 2}}) {
    text(art.menu, name(), title + shift, blackColor);
  }
  const auto blend = 0.5F + 0.5F * cosine(phase * 4);
  text(art.menu, name(), title + glm::vec2(1, 1), pack(glm::mix(aqua, white, blend)));
  text(art.menu, name(), title, pack(glm::mix(white, aqua, blend)));
  if (!unlocked(selected_)) return;
  std::string description(maskInfo(selected_).description);
  std::ranges::transform(description, description.begin(), [](u8 letter) { return static_cast<char>(std::toupper(letter)); });
  const glm::vec2 line{x, view.y * 0.5F + 29};
  text(art.description, description, line + glm::vec2(2, 1), blackColor);
  text(art.description, description, line + glm::vec2(1, 0), whiteColor);
}

}
