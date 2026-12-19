#include "PauseMenu.hpp"

#include "ScreenFade.hpp"

#include <glm/common.hpp>
#include <glm/trigonometric.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <string_view>

namespace openhotline {
namespace {

constexpr std::array<std::string_view, 4> labels{"Resume", "Puzzle", "Restart", "Quit"};
constexpr i32 quitDuration = 36;

constexpr glm::vec3 white{1, 1, 1};
constexpr glm::vec3 red{1, 0, 0};
constexpr glm::vec3 aqua{0, 1, 1};
constexpr glm::vec3 fuchsia{1, 0, 1};
constexpr glm::vec3 teal{0, 0.5F, 0.5F};
constexpr glm::vec3 darkGray{0.25F, 0.25F, 0.25F};
constexpr u32 black = 0xff000000;

f32 sine(f32 degrees) { return std::sin(glm::radians(degrees)); }
f32 cosine(f32 degrees) { return std::cos(glm::radians(degrees)); }

u32 pack(glm::vec3 rgb) {
  const auto channel = [](f32 value) { return static_cast<u32>(std::lround(std::clamp(value, 0.0F, 1.0F) * 255)); };
  return black | channel(rgb.r) | (channel(rgb.g) << 8) | (channel(rgb.b) << 16);
}

}

std::optional<PauseChoice> PauseMenu::step(const PauseInput& input) {
  ++steps_;
  const auto direction = input.vertical > 0 ? 1 : input.vertical < 0 ? -1 : 0;
  const bool moved = direction != 0 && direction_ && *direction_ != direction;
  direction_ = direction;

  if (phase_ == Phase::Closing) {
    blur_ = std::max(0.0F, blur_ - 0.05F);
    bars_ = std::max(0.0F, bars_ - 0.05F);
    slide_ = std::max(0.0F, slide_ - 0.05F);
    return bars_ > 0 ? std::nullopt : std::optional(PauseChoice::Resume);
  }
  blur_ = std::min(1.0F, blur_ + 0.1F);
  bars_ = std::min(1.0F, bars_ + 0.05F);
  if (phase_ == Phase::Puzzle) {
    slide_ = std::max(0.0F, slide_ - 0.05F);
    if (!puzzle_ && slide_ <= 0) puzzle_.emplace(letters_);
    else if (puzzle_) puzzle_->step({input.pointer, input.pressed, input.held, input.back});
    if (puzzle_ && puzzle_->finished()) {
      puzzle_.reset();
      phase_ = Phase::Open;
    }
    return std::nullopt;
  }
  slide_ = std::min(1.0F, slide_ + 1.0F / 18);
  if (phase_ == Phase::Quitting) {
    return ++quitSteps_ >= quitDuration ? std::optional(PauseChoice::Quit) : std::nullopt;
  }

  if (moved) {
    constexpr auto count = static_cast<i32>(labels.size());
    const auto next = [&] { return static_cast<PauseChoice>((static_cast<i32>(selected_) + direction + count) % count); };
    selected_ = next();
    if (selected_ == PauseChoice::Puzzle && letters_.none()) selected_ = next();
  }
  if (input.back || (input.confirm && (selected_ == PauseChoice::Resume || selected_ == PauseChoice::Puzzle))) {
    // The menu leaves at a steady speed from wherever it is.
    slide_ = progress();
    phase_ = input.back || selected_ == PauseChoice::Resume ? Phase::Closing : Phase::Puzzle;
  } else if (input.confirm && selected_ == PauseChoice::Quit) {
    phase_ = Phase::Quitting;
  } else if (input.confirm) {
    return selected_;
  }
  return std::nullopt;
}

f32 PauseMenu::progress() const {
  return leaving() ? slide_ : 0.5F - 0.5F * cosine(slide_ * 180);
}

PausePicture PauseMenu::picture() const {
  const auto phase = static_cast<f32>(steps_ * 2);
  return {
      .offset = 0.5F * blur_ * glm::vec2(cosine(phase * 1.35F), -sine(phase * 1.35F)),
      .tint = glm::mix(white, glm::mix(red, aqua, 0.5F + 0.5F * cosine(phase)), blur_ * 0.5F),
      .firstAlpha = 0.8F + 0.2F * cosine(phase),
      .secondAlpha = 0.8F - 0.2F * cosine(phase),
  };
}

f32 PauseMenu::volume() const {
  return (1 - blur_ * 0.5F) * (1 - static_cast<f32>(quitSteps_) / quitDuration);
}

GmxScene PauseMenu::scene(const PauseArt& art, glm::vec2 view) const {
  GmxScene scene{.camera = {0, 0, static_cast<i32>(std::ceil(view.x - 0.01F)), static_cast<i32>(std::ceil(view.y - 0.01F))},
                 .clearColor = 0, .vignette = viewVignette};
  const auto size = glm::vec2(scene.camera.width, scene.camera.height);
  const auto middle = size * 0.5F;
  const auto phase = static_cast<f32>(steps_);
  const auto shown = progress();

  std::vector<SpriteDraw> text;
  constexpr std::string_view title = "PAUSE";
  auto x = middle.x - textWidth(art.title, title) * 0.5F;
  const auto letters = static_cast<usize>(std::lround(static_cast<f32>(title.size()) * shown));
  for (usize index = 0; index < letters; ++index) {
    const auto letter = title.substr(index, 1);
    // Each letter is a stack of copies. Its height runs along the word as a wave.
    const auto height = std::lround(5 + 4 * cosine(static_cast<f32>(index) * 60 - phase * 4));
    for (i32 layer = 0; layer < height; ++layer) {
      const auto level = static_cast<f32>(layer);
      appendText(text, art.title, letter, {.anchor = {x, middle.y - 40.5F - level * 0.5F}, .alignment = {0, 0.5F},
                                           .scale = glm::vec2(1 + level * 0.01F)}, pack(glm::mix(teal, white, level * 0.1F)));
    }
    x += textWidth(art.title, letter);
  }

  // Neighboring choices come from opposite sides and leave through the other one.
  const auto distance = (middle.x + 80) * (1 - shown) * (leaving() ? -1.0F : 1.0F);
  for (usize index = 0; index < labels.size(); ++index) {
    const auto side = index % 2 == 0 ? -1.0F : 1.0F;
    const glm::vec2 anchor{middle.x - 56 + side * distance, middle.y + static_cast<f32>(index) * 20};
    const auto append = [&](glm::vec2 shift, glm::vec3 color) {
      appendText(text, art.menu, labels[index], {.anchor = anchor + shift, .alignment = {0, 0.5F}}, pack(color));
    };
    if (index == static_cast<usize>(selected_)) {
      const auto length = std::lround(6 + 5 * cosine(phase * 4));
      for (i32 layer = 0; layer < length; ++layer) {
        const auto level = static_cast<f32>(layer);
        append({level, 0}, glm::mix(fuchsia, white, level * 0.085F));
      }
    } else {
      const auto tone = index == static_cast<usize>(PauseChoice::Puzzle) && letters_.none() ? darkGray : aqua;
      append({1, 1}, glm::mix(white, tone, 0.5F + 0.5F * cosine(phase * 4)));
      append({0, 0}, glm::mix(white, tone, 0.5F - 0.5F * cosine(phase * 4)));
    }
  }

  scene.draws.reserve(text.size() * 5 + 3);
  for (const auto offset : {glm::vec2{-1, 0}, glm::vec2{1, 0}, glm::vec2{0, 1}, glm::vec2{0, -1}}) {
    for (auto letter : text) {
      letter.position += offset;
      letter.color = black;
      scene.draws.push_back(std::move(letter));
    }
  }
  std::ranges::move(text, std::back_inserter(scene.draws));

  if (puzzle_) puzzle_->append(scene.draws, art.puzzle, size);

  const auto bar = 44 * bars_;
  for (const auto top : {0.0F, size.y - bar}) {
    scene.draws.push_back({.source = {0, 0, 1, 1}, .position = {0, top}, .scale = {size.x, bar}, .color = black});
  }
  if (quitSteps_ > 0) scene.draws.push_back(screenFade(-static_cast<f32>(quitSteps_) / quitDuration, size));
  return scene;
}

}
