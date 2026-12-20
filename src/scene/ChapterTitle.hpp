#pragma once

#include "Chapter.hpp"
#include "CityDrive.hpp"
#include "Text.hpp"

#include <types/types.h>

#include <random>
#include <vector>

namespace openhotline {

struct ChapterTitleArt {
  Font number;
  Font title;
  Font tip;
  CityArt city;
};

ChapterTitleArt loadChapterTitleArt(const std::filesystem::path& directory);

// objLevelTitle: the name of the chapter burns into the night while the city passes by.
// Trauma has a pale title in a bright evening, objHospitalTitle, and tips of its own.
class ChapterTitle {
public:
  ChapterTitle(ChapterTitleArt art, Chapter chapter);

  void step();
  Chapter chapter() const { return chapter_; }
  bool finished() const { return steps_ > duration && fade_ >= 1; }
  // A width above the GMX view extends the scene to the sides of a wide window.
  GmxScene scene(f32 amount, f32 visibleWidth) const;

private:
  static constexpr i32 duration = 300;

  ChapterTitleArt art_;
  Chapter chapter_;
  i32 steps_ = 0;
  f32 fade_ = 1;
  f32 previousFade_ = 1;
  std::string_view tip_;
  // Each letter flickers in every step.
  std::vector<f32> flicker_;
  std::mt19937 random_{std::random_device{}()};
  CityStreet street_{random_};
};

}
