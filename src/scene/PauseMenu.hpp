#pragma once
#include "LetterPuzzle.hpp"
#include "MenuInput.hpp"
#include "Text.hpp"
#include <types/types.h>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <optional>

namespace oh {

struct PauseArt {
  Font title;
  Font menu;
  PuzzleArt puzzle;
};

PauseArt loadPauseArt(const std::filesystem::path& directory);

enum class PauseChoice { Resume, Puzzle, Restart, Quit };

struct PauseInput {
  f32 vertical = 0;
  // Any key or button that confirms the choice.
  bool confirm = false;
  // Leaves the puzzle or resumes the game.
  bool back = false;
  // The mouse, in GMX pixels from the center of the view.
  std::optional<glm::vec2> pointer;
  bool pressed = false;
  bool held = false;
  // A click or a tap there, from the center of the view. A tap only acts on the line that it hits, while a click also
  // confirms beside the lines.
  std::optional<glm::vec2> click;
};

// How to show the frozen picture behind the menu: two copies on top of each other that circle around the center.
struct PausePicture {
  // The first copy moves by this many GMX pixels and the second one by the opposite.
  glm::vec2 offset{0, 0};
  glm::vec3 tint{1, 1, 1};
  f32 firstAlpha = 1;
  f32 secondAlpha = 1;
};

// The menu over the frozen game. It slides in, and slides out again before the game goes on.
class PauseMenu {
public:
  // The puzzle needs at least one letter. Its choice stays gray without them.
  // Once solved, it shows the sentence.
  explicit PauseMenu(const FoundLetters& letters = {}, bool solved = false) : letters_(letters), solved_(solved) {}

  // Moves the selection when the vertical direction is pressed again.
  // Returns the choice in the step that carries it out, after its animation. The menu shows the puzzle itself.
  std::optional<PauseChoice> step(const PauseInput& input);

  PauseChoice selected() const { return selected_; }
  const std::optional<LetterPuzzle>& puzzle() const { return puzzle_; }
  // All letters have been in their places at once.
  bool solved() const { return solved_; }
  PausePicture picture() const;
  // The share of the music volume.
  f32 volume() const;
  // The menu on a transparent background.
  GmxScene scene(const PauseArt& art, glm::vec2 view) const;

private:
  enum class Phase { Open, Puzzle, Closing, Quitting };

  bool leaving() const { return phase_ == Phase::Closing || phase_ == Phase::Puzzle; }
  // How far the letters and the choices have moved in.
  f32 progress() const;

  FoundLetters letters_;
  bool solved_;
  std::optional<LetterPuzzle> puzzle_;
  Phase phase_ = Phase::Open;
  PauseChoice selected_ = PauseChoice::Resume;
  // Empty until the first step, so a key held since the game does not move the selection.
  std::optional<i32> direction_;
  i32 steps_ = 0;
  i32 quitSteps_ = 0;
  f32 blur_ = 0;
  f32 bars_ = 0;
  f32 slide_ = 0;
};

}
