#pragma once

#include "MenuInput.hpp"
#include "PalmRoad.hpp"
#include "Results.hpp"

#include <types/types.h>

#include <optional>

namespace openhotline {

inline constexpr usize chapterCount = 16;

struct ChapterArt {
  Font menu;
  Font date;
  Font grade;
  std::vector<SpriteDraw> palms;
  // The building of each chapter as a stack of layers.
  std::array<std::vector<SpriteDraw>, chapterCount> maps;
  std::vector<SpriteDraw> masks;
  SpriteDraw letter;
  // Stands for the mask of a chapter that has none.
  SpriteDraw noMask;
};

// objLevelSelect: one page for each chapter. The chapters that this port cannot play yet are locked.
class ChapterScreen {
public:
  enum class Choice { Play, Back };

  explicit ChapterScreen(GameProgress progress);

  std::optional<Choice> step(const MenuInput& input);
  usize chapter() const { return chapter_; }
  bool locked() const { return !progress_.unlocked(chapter_); }
  // The score and the finds of the chapter are open.
  bool details() const { return details_; }
  // Start with the story before the mission.
  bool intro() const { return intro_; }
  void append(std::vector<SpriteDraw>& draws, const ChapterArt& art, glm::vec2 view, f32 amount) const;

private:
  GameProgress progress_;
  DirectionPress sideways_;
  DirectionPress vertical_;
  PalmRoad palms_{5};
  usize chapter_ = 0;
  bool details_ = false;
  bool intro_ = false;
  // The building moves to the left for the details.
  f32 slide_ = 0;
  // The building grows layer by layer. W and S show more or fewer of them.
  f32 layers_ = 1;
  f32 shownLayers_ = 16;
  f32 mapAngle_ = 0;
  i32 steps_ = 0;
};

}
