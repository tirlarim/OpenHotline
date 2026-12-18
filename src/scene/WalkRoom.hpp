#pragma once

#include "GmxScene.hpp"

#include <string>

namespace openhotline {

struct CollisionBox {
  float left;
  float top;
  float right;
  float bottom;
};

struct RoomExit {
  glm::vec2 position;
  glm::vec2 arrival;
  float reach;
  std::filesystem::path destination;
  std::string label;
};

struct WalkRoom {
  GmxScene scenery;
  PixelRect view;
  std::string title;
  glm::vec2 spawn{0, 0};
  CollisionBox playerMask{-8, -8, 8, 8};
  std::vector<CollisionBox> obstacles;
  std::vector<SpriteDraw> body;
  std::vector<SpriteDraw> legs;
  std::vector<RoomExit> exits;

  glm::vec2 arrivalFrom(const std::filesystem::path& previous) const;
};

WalkRoom loadWalkRoom(const std::filesystem::path& path);

}
