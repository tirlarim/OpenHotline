#pragma once

#include "GmxScene.hpp"

#include <span>
#include <string>

namespace openhotline {

struct CollisionBox {
  float left;
  float top;
  float right;
  float bottom;
};

struct DoorDefinition {
  SpriteDraw draw;
  CollisionBox mask;
  bool horizontal;
  bool solid;
  bool visible;
};

struct DoorState {
  float angle = 0;
  float swingSpeed = 0;

  void step(const DoorDefinition& door, std::span<const CollisionBox> furniture);
  void contactPlayer(const DoorDefinition& door, glm::vec2 position, CollisionBox playerMask);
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
  bool persistent = false;
  std::vector<CollisionBox> obstacles;
  std::vector<CollisionBox> furniture;
  std::vector<DoorDefinition> doors;
  std::vector<SpriteDraw> body;
  std::vector<SpriteDraw> legs;
  std::vector<RoomExit> exits;

  glm::vec2 arrivalFrom(const std::filesystem::path& previous) const;
};

WalkRoom loadWalkRoom(const std::filesystem::path& path);

}
