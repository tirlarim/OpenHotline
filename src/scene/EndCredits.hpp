#pragma once
#include "Text.hpp"
#include "credits_generated.h"
#include <types/types.h>
#include <random>
#include <vector>

namespace oh {

struct EndCreditsArt {
  Font topic;
  Font name;
  Font list;
  std::vector<SpriteDraw> blot;
  // From resources/credits.json.
  creditsdata::StoryT words;
};

EndCreditsArt loadEndCreditsArt(const std::filesystem::path& directory);

// rmCredits: the names after the last chapter. At first one after the other, and then a long list that rolls.
class EndCredits {
public:
  explicit EndCredits(EndCreditsArt art);

  // A press ends the credits when the list has passed.
  void step(bool pressed);
  // The player does not want to wait.
  void leave() { leaving_ = true; }
  bool finished() const { return leaving_ && fadeSteps_ == 0; }
  // The music fades out with the picture.
  f32 volume() const;

  usize page() const { return page_; }
  bool rolls() const { return rolls_; }
  // The whole list has passed, and its last words stay on the screen.
  bool rolledOut() const;
  GmxScene scene(f32 amount, glm::vec2 visible) const;

private:
  // Blots grow all over the picture.
  struct Blot {
    // As a share of the view.
    glm::vec2 place;
    // In GMX pixels, since it has appeared.
    glm::vec2 moved;
    f32 angle;
    f32 scale;
    f32 growth;
    f32 frame;
    f32 speed;
    // In GMX pixels per step.
    glm::vec2 drift;
    // How yellow it is in this step.
    f32 yellow;
  };
  Blot makeBlot();
  f32 below(f32 limit);

  EndCreditsArt art_;
  // Enough for a window of any shape. A picture shows as many as its size needs.
  std::vector<Blot> blots_;
  f32 listHeight_;
  usize page_ = 0;
  // Steps until the next page.
  i32 wait_ = 320;
  bool fades_ = false;
  bool topicFades_ = false;
  bool rolls_ = false;
  f32 topicAlpha_ = 0;
  f32 nameAlpha_ = 0;
  // How far the list has come, in pixels of the GMX view.
  f32 rolled_ = 0;
  f32 previousRolled_ = 0;
  bool leaving_ = false;
  i32 fadeSteps_ = 0;
  i32 previousFade_ = 0;
  i32 steps_ = 0;
  f32 flicker_ = 0;
  std::mt19937 random_{std::random_device{}()};
};

}
