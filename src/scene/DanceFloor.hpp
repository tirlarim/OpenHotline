#pragma once

#include "Collision.hpp"
#include "GmxScene.hpp"

#include <types/types.h>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <array>
#include <random>
#include <vector>

namespace openhotline {

// The dance floor of the club and the lights above it. They only change the picture.
struct DanceFloor {
  struct Tile {
    // The top-left corner.
    glm::vec2 position;
    // Each tile starts at its own step of the pulse.
    i32 start;
  };

  struct Spotlight {
    SpriteDraw lamp;
    // Its light stays in this part of the room.
    CollisionBox area;
  };

  std::vector<Tile> tiles;
  std::vector<SpriteDraw> patterns;
  std::vector<SpriteDraw> frame;
  // The four pictures of the pulse, for each pattern.
  std::array<std::vector<SpriteDraw>, 4> glow;
  // Lamps that turn around and throw four beams.
  std::vector<SpriteDraw> lamps;
  std::vector<Spotlight> spotlights;
};

// The bright circle of a spotlight. It wanders over the dance floor.
struct SpotlightState {
  glm::vec2 position;
  glm::vec2 previous;
  f32 direction = 0;
  f32 speed = 0;
  glm::vec3 color{1, 1, 1};
};

std::vector<SpotlightState> startSpotlights(const DanceFloor& floor, std::mt19937& random);
// The random numbers belong to the picture, so the lights never change a fight.
void stepSpotlights(const DanceFloor& floor, std::vector<SpotlightState>& spots, std::mt19937& random);
// Most of the time all lights flash. They are on in every other step then.
bool lightsOn(i32 ticks);

}
