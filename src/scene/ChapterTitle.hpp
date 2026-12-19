#pragma once

#include "Text.hpp"

#include <types/types.h>

#include <array>
#include <random>
#include <vector>

namespace openhotline {

struct ChapterTitleArt {
  Font number;
  Font title;
  Font tip;
  std::vector<SpriteDraw> houses;
  std::vector<SpriteDraw> palms;
};

ChapterTitleArt loadChapterTitleArt(const std::filesystem::path& directory);

// objLevelTitle: the name of the chapter burns into the night while the city passes by.
class ChapterTitle {
public:
  explicit ChapterTitle(ChapterTitleArt art);

  void step();
  bool finished() const { return steps_ > duration && fade_ >= 1; }
  // A width above the GMX view extends the scene to the sides of a wide window.
  GmxScene scene(f32 amount, f32 visibleWidth) const;

private:
  static constexpr i32 duration = 300;

  ChapterTitleArt art_;
  i32 steps_ = 0;
  f32 fade_ = 1;
  f32 previousFade_ = 1;
  usize tip_;
  struct House {
    f32 start;
    f32 scale;
  };
  std::array<House, 5> houses_;
  // Each letter flickers in every step.
  std::array<f32, 16> flicker_{};
  std::mt19937 random_{std::random_device{}()};
};

}
