#include "LetterPuzzle.hpp"

#include "Angles.hpp"
#include "Palette.hpp"

#include <glm/common.hpp>

#include <algorithm>
#include <cmath>
#include <random>
#include <utility>

namespace oh {
namespace {

constexpr std::array<usize, letterCount> glyphs{0, 1, 2, 3, 4, 5, 6, 7, 0, 7, 8, 9, 10, 11, 3, 2};
// objPuzzle places them in a view of 400 by 256 pixels. This port centers that view in its wider one.
constexpr std::array<f32, letterCount> places{30, 54, 76, 98, 122, 144, 166, 188, 212, 234, 258, 280, 302, 326, 348, 370};
constexpr glm::vec2 roomCenter{200, 128};
constexpr f32 halfView = 240;
constexpr f32 placeHeight = 118;
constexpr f32 halfLetter = 11;
constexpr f32 leavingSpeed = 16;

}

glm::vec2 LetterPuzzle::place(usize letter) {
  return glm::vec2(places.at(letter), placeHeight) - roomCenter;
}

LetterPuzzle::LetterPuzzle(const FoundLetters& found, bool solved) : known_(solved) {
  if (solved) return;
  std::mt19937 random{std::random_device{}()};
  std::uniform_real_distribution<f32> x(halfLetter - halfView, halfView - halfLetter);
  std::uniform_real_distribution<f32> y(64 - roomCenter.y, 192 - roomCenter.y);
  for (usize letter = 0; letter < letterCount; ++letter) {
    if (!found.test(letter)) continue;
    const glm::vec2 position{x(random), y(random)};
    letters_.push_back({glyphs[letter], position, random() % 2 == 0 ? -400.0F : 400.0F});
  }
}

std::optional<usize> LetterPuzzle::placeUnder(const PuzzleLetter& letter) const {
  std::optional<usize> nearest;
  // A little more than half the distance between two places.
  f32 distance = 14;
  for (usize index = 0; index < letterCount; ++index) {
    const auto offset = glm::abs(letter.position - place(index));
    if (offset.x >= distance || offset.y >= 2 * halfLetter || placed_.test(index)) continue;
    const bool occupied = std::ranges::any_of(letters_, [&](const PuzzleLetter& other) {
      return &other != &letter && other.position == place(index);
    });
    if (occupied) continue;
    nearest = index;
    distance = offset.x;
  }
  return nearest;
}

void LetterPuzzle::drop() {
  const auto index = *std::exchange(dragged_, std::nullopt);
  auto& letter = letters_[index];
  const auto target = placeUnder(letter);
  if (!target) return;
  letter.position = place(*target);
  if (letter.glyph != glyphs[*target]) return;
  placed_.set(*target);
  letters_.erase(letters_.begin() + static_cast<isize>(index));
}

void LetterPuzzle::write() {
  constexpr i32 start = 30;
  constexpr i32 pause = 5;
  if (!known_ || solved() || leavingSteps_ > 0 || steps_ < start || (steps_ - start) % pause != 0) return;
  placed_.set(static_cast<usize>((steps_ - start) / pause));
  writes_ = true;
}

void LetterPuzzle::step(const Input& input) {
  ++steps_;
  writes_ = false;
  write();
  if (solved()) glow_ = std::min(1.0F, glow_ + 0.1F);
  lift_ = std::max(0.0F, lift_ - 8);
  for (auto& letter : letters_) letter.slide *= 0.8F;
  if (input.pointer) pointer_ = input.pointer;
  if (leavingSteps_ > 0 || input.back) {
    dragged_.reset();
    ++leavingSteps_;
    return;
  }
  if (input.pressed && !dragged_ && pointer_) {
    // The last letter is on top.
    for (usize index = letters_.size(); index-- > 0;) {
      const auto offset = glm::abs(letters_[index].position - *pointer_);
      if (std::max(offset.x, offset.y) > halfLetter) continue;
      dragged_ = index;
      break;
    }
  }
  if (!dragged_) return;
  auto& position = letters_[*dragged_].position;
  position = {pointer_->x, std::clamp(pointer_->y, 64 - roomCenter.y, 192 - roomCenter.y)};
  if (!input.held) drop();
}

// The finished sentence shines. Long shadows of light grow out of every letter and shrink again.
void LetterPuzzle::appendGlow(std::vector<SpriteDraw>& draws, const PuzzleArt& art, glm::vec2 center) const {
  const glm::vec2 source{0, 0.25F * 2 * roomCenter.y};
  for (usize index = 0; index < letterCount; ++index) {
    const auto frame = places[index] * 0.025F - static_cast<f32>(steps_) * 0.25F;
    const auto layers = std::max(1, static_cast<i32>(glow_ * (8 - 16 * gm::sine(std::round(frame) / 13 * 360))));
    const auto away = directionVector(directionOf(place(index) - source));
    for (i32 layer = 0; layer < layers; ++layer) {
      const auto i = static_cast<f32>(layer);
      const auto share = i / static_cast<f32>(layers);
      auto light = art.glow[glyphs[index]];
      light.position = center + place(index) + 0.5F * i * away;
      light.scale = glm::vec2(1 + i * 0.01F);
      light.additive = true;
      light.color = gm::pack(glm::mix(gm::fuchsia, glm::mix(gm::aqua, gm::black, share), share) * glow_);
      draws.push_back(std::move(light));
    }
  }
}

void LetterPuzzle::append(std::vector<SpriteDraw>& draws, const PuzzleArt& art, glm::vec2 view) const {
  const auto center = view * 0.5F;
  const auto away = static_cast<f32>(leavingSteps_) * leavingSpeed;
  const auto append = [&](SpriteDraw pose, glm::vec2 position) {
    pose.position = center + position;
    draws.push_back(std::move(pose));
  };
  const auto target = dragged_ ? placeUnder(letters_[*dragged_]) : std::nullopt;
  for (usize index = 0; index < letterCount; ++index) {
    append(art.socket.at(target == index || placed_.test(index) ? 1 : 0), place(index) + glm::vec2(away, -lift_));
  }
  for (const auto& letter : letters_) append(art.letters.at(letter.glyph), letter.position + glm::vec2(letter.slide - away, 0));
  for (usize index = 0; index < letterCount; ++index) {
    if (!placed_.test(index)) continue;
    const auto& frames = art.placed[glyphs[index]];
    // The shine runs along the sentence.
    const auto count = static_cast<i32>(frames.size());
    const auto frame = std::lround(places[index] * 0.025F - static_cast<f32>(steps_) * 0.25F) % count;
    append(frames[static_cast<usize>((frame + count) % count)], place(index) + glm::vec2(away, -lift_));
  }
  if (solved() && leavingSteps_ == 0) appendGlow(draws, art, center);
  if (pointer_) append(art.cursor, *pointer_);
}

}
