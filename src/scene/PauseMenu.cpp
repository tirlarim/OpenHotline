#include "PauseMenu.hpp"
#include "Film.hpp"
#include "Palette.hpp"
#include "ScreenFade.hpp"
#include "Texts.hpp"
#include <glm/common.hpp>
#include <glm/trigonometric.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <string_view>

namespace oh {
namespace {

using namespace gm;

constexpr usize choiceCount = 4;
// The middle of the left end of the first choice, from the center of the view, and the distance to the next one.
constexpr glm::vec2 firstChoice{-56, 0};
constexpr f32 choiceSpacing = 20;
constexpr i32 quitDuration = 36;

constexpr u32 blackColor = 0xff000000;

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
    if (!puzzle_ && slide_ <= 0) puzzle_.emplace(letters_, solved_);
    else if (puzzle_) puzzle_->step({input.pointer, input.pressed, input.held, input.back});
    if (puzzle_ && puzzle_->solved()) solved_ = true;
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
    constexpr auto count = static_cast<i32>(choiceCount);
    const auto next = [&] { return static_cast<PauseChoice>((static_cast<i32>(selected_) + direction + count) % count); };
    selected_ = next();
    if (selected_ == PauseChoice::Puzzle && letters_.none()) selected_ = next();
  }
  auto confirm = input.confirm;
  if (input.click) {
    const auto hit = lineAt(*input.click, firstChoice, choiceSpacing, choiceCount, -14, 150);
    // The puzzle stays gray without letters, and a click on it does nothing.
    if (hit && !(static_cast<PauseChoice>(*hit) == PauseChoice::Puzzle && letters_.none())) {
      selected_ = static_cast<PauseChoice>(*hit);
      confirm = true;
    } else if (hit) {
      confirm = false;
    }
  }
  if (input.back || (confirm && (selected_ == PauseChoice::Resume || selected_ == PauseChoice::Puzzle))) {
    // The menu leaves at a steady speed from wherever it is.
    slide_ = progress();
    phase_ = input.back || selected_ == PauseChoice::Resume ? Phase::Closing : Phase::Puzzle;
  } else if (confirm && selected_ == PauseChoice::Quit) {
    phase_ = Phase::Quitting;
  } else if (confirm) {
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
  GmxScene scene{.camera = sceneCamera(view),
                 .clearColor = 0, .vignette = viewVignette};
  const auto size = glm::vec2(scene.camera.width, scene.camera.height);
  const auto middle = size * 0.5F;
  const auto phase = static_cast<f32>(steps_);
  const auto shown = progress();

  std::vector<SpriteDraw> text;
  const auto& words = *texts().pause;
  const std::string_view title = words.title;
  const auto& font = art.title.covering(title);
  auto x = middle.x - textWidth(font, title) * 0.5F;
  const auto letters = splitLetters(title);
  const auto visible = static_cast<usize>(std::lround(static_cast<f32>(letters.size()) * shown));
  for (usize index = 0; index < visible; ++index) {
    const auto letter = letters[index];
    // Each letter is a stack of copies. Its height runs along the word as a wave.
    const auto height = std::lround(5 + 4 * cosine(static_cast<f32>(index) * 60 - phase * 4));
    for (i32 layer = 0; layer < height; ++layer) {
      const auto level = static_cast<f32>(layer);
      appendText(text, font, letter, {.anchor = {x, middle.y - 40.5F - level * 0.5F}, .alignment = {0, 0.5F},
                                           .scale = glm::vec2(1 + level * 0.01F)}, pack(glm::mix(teal, white, level * 0.1F)));
    }
    x += textWidth(font, letter);
  }

  // Neighboring choices come from opposite sides and leave through the other one.
  const auto distance = (middle.x + 80) * (1 - shown) * (leaving() ? -1.0F : 1.0F);
  // In the order of PauseChoice.
  const std::array<std::string_view, choiceCount> labels{words.resume, words.puzzle, words.restart, words.quit};
  for (usize index = 0; index < labels.size(); ++index) {
    const auto side = index % 2 == 0 ? -1.0F : 1.0F;
    const auto anchor = middle + firstChoice + glm::vec2(side * distance, static_cast<f32>(index) * choiceSpacing);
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

  appendOutlined(scene.draws, std::move(text));

  if (puzzle_) puzzle_->append(scene.draws, art.puzzle, size);

  const auto bar = 44 * bars_;
  for (const auto top : {0.0F, size.y - bar}) {
    scene.draws.push_back({.source = {0, 0, 1, 1}, .position = {0, top}, .scale = {size.x, bar}, .color = blackColor});
  }
  if (quitSteps_ > 0) scene.draws.push_back(screenFade(-static_cast<f32>(quitSteps_) / quitDuration, size));
  return scene;
}

}
