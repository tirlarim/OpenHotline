#pragma once
#include "MenuInput.hpp"
#include "PalmRoad.hpp"
#include "Results.hpp"
#include <types/types.h>
#include <optional>

namespace oh {

inline constexpr usize chapterCount = 22;

struct ChapterArt {
  Font menu;
  Font date;
  Font grade;
  std::vector<SpriteDraw> palms;
  // The building of each chapter as a stack of layers.
  std::array<std::vector<SpriteDraw>, chapterCount> maps;
  std::vector<SpriteDraw> masks;
  // For a chapter without a reward.
  SpriteDraw noMask;
  SpriteDraw letter;
};

// objLevelSelect: one page for each chapter. The chapters that this port cannot play yet are locked.
class ChapterScreen {
public:
  enum class Choice { Play, Back };

  explicit ChapterScreen(GameProgress progress);

  // The keys turn the pages one at a time, and the building of the new chapter grows from the ground. A finger drags the
  // row of chapters with itself, so the next one comes in from the side. When it leaves, the row comes to rest on the
  // nearest chapter, or on the next one in the direction of a quick finger. A click or a tap opens the details of the
  // chapter and then plays it, but one on the lines about the story says whether the chapter starts with it.
  std::optional<Choice> step(const MenuInput& input);
  // The chapter in the middle, which a confirmation opens.
  usize chapter() const { return chapter_; }
  bool locked() const { return locked(chapter_); }
  // How far the row of chapters stands away from the chosen one, in pages. The next chapter shows itself on the right for
  // more than 0. Under a finger the nearest chapter is the chosen one, so this is between -0.5 and 0.5. A quick finger that
  // leaves chooses the chapter that it has pulled in, and the row has the rest of the page to go.
  f32 offset() const { return offset_; }
  // The score and the finds of the chapter are open.
  bool details() const { return details_; }
  // Start with the story before the mission.
  bool intro() const { return intro_; }
  void append(std::vector<SpriteDraw>& draws, const ChapterArt& art, glm::vec2 view, f32 amount) const;

private:
  // A building grows layer by layer up to the layers that it shows.
  struct Building {
    f32 layers = 1;
    f32 shown = 16;
  };

  bool locked(usize chapter) const { return !progress_.unlocked(chapter); }
  // The chapter on this side of the chosen one: -1 on the left, 1 on the right. The row is a ring.
  usize beside(i32 side) const;
  // Moves the row with the finger, or brings it to rest.
  void scroll(const MenuInput& input);
  // The chapter on this side is now nearer to the middle than the chosen one, and takes its place.
  void cross(i32 side);
  // The chapter that shows itself beside the chosen one stands complete.
  void showBeside(i32 side);

  GameProgress progress_;
  DirectionPress sideways_;
  DirectionPress vertical_;
  PalmRoad palms_{5};
  usize chapter_ = 0;
  bool details_ = false;
  bool intro_ = false;
  // The building moves to the left for the details.
  f32 slide_ = 0;
  // The building of the chosen chapter. W and S show more or fewer of its layers.
  Building building_;
  // The building of the chapter beside it, and its side. A chapter that crosses the middle keeps its building.
  Building beside_;
  i32 besideSide_ = 0;
  f32 mapAngle_ = 0;
  // See offset(). The drawing moves from the previous step to this one.
  f32 offset_ = 0;
  f32 previousOffset_ = 0;
  // In pages a step. The row keeps the speed of the finger that lets it go.
  f32 speed_ = 0;
  // How far the finger had dragged in the last step, while one drags.
  std::optional<f32> dragged_;
  i32 steps_ = 0;
};

}
