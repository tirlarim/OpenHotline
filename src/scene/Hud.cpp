#include "Hud.hpp"
#include "Palette.hpp"
#include "Texts.hpp"
#include <glm/common.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec3.hpp>
#include <algorithm>
#include <array>
#include <cmath>

namespace oh {
namespace {

using namespace gm;

constexpr u32 blackColor = 0xff000000;

constexpr i32 doneCycle = 240;
constexpr i32 titleDuration = 240;
constexpr f32 titleRamp = 60;

// lengthdir_x and lengthdir_y with a length of one.
glm::vec2 around(f32 degrees) { return {cosine(degrees), -sine(degrees)}; }

// The two layers of every pulsing label move around each other.
u32 innerColor(f32 phase) {
  return pack(glm::mix(glm::mix(aqua, fuchsia, 0.5F + 0.5F * cosine(phase * 2.32F)), white, 0.5F + 0.5F * cosine(phase * 3)));
}
u32 outerColor(f32 phase, f32 direction) {
  return pack(glm::mix(maroon, glm::mix(aqua, fuchsia, 0.5F + 0.5F * direction * cosine(phase * 2.32F)), 0.75F + 0.25F * cosine(phase * 3)));
}

void appendRectangle(std::vector<SpriteDraw>& draws, glm::vec2 first, glm::vec2 last, u32 color) {
  draws.push_back({.texture = solidTexture, .source = {0, 0, 1, 1}, .position = first, .scale = last - first, .color = color});
}

void appendOutline(std::vector<SpriteDraw>& draws, const Font& font, std::string_view text, TextPlace place, u32 color) {
  const auto anchor = place.anchor;
  for (const auto offset : {glm::vec2{-1, 0}, glm::vec2{1, 0}, glm::vec2{0, -1}, glm::vec2{0, 1}}) {
    place.anchor = anchor + offset;
    appendText(draws, font, text, place, color);
  }
}

}

void Hud::step(const HudStatus& status) {
  status_ = status;
  ++steps_;

  // The counter runs faster the further it is behind.
  const auto behind = status.score - shownScore_;
  rising_ = behind > 0 || !status.enemies || status.dead;
  if (behind > 1'000) shownScore_ += 500;
  else if (behind > 200) shownScore_ += 100;
  else if (behind > 20) shownScore_ += 20;
  else if (behind > 0) ++shownScore_;
  else shownScore_ = status.score;
  phase_ += rising_ ? 8 : 1;

  if (status.done) doneSteps_ = doneSteps_ > 0 ? doneSteps_ - 1 : doneCycle;
  else doneSteps_ = 0;
  if (status.done || status.dead) promptHeight_ = std::min(20.0F, promptHeight_ + 1);
  else if ((status.ammo || (status.knives && *status.knives > 0)) && !status.story) promptHeight_ = promptHeight_ < 16 ? promptHeight_ + 4 : 20;
  // The sign of an empty hand sinks while there is somebody left to shoot at.
  else if (status.story || status.enemies) promptHeight_ = std::max(-32.0F, promptHeight_ - 1);
  titleSteps_ = std::max(0, titleSteps_ - 1);

  if (banner_) {
    banner_->angle += banner_->chapter ? 4 : 5;
    banner_->wave += 8;
    if (banner_->angle >= 360) banner_.reset();
  }
  for (auto& popup : popups_) {
    popup.previous = popup.position;
    popup.position.y += popup.speed;
    popup.phase += 4;
    if (popup.leaving) {
      popup.scale -= 0.1F;
      popup.speed += 0.2F;
    } else if (popup.scale < 0.9F) {
      popup.scale += 0.006125F;
    } else {
      popup.leaving = true;
    }
  }
  std::erase_if(popups_, [](const ScorePopup& popup) { return popup.scale <= 0; });
}

void Hud::addPoints(i32 points, glm::vec2 position) {
  popups_.push_back({.points = withValue(texts().hud->award, "points", points), .position = position, .previous = position,
                     .phase = static_cast<f32>(steps_ * 7 % 360)});
}

void Hud::addCombo(i32 size, i32 points, glm::vec2 position) {
  addPoints(points, position);
  popups_.back().title = withValue(texts().hud->combo, "size", size);
}

void Hud::showStageClear() {
  banner_ = Banner{texts().hud->stage_clear, false};
}

void Hud::showChapterClear() {
  banner_ = Banner{texts().hud->chapter_clear, true};
}

void Hud::showFind(std::string_view text) {
  banner_ = Banner{std::string(text), false};
}

void Hud::showTitle(std::string_view title) {
  title_ = title;
  titleSteps_ = titleDuration;
}

std::string Hud::scoreText() const {
  const auto& words = *texts().hud;
  if (status_.dead) return words.dead;
  if (!status_.done) return withValue(words.points, "points", shownScore_);
  return doneSteps_ <= doneCycle / 2 ? withValue(words.final_points, "points", shownScore_) : words.chapter_done;
}

std::string Hud::rounds() const {
  if (status_.dead) return "";
  if (!status_.knives) return status_.ammo ? ammoText() : "";
  if (status_.story && !status_.armed) return "";
  if (*status_.knives > 0) return withValue(texts().hud->knives, "count", *status_.knives);
  return status_.story ? "" : texts().hud->no_knives;
}

std::string Hud::prompt() const {
  if (status_.dead) return status_.touch ? texts().hud->tap_to_restart : texts().hud->restart;
  if (status_.done) return status_.knives ? texts().hud->go_to_bike : texts().hud->go_to_car;
  // The sign lies where a thumb walks on a touch screen.
  if (status_.story || promptHeight_ <= -32 || status_.touch) return "";
  if (status_.knives) return *status_.knives > 0 ? withValue(texts().hud->knives, "count", *status_.knives) : texts().hud->no_knives;
  return status_.ammo ? ammoText() : texts().hud->no_gun;
}

std::string Hud::ammoText() const {
  return withValue(withValue(texts().hud->rounds, "loaded", status_.ammo->first), "capacity", status_.ammo->second);
}

void Hud::appendPopups(std::vector<SpriteDraw>& draws, const HudArt& art, f32 amount) const {
  const auto& font = art.points;
  for (const auto& popup : popups_) {
    const auto center = glm::mix(popup.previous, popup.position, amount);
    const auto turn = around(popup.phase * 4);
    const auto line = [&](std::string_view text, f32 offset) {
      const TextPlace place{.alignment = {0.5F, 0.5F}, .scale = glm::vec2(popup.scale)};
      const auto layer = [&](glm::vec2 shift, u32 color) {
        auto moved = place;
        moved.anchor = center + glm::vec2(0, offset * popup.scale) + shift;
        appendText(draws, font, text, moved, color);
      };
      for (const auto edge : {glm::vec2{-1, 0}, glm::vec2{1, 0}, glm::vec2{0, -1}, glm::vec2{0, 1}}) {
        layer(turn + edge, blackColor);
        layer(-turn + edge, blackColor);
      }
      layer(turn, outerColor(popup.phase, 1));
      layer(-turn, innerColor(popup.phase));
    };
    if (popup.title.empty()) {
      line(popup.points, 0);
      continue;
    }
    const auto half = lineHeight(font) * 0.5F;
    line(popup.title, -half);
    line(popup.points, half);
  }
}

void Hud::appendBanner(std::vector<SpriteDraw>& draws, const HudArt& art, glm::vec2 view) const {
  if (!banner_) return;
  const auto& font = (banner_->chapter ? art.points : art.banner).covering(banner_->text);
  const auto growth = 0.5F - 0.5F * cosine(banner_->angle);
  const auto outline = pack(glm::vec3(0), banner_->angle > 180 ? growth : 1);
  auto x = view.x * 0.5F - textWidth(font, banner_->text) * 0.5F;
  const auto letters = splitLetters(banner_->text);
  for (usize index = 0; index < letters.size(); ++index) {
    const auto letter = letters[index];
    TextPlace place{.anchor = {x, view.y * 0.5F}, .alignment = {0, 0.5F}};
    appendOutline(draws, font, letter, place, outline);
    // Each letter is a stack of copies. Its height runs along the word as a wave.
    const auto height = (5 + 4 * cosine(banner_->wave + static_cast<f32>(index) * 60)) * growth;
    for (i32 layer = 0; layer < static_cast<i32>(height); ++layer) {
      const auto level = static_cast<f32>(layer);
      place.anchor.y = view.y * 0.5F - level * 0.35F;
      appendText(draws, font, letter, place, pack(glm::mix(maroon, yellow, level * 0.1F)));
    }
    x += textWidth(font, letter);
  }
}

void Hud::appendOverlay(std::vector<SpriteDraw>& draws, const HudArt& art, glm::vec2 view, const Settings& settings) const {
  const auto outer = outerColor(phase_, -1);
  const auto inner = innerColor(phase_);
  const auto label = [&](const Font& font, std::string_view text, glm::vec2 center, f32 scale, f32 sway, u32 front) {
    TextPlace place{.anchor = center + around(phase_) * scale, .alignment = {0.5F, 0.5F}, .scale = glm::vec2(scale),
                    .angle = 2 * cosine(phase_ * 1.34F + sway)};
    appendText(draws, font, text, place, outer);
    place.anchor = center - around(phase_) * scale;
    place.angle = 2 * cosine(phase_ * 1.34F + sway - 10);
    appendText(draws, font, text, place, front);
  };

  const auto score = scoreText();
  const auto& scoreFont = rising_ ? art.scoreRising : art.score;
  const auto scoreWidth = textWidth(scoreFont, score);
  if (!status_.story || (status_.dead && !status_.quiet)) {
    appendRectangle(draws, {view.x - 24 - scoreWidth, 8}, {view.x, 32}, blackColor);
    // New points and the end of the fight turn the number white.
    label(scoreFont, score, {view.x - 18 - scoreWidth * 0.5F, 20}, 1, 0, rising_ ? 0xffffffff : inner);
  }

  // The font of the hints has no small letters that match the original.
  const auto named = [&](std::string_view value) { return upperCase(withKeys(value, settings, status_.pad)); };
  // The rounds keep the small letters of the score.
  const auto sign = prompt();
  if (const auto text = status_.dead ? named(sign) : sign; !text.empty()) {
    const auto width = textWidth(art.score, text);
    const auto y = view.y - promptHeight_;
    appendRectangle(draws, {0, y - 11}, {24 + width, y + 11}, blackColor);
    label(art.score, text, {18 + width * 0.5F, y}, 1, 0, inner);
  }
  if (status_.ammo && !status_.dead && status_.story && !status_.touch) {
    // scrStoryDrawAmmo has no sign behind the rounds in the tutorial.
    const auto text = ammoText();
    const auto phase = static_cast<f32>(steps_) * 32;
    const auto level = 0.25F + 0.25F * cosine(phase);
    appendText(draws, art.score, text, {.anchor = {9, view.y - 43}}, pack(glm::mix(gm::black, maroon, level)));
    appendText(draws, art.score, text, {.anchor = {8, view.y - 44}}, pack(glm::mix(white, red, level)));
  }
  if (status_.armed && *status_.knives > 0 && !status_.dead && !status_.touch) {
    // The same for the knives of the biker.
    const auto text = withValue(texts().hud->knives, "count", *status_.knives);
    const auto level = 0.25F + 0.25F * cosine(static_cast<f32>(steps_) * 32);
    appendText(draws, art.score, text, {.anchor = {9, view.y - 43}}, pack(glm::mix(gm::black, maroon, level)));
    appendText(draws, art.score, text, {.anchor = {8, view.y - 44}}, pack(glm::mix(white, red, level)));
  }
  if (!status_.hint.empty()) {
    constexpr f32 scale = 0.75F;
    const auto hint = named(status_.hint);
    const auto half = textWidth(art.score, hint) * scale * 0.5F + 3;
    appendRectangle(draws, {view.x * 0.5F - half, view.y - 22}, {view.x * 0.5F + half, view.y}, blackColor);
    label(art.score, hint, {view.x * 0.5F, view.y - 11}, scale, 90, inner);
  }
  if (titleSteps_ > 0) {
    const auto steps = static_cast<f32>(titleSteps_);
    const auto alpha = std::min({1.0F, (titleDuration - steps) / titleRamp, steps / titleRamp});
    TextPlace place{.anchor = {view.x * 0.5F + 1, view.y * 0.7F + 1}, .alignment = {0.5F, 0}};
    appendText(draws, art.title, title_, place, pack(glm::vec3(0), alpha));
    place.anchor -= glm::vec2(1, 1);
    appendText(draws, art.title, title_, place, pack(white, alpha));
  }
}

void Hud::appendCursor(std::vector<SpriteDraw>& draws, const HudArt& art, glm::vec2 position, CursorAction action, bool locked) const {
  // The shadow is always plain.
  const auto append = [&](SpriteDraw pose, u32 color, bool additive) {
    pose.position = position + glm::vec2(1, 1);
    pose.color = 0x80000000;
    draws.push_back(pose);
    pose.position = position;
    pose.color = color;
    pose.additive = additive;
    draws.push_back(std::move(pose));
  };
  const auto time = static_cast<f32>(steps_);
  if (action != CursorAction::None) {
    const auto hue = glm::mix(aqua, fuchsia, 0.5F + 0.5F * cosine(time * 3.27F));
    append(art.actions.at(action == CursorAction::Execute ? 0 : 1), pack(glm::mix(hue, white, 0.5F - 0.5F * sine(time * 1.97F))), false);
  }
  // objEffector adds the white crosshair to the picture. scrLockInEffectStep draws one that holds an enemy red and plain.
  append(art.cursor[static_cast<usize>(time * 0.4F) % art.cursor.size()], pack(locked ? red : white), !locked);
}

}
