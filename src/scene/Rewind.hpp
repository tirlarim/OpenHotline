#pragma once

#include "Text.hpp"

#include <types/types.h>

#include <random>
#include <span>
#include <vector>

namespace oh {

struct RewindArt {
  Font date;
  std::vector<SpriteDraw> streaks;
};

RewindArt loadRewindArt(const std::filesystem::path& directory);

// objDateRewind: the date runs back from July 23rd to May 13th, like a tape. The story of the biker begins there.
class Rewind {
public:
  explicit Rewind(RewindArt art);

  void step();
  bool finished() const { return steps_ >= playAt + rewindSteps + pause; }
  // The tape starts to run in this step.
  bool starts() const { return steps_ == playAt; }
  // The tape has stopped, and the music of the biker begins.
  bool stopped() const { return steps_ >= playAt + rewindSteps; }
  i32 month() const { return month_; }
  i32 day() const { return day_; }
  // A width above the GMX view extends the scene to the sides of a wide window.
  GmxScene scene(f32 amount, f32 visibleWidth) const;

private:
  // The first date appears before that.
  static constexpr i32 playAt = 160;
  static constexpr i32 rewindSteps = 270;
  static constexpr i32 pause = 60;

  RewindArt art_;
  i32 steps_ = 0;
  i32 month_ = 7;
  i32 day_ = 23;
  i32 wait_ = 60;
  f32 longestWait_ = 5;
  // How much the picture is torn.
  f32 tear_ = 0;
  std::mt19937 random_{std::random_device{}()};
  // Every step has a picture of its own.
  u32 noise_ = 0;
};

}
