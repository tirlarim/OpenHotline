#include "CreditsScreen.hpp"

#include "Film.hpp"
#include "Palette.hpp"

#include <glm/common.hpp>

#include <string_view>

namespace openhotline {
namespace {

using namespace gm;

constexpr std::array<std::string_view, 9> names{"SUN ARAW", "COCONUTS", "M.O.O.N.", "JASPER BYRNE", "EL HUERVO",
                                                "PERTURBATOR", "SCATTLE", "ELIOTT BERLIN", "& EIRIK SUHRKE"};
constexpr i32 nameDuration = 80;
constexpr f32 seaHeight = 270;

}

CreditsScreen::CreditsScreen() : waves_{{{0, {}}, {144, {}}, {64, {}}, {224, {}}}} {
  for (auto& wave : waves_) {
    for (auto& frame : wave.frames) frame = static_cast<f32>(random_() % 4);
  }
}

bool CreditsScreen::step(const MenuInput& input) {
  ++steps_;
  for (auto& value : flicker_) value = std::uniform_real_distribution<f32>(0, 1)(random_);
  for (auto& wave : waves_) {
    for (auto& frame : wave.frames) frame += 0.2F;
    wave.y = wave.y < seaHeight + 60 ? wave.y + 0.5F : -30;
  }
  // The two copies of the heading meet before the first name and part again after the last one.
  if (tick_ <= 0) spread_ = static_cast<f32>(-tick_ * 10);
  if (name_ >= names.size()) spread_ = std::max(spread_, static_cast<f32>(tick_ * 10));
  if (tick_ < nameDuration) {
    ++tick_;
  } else {
    ++name_;
    tick_ = 1;
  }
  if (name_ > names.size()) bars_ += (bars_ - 29) * 0.05F;
  return bars_ >= 150 || input.back || input.confirm;
}

void CreditsScreen::append(std::vector<SpriteDraw>& draws, const CreditsArt& art, glm::vec2 view, f32 amount) const {
  const auto dir = (static_cast<f32>(steps_) + amount - 1) * 4;
  const auto middle = view * 0.5F;
  const auto horizon = view.y / 3;
  const auto first = draws.size();
  constexpr f32 margin = 30;

  draws.push_back(filledRectangle({-margin, -margin}, view + margin, pack(glm::mix(black, darkGray, 0.1F + 0.1F * flicker_[0])),
                                  Gradient{pack(glm::mix(black, maroon, 0.1F * flicker_[1])), false}));
  const auto glow = (192 + 16 * cosine(dir * 0.1F)) * 2 / static_cast<f32>(lightTextureSize);
  draws.push_back({.texture = lightTexture, .source = {0, 0, lightTextureSize, lightTextureSize}, .position = {middle.x, horizon},
                   .origin = glm::vec2(static_cast<f32>(lightTextureSize) * 0.5F), .scale = glm::vec2(glow), .color = pack(maroon)});
  // A round sun out of rows that are half a pixel high.
  const auto sun = pack(glm::mix(red, orange, 0.6F + 0.2F * cosine(dir * 3)));
  constexpr f32 radius = 8;
  for (f32 y = -radius; y < 0; y += 0.5F) {
    const auto half = std::sqrt(radius * radius - (y + 0.25F) * (y + 0.25F));
    draws.push_back(filledRectangle({middle.x - half, horizon + y}, {middle.x + half, horizon + y + 0.5F}, sun));
  }
  const auto sea = glm::mix(glm::mix(purple, maroon, 0.7F + 0.3F * cosine(dir * 0.1F)), glm::mix(black, orange, 0.05F + 0.02F * cosine(dir * 0.14F)),
                            0.85F + 0.05F * cosine(dir * 0.3F));
  draws.push_back(filledRectangle({-margin, horizon}, view + margin, pack(black), Gradient{pack(sea), false}));
  for (const auto& wave : waves_) {
    if (wave.y <= 0) continue;
    const auto y = wave.y + (amount - 1) * 0.5F;
    const glm::vec2 scale{1 + y * 0.02F, y * 0.01F};
    const auto spacing = static_cast<f32>(art.wave.front().source.width) * 0.5F * scale.x;
    const auto count = std::max<usize>(wave.frames.size(), static_cast<usize>(middle.x / spacing) + 2);
    for (usize index = 0; index < count; ++index) {
      const auto frame = static_cast<usize>(wave.frames[index % wave.frames.size()]) % art.wave.size();
      for (const auto side : {-1.0F, 1.0F}) {
        if (index == 0 && side > 0) continue;
        auto pose = art.wave[frame];
        pose.position = {middle.x + side * static_cast<f32>(index) * spacing, middle.y + y * 0.5F * scale.x};
        pose.scale = scale;
        pose.color = pack(glm::mix(black, red, y / (seaHeight + 32)));
        draws.push_back(std::move(pose));
      }
    }
  }

  std::vector<SpriteDraw> text;
  const auto heading = [&](glm::vec2 offset, f32 phase) {
    const auto color = glm::mix(red, glm::mix(maroon, black, 0.5F + 0.5F * cosine(dir * 3.26F)), 0.5F + 0.5F * cosine(dir * 1.5F + phase));
    appendText(text, art.heading, "FEATURES MUSIC BY", {.anchor = glm::vec2(middle.x, view.y * 0.35F - 16) + offset, .alignment = {0.5F, 0.5F}},
               pack(color));
  };
  if (spread_ < view.x) {
    heading({-spread_, 0}, 0);
    heading({spread_ + 1, 1}, 90);
  }

  if (name_ < names.size() && tick_ > 0) {
    // Each letter is a trail of copies that flies away from the viewer.
    const auto name = names[name_];
    const auto tick = static_cast<f32>(tick_);
    const auto count = tick > 60 ? 80 - tick : std::min(tick, 20.0F);
    const auto start = std::max(0.0F, tick - 20);
    auto x = middle.x - textWidth(art.names, name) * 0.5F;
    for (usize index = 0; index < name.size(); ++index) {
      const auto letter = name.substr(index, 1);
      const auto center = x + textWidth(art.names, letter) * 0.5F;
      const auto direction = glm::degrees(std::atan2(view.y * 0.5F, center - middle.x));
      for (f32 layer = 0; layer < count; ++layer) {
        const auto level = start + layer;
        const TextPlace place{.anchor = {center + level * cosine(direction), middle.y - 16 - level * 0.6F * sine(direction)},
                              .alignment = {0.5F, 0}, .scale = {1 + level * 0.005F, 1 + level * 0.01F},
                              .angle = (direction - 90) * level * 0.005F};
        appendText(text, art.names, letter, place, pack(glm::mix(red, white, level / 80)));
      }
      x += textWidth(art.names, letter);
    }
  }
  appendOutlined(draws, std::move(text));
  turn(std::span(draws).subspan(first), middle, 2 * cosine(dir * 0.2F));
  appendBars(draws, view, bars_);
}

}
