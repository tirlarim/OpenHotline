#include "MaskMenu.hpp"
#include "Palette.hpp"
#include "Texts.hpp"
#include <glm/common.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec3.hpp>
#include <algorithm>
#include <cmath>
#include <limits>
#include <string>

namespace oh {
namespace {

using namespace gm;

constexpr f32 spacing = 80;
// The middle of the column of masks once it is open.
constexpr f32 columnX = 80;
// The masks start and end below the view.
constexpr f32 hiddenScroll = 417;

constexpr u32 blackColor = 0xff000000;
constexpr u32 whiteColor = 0xffffffff;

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
  return unlocked(selected_) ? maskInfo(selected_).name : texts().unavailable_mask;
}

std::array<f32, maskCount> MaskMenu::offsets() const {
  std::array<f32, maskCount> offsets{};
  f32 offset = 0;
  for (i32 mask = 0; mask < maskCount; ++mask) {
    offsets[static_cast<usize>(mask)] = offset;
    offset += mask == selected_ ? spacing * 1.5F : spacing;
  }
  return offsets;
}

std::optional<i32> MaskMenu::step(f32 vertical, bool confirm, std::optional<glm::vec2> click, glm::vec2 view) {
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
  if (click && slide_ >= 32) {
    const auto place = view * 0.5F + *click;
    if (std::abs(place.x - columnX) <= 40) {
      // The mask whose middle is nearest. The chosen one is drawn lower and larger than the others.
      const auto all = offsets();
      const auto top = view.y * 0.5F + scroll_;
      i32 nearest = selected_;
      f32 best = std::numeric_limits<f32>::max();
      for (i32 mask = 0; mask < maskCount; ++mask) {
        const auto middle = top + all[static_cast<usize>(mask)] + (mask == selected_ ? 20.0F : 0.0F);
        if (const auto distance = std::abs(place.y - middle); distance < best) {
          best = distance;
          nearest = mask;
        }
      }
      if (nearest == selected_) {
        confirm = true;
      } else {
        selected_ = nearest;
        confirm = false;
      }
    }
  }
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
  const auto all = offsets();
  const auto selectedOffset = all[static_cast<usize>(selected_)];
  const auto sway = 5 * cosine(selectedOffset * 1.765F + phase * 2);
  for (i32 mask = 0; mask < maskCount; ++mask) {
    const auto offset = all[static_cast<usize>(mask)];
    if (mask == selected_) {
      append(mask, {columnX + 1, top + offset + 22}, 1.5F, sway, 0x80000000);
      continue;
    }
    append(mask, {columnX + 1, top + offset + 2}, 1, 0, 0x80000000);
    append(mask, {columnX, top + offset}, 1, 0, unlocked(mask) ? 0xffc0c0c0 : blackColor);
  }
  append(selected_, {columnX, top + selectedOffset + 20}, 1.5F, sway, unlocked(selected_) ? whiteColor : blackColor);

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
  const auto description = upperCase(maskInfo(selected_).description);
  const glm::vec2 line{x, view.y * 0.5F + 29};
  text(art.description, description, line + glm::vec2(2, 1), blackColor);
  text(art.description, description, line + glm::vec2(1, 0), whiteColor);
}

}
