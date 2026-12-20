#pragma once

#include "CityDrive.hpp"

#include <types/types.h>

#include <random>

namespace openhotline {

// objHospitalTransition: the patient walks home through the evening, and his eyes fall shut again and again.
class WalkHome {
public:
  explicit WalkHome(CityArt art);

  void step();
  bool finished() const { return finished_; }
  // A width above the GMX view extends the scene to the sides of a wide window.
  GmxScene scene(f32 amount, f32 visibleWidth) const;

private:
  CityArt art_;
  std::mt19937 random_{std::random_device{}()};
  CityStreet street_{random_};
  f32 phase_;
  i32 steps_ = 0;
  f32 fade_ = 1;
  f32 previousFade_ = 1;
  // The eyelids move to one height after the other. These are the black bars at the top and at the bottom.
  usize stage_ = 0;
  i32 waited_ = 0;
  bool finished_ = false;
  f32 height_ = 129;
  f32 previousHeight_ = 129;
  // The noise in front of his eyes: how strong it is, and its color in this step.
  f32 noise_;
  u32 noiseColor_ = 0xff000000;
};

}
