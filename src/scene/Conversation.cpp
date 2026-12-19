#include "Conversation.hpp"

#include <glm/common.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec3.hpp>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <string>

namespace openhotline {
namespace {

constexpr i32 pageDelay = 10;
constexpr i32 skipDelay = 30;
constexpr f32 closedBars = 15;
constexpr f32 openBars = 45;
constexpr f32 openPanel = 180;

constexpr glm::vec3 black{0, 0, 0};
constexpr glm::vec3 white{1, 1, 1};
constexpr glm::vec3 yellow{1, 1, 0};
constexpr glm::vec3 orange{1, 160.0F / 255, 64.0F / 255};
constexpr glm::vec3 lime{0, 1, 0};
constexpr glm::vec3 maroon{0.5F, 0, 0};
constexpr glm::vec3 navy{0, 0, 0.5F};
constexpr glm::vec3 teal{0, 0.5F, 0.5F};

f32 cosine(f32 degrees) { return std::cos(glm::radians(degrees)); }

u32 pack(glm::vec3 rgb) {
  const auto channel = [](f32 value) { return static_cast<u32>(std::lround(std::clamp(value, 0.0F, 1.0F) * 255)); };
  return 0xff000000 | channel(rgb.r) | (channel(rgb.g) << 8) | (channel(rgb.b) << 16);
}

}

void Conversation::step(bool advance, bool skip) {
  ++steps_;
  if (!talking_) {
    bars_ = std::max(0.0F, bars_ - 2.5F);
    panel_ = std::max(0.0F, panel_ - 10);
    return;
  }
  bars_ = std::min(openBars, bars_ + 2.5F);
  if (bars_ > closedBars) panel_ = std::min(openPanel, panel_ + 10);

  skipSteps_ = skip ? skipSteps_ + 1 : 0;
  if (skipSteps_ > skipDelay) talking_ = false;
  if (reload_ > 0) {
    --reload_;
    return;
  }
  if (!advance) return;
  if (page_ + 1 < pages_.size()) ++page_;
  else talking_ = false;
  reload_ = pageDelay;
}

void Conversation::append(std::vector<SpriteDraw>& draws, const HudArt& art, std::span<const SpriteDraw> face,
                          glm::vec2 view) const {
  const auto phase = static_cast<f32>(steps_);
  const auto rectangle = [&](glm::vec2 first, glm::vec2 last, u32 color) -> SpriteDraw& {
    return draws.emplace_back(SpriteDraw{.texture = solidTexture, .source = {0, 0, 1, 1}, .position = first,
                                         .scale = last - first, .color = color});
  };

  // The left edge of the panel leans to the right, with a phone cord along it.
  constexpr f32 slant = 70;
  const auto left = view.x - panel_;
  const auto pulse = 0.5F + 0.25F * cosine(phase * 2);
  if (panel_ > 0) {
    auto& panel = rectangle({left, 0}, view, pack(glm::mix(orange, lime, pulse)));
    panel.gradient = Gradient{pack(glm::mix(maroon, navy, pulse)), false};
    panel.slant = std::min(slant, panel_);
    auto cord = art.phoneLine;
    cord.position = {left, 0};
    cord.rotation = glm::degrees(std::atan2(slant, view.y));
    // Half of its length is enough for the view of GMX. A taller window needs more.
    cord.scale.y = std::max(2.0F, view.y / 150);
    draws.push_back(std::move(cord));
  }

  rectangle({0, 0}, {view.x, bars_}, pack(black));
  rectangle({0, view.y - bars_ * 1.5F}, view, pack(black));

  if (panel_ > 0 && !face.empty()) {
    auto head = face[static_cast<usize>(phase * 0.15F) % face.size()];
    const glm::vec2 center{left + 128, view.y * 0.5F};
    head.scale = glm::vec2(1.5F);
    head.rotation = 4 * cosine(phase * 1.67F);
    head.position = center + glm::vec2(2, 3);
    head.color = 0x80000000;
    draws.push_back(head);
    head.position = center;
    head.color = 0xffffffff;
    draws.push_back(std::move(head));
  }

  if (!talking_ || bars_ < openBars) return;
  const auto hidden = static_cast<f32>(reload_) / static_cast<f32>(pageDelay);
  const auto back = pack(glm::mix(glm::mix(maroon, teal, 0.5F + 0.5F * cosine(phase)), black, hidden));
  const auto front = pack(glm::mix(glm::mix(white, yellow, 0.25F - 0.25F * cosine(phase)), black, hidden));
  const auto sway = 0.5F * cosine(phase * 4);
  const auto layer = [&](glm::vec2 position, u32 color) {
    for (const auto line : pages_[page_]) {
      std::string text(line);
      std::ranges::transform(text, text.begin(), [](u8 letter) { return static_cast<char>(std::toupper(letter)); });
      appendText(draws, art.score, text, {.anchor = position}, color);
      position.y += 18;
    }
  };
  layer({17, view.y - 57}, back);
  layer({15.5F - sway, view.y - 58.5F - sway}, front);
}

}
