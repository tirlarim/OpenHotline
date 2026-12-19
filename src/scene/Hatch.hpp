#pragma once

#include "Collision.hpp"
#include "GmxScene.hpp"

#include <types/types.h>

#include <filesystem>
#include <optional>
#include <vector>

namespace openhotline {

// A way between two rooms that the player climbs: the manhole in the toilet of Full House, and the ladder below it.
struct Hatch {
  // The manhole leads down, and the ladder leads up.
  bool down = false;
  glm::vec2 position{0, 0};
  // The player climbs when he touches this.
  CollisionBox touch{};
  std::filesystem::path destination;
  // Where a player stands who comes from the other side.
  glm::vec2 arrival{0, 0};
  std::vector<SpriteDraw> climb;
  // A grate covers the manhole. The player opens it with a crowbar.
  SpriteDraw grate;
  std::vector<SpriteDraw> open;
  SpriteDraw arrow;
};

struct HatchState {
  // The frame of the player who works on the grate.
  std::optional<f32> opening;
  bool open = false;
  // The player climbs down only once.
  bool used = false;
  // The grate slides away over the floor.
  glm::vec2 grateShift{0, 0};
  f32 grateSpeed = 0;
  f32 grateAngle = 0;
  f32 grateSpin = 0;
};

// The man in the sewer.
struct Crocodile {
  std::vector<SpriteDraw> talk;
  std::vector<SpriteDraw> die;
};

}
