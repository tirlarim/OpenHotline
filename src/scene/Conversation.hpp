#pragma once

#include "Hud.hpp"

#include <types/types.h>

#include <array>
#include <span>
#include <string_view>

namespace openhotline {

// Two lines of text that are on the screen together.
using SpeechPage = std::array<std::string_view, 2>;

// A talking head that slides in from the right, with its words below. The game waits until the player has read them.
class Conversation {
public:
  // The pages must outlive the conversation.
  explicit Conversation(std::span<const SpeechPage> pages) : pages_(pages) {}

  // A press turns the page. Holding the skip button for half a second ends the conversation.
  void step(bool advance, bool skip);
  bool talking() const { return talking_; }
  // The picture has left the view as well.
  bool finished() const { return !talking_ && panel_ <= 0; }
  usize page() const { return page_; }

  void append(std::vector<SpriteDraw>& draws, const HudArt& art, std::span<const SpriteDraw> face, glm::vec2 view) const;

private:
  std::span<const SpeechPage> pages_;
  usize page_ = 0;
  bool talking_ = true;
  // Steps until the next press counts. The text fades in meanwhile.
  i32 reload_ = 10;
  i32 skipSteps_ = 0;
  i32 steps_ = 0;
  // The height of the top bar and the width of the colored panel.
  f32 bars_ = 15;
  f32 panel_ = 0;
};

}
