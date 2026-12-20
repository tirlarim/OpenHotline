#pragma once

#include "GmxScene.hpp"

#include <types/types.h>

#include <array>
#include <random>
#include <vector>

namespace openhotline {

struct CityArt {
  std::vector<SpriteDraw> houses;
  std::vector<SpriteDraw> palms;
  std::vector<SpriteDraw> noise;
};

CityArt loadCityArt(const std::filesystem::path& directory);

// Black houses and palms that pass a driving car.
class CityStreet {
public:
  explicit CityStreet(std::mt19937& random);

  // The distance grows with the time. A negative direction moves the city to the left.
  void append(std::vector<SpriteDraw>& draws, const CityArt& art, glm::vec2 view, f32 steps, f32 direction) const {
    append(draws, art, view, steps, direction * 3, direction * 8);
  }
  // The same with the speeds of the houses and the palms.
  void append(std::vector<SpriteDraw>& draws, const CityArt& art, glm::vec2 view, f32 steps, f32 houses, f32 palms) const;

private:
  struct House {
    f32 start;
    f32 scale;
  };
  std::array<House, 5> houses_;
};

// objInterlude: the drive home at the end of a chapter.
class CityDrive {
public:
  explicit CityDrive(CityArt art);

  void step();
  bool finished() const { return steps_ > duration && fade_ >= 1; }
  // The music ends with the drive.
  f32 volume() const { return steps_ > duration ? 1 - fade_ : 1; }
  // A width above the GMX view extends the scene to the sides of a wide window.
  GmxScene scene(f32 amount, f32 visibleWidth) const;

private:
  static constexpr i32 duration = 240;

  CityArt art_;
  std::mt19937 random_{std::random_device{}()};
  CityStreet street_{random_};
  f32 phase_;
  i32 steps_ = 0;
  f32 fade_ = 1;
  f32 previousFade_ = 1;
};

}
