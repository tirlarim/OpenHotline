#pragma once
#include "Text.hpp"
#include <types/types.h>
#include <random>
#include <string>
#include <vector>

namespace oh {

struct LastRideArt {
  // The asphalt, and the edge and the line over it. Each picture repeats to both sides.
  struct Road {
    SpriteDraw picture;
    f32 width;
    f32 speed;
  };
  std::vector<Road> road;
  std::vector<SpriteDraw> drive;
  std::vector<SpriteDraw> leave;
  std::vector<SpriteDraw> smoke;
  SpriteDraw palm;
  // The middle of the lane.
  f32 lane;
  Font names;
  // The lines that roll, from resources/credits.json.
  std::vector<std::string> list;
};

LastRideArt loadLastRideArt(const std::filesystem::path& directory);

// rmBikeEnding: the biker rides away through the evening, and the names of the authors roll below the road.
class LastRide {
public:
  explicit LastRide(LastRideArt art);

  // A press ends the ride when the last words stand still.
  void step(bool pressed);
  // The player does not want to see all names.
  void leave() { leaving_ = true; }
  bool finished() const { return leaving_ && fade_ >= 1; }
  // The music fades out with the picture.
  f32 volume() const { return leaving_ ? 1 - fade_ : 1; }
  bool rolledOut() const;
  GmxScene scene(f32 amount, glm::vec2 visible) const;

private:
  // As long as A New Morning.
  static constexpr i32 duration = 145 * 60;

  struct Moving {
    glm::vec2 position;
    glm::vec2 previous;
    f32 angle = 0;
    f32 frame = 0;
  };
  f32 below(f32 limit);

  LastRideArt art_;
  f32 listHeight_;
  Moving bike_;
  f32 speed_ = 0;
  // He has reached his place in the middle of the road.
  bool arrived_ = false;
  f32 drift_;
  Moving palm_;
  std::vector<Moving> smoke_;
  // The top of the list.
  f32 list_;
  f32 previousList_;
  bool leaving_ = false;
  f32 fade_ = 1;
  f32 previousFade_ = 1;
  i32 steps_ = 0;
  i32 leaveSteps_ = 0;
  std::mt19937 random_{std::random_device{}()};
};

}
