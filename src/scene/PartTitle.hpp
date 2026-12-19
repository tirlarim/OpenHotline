#pragma once

#include "Chapter.hpp"
#include "Text.hpp"

#include <types/types.h>

#include <random>
#include <vector>

namespace openhotline {

struct PartTitleArt {
  Font font;
};

PartTitleArt loadPartTitleArt(const std::filesystem::path& directory);

// objPartTitle: two lines of text that a typewriter writes, one after the other.
class PartTitle {
public:
  // The chapter opens a part of the game.
  PartTitle(PartTitleArt art, Chapter chapter);

  void step();
  Chapter chapter() const { return chapter_; }
  // A letter hit the paper in the last step.
  bool typed() const { return typed_; }
  bool finished() const { return fadingOut_ && fade_ >= 1; }
  // A width above the GMX view extends the scene to the sides of a wide window.
  GmxScene scene(f32 amount, f32 visibleWidth) const;

private:
  struct Speck {
    glm::vec2 position;
    f32 direction;
    f32 turn;
    f32 speed;
    f32 size;
  };

  // In the current language.
  const std::vector<std::string>& lines() const;

  PartTitleArt art_;
  Chapter chapter_;
  usize line_ = 0;
  f32 letters_ = 0;
  // The glow of each new letter.
  std::vector<f32> glow_;
  f32 brightness_ = 1;
  bool typed_ = false;
  bool fadingOut_ = false;
  f32 fade_ = 1;
  f32 previousFade_ = 1;
  std::vector<Speck> specks_;
  i32 steps_ = 0;
  f32 phase_;
  std::mt19937 random_{std::random_device{}()};
};

}
