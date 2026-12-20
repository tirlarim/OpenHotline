#pragma once

#include "Conversation.hpp"

#include <types/types.h>

#include <glm/vec2.hpp>

#include <array>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace oh {

// objFinalDialogue and objFinalDialogue2: the biker and the two janitors in their sewer. He asks five questions and picks
// each of them himself. If he has read their files, they tell him everything without a question.
class Interrogation {
public:
  explicit Interrogation(bool files);

  struct Input {
    // The mouse, in GMX pixels from the center of a view of this size.
    std::optional<glm::vec2> pointer;
    glm::vec2 view{480, 270};
    f32 vertical = 0;
    bool click = false;
    // Any key that confirms the choice.
    bool confirm = false;
    // Held for half a second, this ends what they say at the moment.
    bool skip = false;
  };
  void step(const Input& input);

  bool asks() const { return pages_.empty(); }
  // The picture has left the view as well.
  bool finished() const { return closing_ && panel_ <= 0; }
  usize round() const { return round_; }
  usize page() const { return page_; }
  // Of the two questions on the screen.
  usize selected() const { return selected_; }
  Face face() const { return face_; }

  void append(std::vector<SpriteDraw>& draws, const HudArt& art, glm::vec2 view, const Settings& settings) const;

private:
  static constexpr usize rounds = 5;

  static std::optional<usize> lineUnder(const Input& input);
  void ask();
  void pick(usize question);
  void turnPage();
  void endSpeech();
  void show(Face face);

  // Empty while the player picks a question.
  std::span<const std::string> pages_;
  std::span<const Face> faces_;
  bool files_;
  usize round_ = 0;
  usize page_ = 0;
  usize selected_ = 0;
  // Empty until the first step, so a key held since the walk does not move the selection.
  std::optional<i32> direction_;
  std::optional<glm::vec2> pointer_;
  Face face_ = Face::Biker;
  // The panel slides out and comes back with this face.
  std::optional<Face> nextFace_;
  bool closing_ = false;
  i32 reload_ = 10;
  i32 skipSteps_ = 0;
  i32 steps_ = 0;
  f32 bars_ = Conversation::closedBars;
  f32 panel_ = 0;
};

}
