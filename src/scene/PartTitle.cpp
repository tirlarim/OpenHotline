#include "PartTitle.hpp"
#include "Angles.hpp"
#include "Film.hpp"
#include "Palette.hpp"
#include "ScreenFade.hpp"
#include "Texts.hpp"
#include <glm/common.hpp>
#include <string_view>

namespace oh {
namespace {

using namespace gm;

constexpr glm::vec2 gmxView{480, 270};
constexpr f32 bars = 64;

}

const std::vector<std::string>& PartTitle::lines() const {
  return texts().*chapterInfo(chapter_).part;
}

PartTitle::PartTitle(PartTitleArt art, Chapter chapter) : art_(std::move(art)), chapter_(chapter) {
  const auto below = [&](f32 limit) { return std::uniform_real_distribution<f32>(0, limit)(random_); };
  phase_ = below(10'000);
  glow_.resize(splitLetters(lines()[line_]).size());
  for (i32 index = 0; index < 30; ++index) {
    specks_.push_back({{below(gmxView.x), bars + below(gmxView.y - 2 * bars)}, below(360), below(8) - 4, 1 + below(2), 1 + below(2)});
  }
}

void PartTitle::step() {
  ++steps_;
  typed_ = false;
  previousFade_ = fade_;
  fade_ = fadingOut_ ? std::min(1.0F, fade_ + 1.0F / 36) : std::max(0.0F, fade_ - 1.0F / 18);
  const auto below = [&](f32 limit) { return std::uniform_real_distribution<f32>(0, limit)(random_); };
  for (auto& speck : specks_) {
    speck.position += directionVector(speck.direction) * speck.speed;
    speck.direction += speck.turn;
    if (std::round(below(30)) == 2) speck.turn = below(8) - 4;
    speck.position.x = std::fmod(speck.position.x + gmxView.x, gmxView.x);
    const auto height = gmxView.y - 2 * bars;
    speck.position.y = bars + std::fmod(speck.position.y - bars + height, height);
  }
  if (fadingOut_ || fade_ > 0) return;

  const auto text = splitLetters(lines()[line_]);
  const auto length = static_cast<f32>(text.size());
  if (letters_ < length) {
    const auto before = static_cast<usize>(letters_);
    letters_ = std::min(length, letters_ + 0.1F);
    const auto index = static_cast<usize>(letters_);
    if (index > before && index <= text.size()) {
      glow_[index - 1] = 10;
      typed_ = text[index - 1] != " ";
    }
  }
  bool glowing = false;
  for (auto& glow : glow_) {
    glow = std::max(0.0F, glow - 0.25F);
    glowing |= glow > 0;
  }
  if (letters_ < length || glowing) return;
  brightness_ -= 0.05F;
  if (brightness_ > 0) return;
  if (line_ + 1 < lines().size()) {
    ++line_;
    letters_ = 0;
    glow_.assign(splitLetters(lines()[line_]).size(), 0);
    brightness_ = 1;
  } else {
    brightness_ = 0;
    fadingOut_ = true;
  }
}

GmxScene PartTitle::scene(f32 amount, glm::vec2 visible) const {
  GmxScene scene{.camera = sceneCamera(visible), .vignette = viewVignette};
  const glm::vec2 view{scene.camera.width, scene.camera.height};
  const auto middle = view * 0.5F;
  auto& draws = scene.draws;
  const auto dir = phase_ + static_cast<f32>(steps_) + amount - 1;
  const auto sky = glm::mix(glm::mix(darkGray, navy, 0.5F + 0.5F * cosine(dir * 0.5F)), glm::mix(black, teal, 0.2F + 0.2F * cosine(dir * 0.67F)),
                            0.6F + 0.3F * cosine(dir));
  draws.push_back(filledRectangle({0, bars}, {view.x, view.y - bars}, pack(glm::mix(sky, glm::vec3(0.025F), 0.75F)), Gradient{pack(black), false}));
  for (const auto& speck : specks_) {
    // The specks spread over the whole strip between the bars.
    const auto y = bars + (speck.position.y - bars) * (view.y - 2 * bars) / (gmxView.y - 2 * bars);
    const glm::vec2 place{speck.position.x * view.x / gmxView.x, y};
    auto dust = filledRectangle(place - speck.size * 0.5F, place + speck.size * 0.5F, pack(white));
    dust.texture.clear();
    dust.subtract = true;
    draws.push_back(std::move(dust));
  }

  const auto first = draws.size();
  const std::string_view text = lines()[line_];
  const auto& font = art_.font.covering(text);
  auto x = middle.x - textWidth(font, text) * 0.5F;
  const auto letters = splitLetters(text);
  for (usize index = 0; index < static_cast<usize>(letters_); ++index) {
    const auto letter = letters[index];
    const auto append = [&](glm::vec2 offset, u32 color) {
      appendText(draws, font, letter, {.anchor = {x + offset.x, middle.y + offset.y}, .alignment = {0, 0.5F}}, color);
    };
    for (const auto edge : {glm::vec2{0, -1}, glm::vec2{0, 1}, glm::vec2{1, 0}, glm::vec2{-1, 0}}) append(edge, pack(black));
    const auto color = glm::mix(red, orange, 0.5F + 0.5F * cosine(dir + static_cast<f32>(index) * 5)) * brightness_;
    append({0, 0}, pack(color));
    // The letter lands out of a cloud of light that closes in on it.
    for (i32 layer = 0; layer < static_cast<i32>(std::ceil(glow_[index])); ++layer) {
      const auto level = static_cast<f32>(layer);
      const auto shake = sine(level * 137 + dir * 97) * level * 0.5F;
      const auto glowing = draws.size();
      append({shake, cosine(level * 211 + dir * 83) * level * 0.5F}, pack(color));
      for (auto draw = glowing; draw < draws.size(); ++draw) draws[draw].additive = true;
    }
    x += textWidth(font, letter);
  }
  turn(std::span(draws).subspan(first), middle, 2 * cosine(dir));
  appendBars(draws, view, bars);
  const auto fade = glm::mix(previousFade_, fade_, amount);
  if (fade > 0) draws.push_back(screenFade(fadingOut_ ? -fade : fade, view));
  return scene;
}

}
