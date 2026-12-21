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
#include <vector>

namespace oh {
namespace {

using namespace gm;

constexpr f32 spacing = 80;
// The middle of the column of masks once it is open.
constexpr f32 columnX = 80;
// The masks start and end below the view.
constexpr f32 hiddenScroll = 417;
// The column comes to rest by this share of the way that is left, each step.
constexpr f32 ease = 0.1F;
// So a column that a finger lets go comes this many times as far as the finger moved in its last step. Its first step
// alone is then as long as that of the finger, and nothing jerks.
constexpr f32 glideSteps = 1 / ease;
// Beyond its ends the column follows a finger by this share.
constexpr f32 endShare = 1.0F / 3;

constexpr u32 blackColor = 0xff000000;
constexpr u32 whiteColor = 0xffffffff;

SpriteDraw rectangle(glm::vec2 first, glm::vec2 last, u32 start, u32 end, bool horizontal) {
  return {.texture = solidTexture, .source = {0, 0, 1, 1}, .position = first, .scale = last - first, .color = start,
          .gradient = Gradient{end, horizontal}};
}

}

MaskMenu::MaskMenu(UnlockedMasks unlocked, i32 selected)
    : unlocked_(unlocked), selected_(std::clamp(selected, 0, maskCount - 1)), scroll_(hiddenScroll), previousScroll_(hiddenScroll),
      focus_(static_cast<f32>(selected_)), previousFocus_(focus_) {
  unlocked_.set(richardMask);
}

std::string_view MaskMenu::name() const {
  return unlocked(selected_) ? maskInfo(selected_).name : texts().unavailable_mask;
}

std::array<MaskMenu::Slot, maskCount> MaskMenu::slots(f32 focus) {
  std::array<Slot, maskCount> slots{};
  f32 offset = 0;
  for (i32 mask = 0; mask < maskCount; ++mask) {
    const auto weight = std::max(0.0F, 1 - std::abs(static_cast<f32>(mask) - focus));
    slots[static_cast<usize>(mask)] = {offset + 20 * weight, weight};
    offset += spacing * (1 + 0.5F * weight);
  }
  return slots;
}

f32 MaskMenu::scrollOf(i32 mask) { return -static_cast<f32>(mask) * spacing; }

i32 MaskMenu::maskAt(f32 scroll) {
  return static_cast<i32>(std::lround(std::clamp(-scroll / spacing, 0.0F, static_cast<f32>(maskCount - 1))));
}

void MaskMenu::scrollColumn(std::optional<glm::vec2> drag) {
  if (!arrived_ && std::abs(scrollOf(selected_) - scroll_) < spacing * 0.5F) arrived_ = true;
  if (drag && arrived_) {
    if (!dragged_) speed_ = 0;
    const auto moved = drag->y - dragged_.value_or(drag->y);
    dragged_ = drag->y;
    // The column follows the finger exactly, and the mask in the middle is the chosen one. Only the part of the way that
    // lies beyond an end is shorter.
    const auto last = scrollOf(maskCount - 1);
    const auto beyond = [&](f32 scroll) { return scroll > 0 ? scroll : scroll < last ? scroll - last : 0.0F; };
    const auto pulled = scroll_ + beyond(scroll_) * (1 / endShare - 1) + moved;
    const auto before = scroll_;
    scroll_ = pulled - beyond(pulled) * (1 - endShare);
    // The last movements of a finger are uneven, so the speed is a mean that forgets quickly.
    speed_ = glm::mix(speed_, scroll_ - before, 0.5F);
    selected_ = maskAt(scroll_);
    follows_ = true;
    return;
  }
  if (dragged_) {
    dragged_.reset();
    selected_ = maskAt(scroll_ + speed_ * glideSteps);
  }
  scroll_ += (scrollOf(selected_) - scroll_) * ease;
}

std::optional<i32> MaskMenu::step(f32 vertical, bool confirm, std::optional<glm::vec2> click, glm::vec2 view,
                                  std::optional<glm::vec2> drag) {
  ++steps_;
  previousScroll_ = scroll_;
  previousFocus_ = focus_;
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
  else scrollColumn(drag);
  const auto direction = vertical > 0 ? 1 : vertical < 0 ? -1 : 0;
  if (direction != 0 && direction != direction_) {
    selected_ = (selected_ + direction + maskCount) % maskCount;
    follows_ = false;
  }
  direction_ = direction;
  if (follows_) {
    focus_ = std::clamp(-scroll_ / spacing, 0.0F, static_cast<f32>(maskCount - 1));
  } else {
    focus_ = previousFocus_ = static_cast<f32>(selected_);
  }
  if (click && slide_ >= 32) {
    const auto place = view * 0.5F + *click;
    if (std::abs(place.x - columnX) <= 40) {
      // The mask whose middle is nearest. The one in the middle of the view is drawn lower and larger than the others.
      const auto all = slots(focus_);
      const auto top = view.y * 0.5F + scroll_;
      i32 nearest = selected_;
      f32 best = std::numeric_limits<f32>::max();
      for (i32 mask = 0; mask < maskCount; ++mask) {
        const auto middle = top + all[static_cast<usize>(mask)].middle;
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

void MaskMenu::append(std::vector<SpriteDraw>& draws, const HudArt& art, glm::vec2 view, f32 amount) const {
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

  const auto top = view.y * 0.5F + glm::mix(previousScroll_, scroll_, amount);
  const auto append = [&](i32 mask, glm::vec2 position, f32 scale, f32 angle, u32 color) {
    auto pose = art.masks.at(static_cast<usize>(mask));
    pose.position = position;
    pose.scale = glm::vec2(scale);
    pose.rotation = angle;
    pose.color = color;
    draws.push_back(std::move(pose));
  };
  const auto all = slots(glm::mix(previousFocus_, focus_, amount));
  const auto sway = 5 * cosine(static_cast<f32>(selected_) * spacing * 1.765F + phase * 2);
  // The mask in the middle is larger, brighter and sways. It lies on top of the others, and so does the one that shares
  // the middle with it under a finger.
  const auto body = [&](i32 mask) {
    const auto& slot = all[static_cast<usize>(mask)];
    const auto level = static_cast<u32>(std::lround(glm::mix(192.0F, 255.0F, slot.weight)));
    append(mask, {columnX, top + slot.middle}, 1 + 0.5F * slot.weight, sway * slot.weight,
           unlocked(mask) ? 0xff000000 | level << 16 | level << 8 | level : blackColor);
  };
  std::vector<i32> raised;
  for (i32 mask = 0; mask < maskCount; ++mask) {
    const auto& slot = all[static_cast<usize>(mask)];
    append(mask, {columnX + 1, top + slot.middle + 2}, 1 + 0.5F * slot.weight, sway * slot.weight, 0x80000000);
    if (slot.weight > 0) raised.push_back(mask);
    else body(mask);
  }
  std::ranges::sort(raised, {}, [&](i32 mask) { return all[static_cast<usize>(mask)].weight; });
  for (const auto mask : raised) body(mask);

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
