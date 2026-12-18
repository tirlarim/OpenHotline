#pragma once

#include "GmxScene.hpp"
#include "Collision.hpp"
#include "Enemy.hpp"
#include "NavigationGrid.hpp"

#include <span>
#include <string>

namespace openhotline {

struct DoorDefinition {
  SpriteDraw draw;
  CollisionBox mask;
  bool horizontal;
  bool solid;
  bool visible;
};

struct DoorState {
  enum class Swinger { None, Player, Enemy };
  enum class EnemyContact { None, Opened, KnockedOut };

  float angle = 0;
  float swingSpeed = 0;
  Swinger swinger = Swinger::None;

  void step(const DoorDefinition& door, std::span<const CollisionBox> furniture);
  void contactPlayer(const DoorDefinition& door, glm::vec2 position, CollisionBox playerMask);
  EnemyContact contactEnemy(const DoorDefinition& door, glm::vec2 position, const CollisionShape& shape);
  CollisionShape shape(const DoorDefinition& door) const;
};

struct RoomExit {
  glm::vec2 position;
  glm::vec2 arrival;
  float reach;
  std::filesystem::path destination;
  std::string label;
};

struct Stairway {
  std::filesystem::path destination;
  glm::vec2 arrival;
  glm::vec2 direction;
  CollisionBox trigger;
  SpriteDraw arrow;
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
  std::vector<EnemySpawn> enemies;
  EnemyAssets enemyAssets;
  NavigationGrid navigation;
  std::vector<SpriteDraw> body;
  std::vector<SpriteDraw> legs;
  std::array<std::vector<SpriteDraw>, 5> armedWalks;
  std::array<std::vector<SpriteDraw>, 5> attacks;
  std::array<std::vector<SpriteDraw>, 5> executions;
  std::array<std::vector<SpriteDraw>, 3> deathFrames;
  std::vector<RoomExit> exits;
  std::optional<Stairway> stairs;
  std::optional<SpriteDraw> arrivalTrain;

  glm::vec2 arrivalFrom(const std::filesystem::path& previous) const;
};

WalkRoom loadWalkRoom(const std::filesystem::path& path);

}
