#pragma once

#include "GmxScene.hpp"
#include "Letters.hpp"

#include <types/types.h>

#include <glm/vec2.hpp>

#include <array>
#include <optional>
#include <vector>

namespace openhotline {

// The sixteen letters use twelve different glyphs. Equal glyphs fit into each other's places.
inline constexpr usize glyphCount = 12;

struct PuzzleArt {
  // One frame for each glyph.
  std::vector<SpriteDraw> letters;
  // An empty place, and the same one under a letter.
  std::vector<SpriteDraw> socket;
  // Glyphs in the right place, each with its animation.
  std::array<std::vector<SpriteDraw>, glyphCount> placed;
  SpriteDraw cursor;
};

struct PuzzleLetter {
  usize glyph;
  // In GMX pixels from the center of the view.
  glm::vec2 position;
  // The letters fly in from the sides.
  f32 slide = 0;
};

// The found letters and the places of the secret sentence. The player drags the letters into it.
class LetterPuzzle {
public:
  explicit LetterPuzzle(const FoundLetters& found);

  struct Input {
    std::optional<glm::vec2> pointer;
    bool pressed = false;
    bool held = false;
    bool back = false;
  };
  void step(const Input& input);
  // Everything has left the view.
  bool finished() const { return leavingSteps_ >= leavingDuration; }

  const std::vector<PuzzleLetter>& letters() const { return letters_; }
  const FoundLetters& placed() const { return placed_; }
  static glm::vec2 place(usize letter);

  void append(std::vector<SpriteDraw>& draws, const PuzzleArt& art, glm::vec2 view) const;

private:
  static constexpr i32 leavingDuration = 31;

  // The empty place under a letter, if there is one.
  std::optional<usize> placeUnder(const PuzzleLetter& letter) const;
  void drop();

  std::vector<PuzzleLetter> letters_;
  FoundLetters placed_;
  std::optional<usize> dragged_;
  std::optional<glm::vec2> pointer_;
  // The height of the places above their final position.
  f32 lift_ = 160;
  i32 leavingSteps_ = 0;
  i32 steps_ = 0;
};

}
