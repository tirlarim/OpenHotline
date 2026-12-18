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

struct Car {
  SpriteDraw bottom;
  std::vector<SpriteDraw> frames;
  CollisionBox boardingBounds;
  std::filesystem::path destination;
  glm::vec2 boardingDirection;
};

enum class CarPhase { Parked, Boarding, Departing };

struct CarState {
  CarPhase phase = CarPhase::Parked;
  int animationSteps = 0;
  int departureSteps = 0;

  std::size_t frame() const;
};

struct Stairway {
  std::filesystem::path destination;
  glm::vec2 arrival;
  glm::vec2 direction;
  CollisionBox trigger;
  SpriteDraw arrow;
};

struct BriefcaseDrop {
  glm::vec2 position;
  float speed;
  float angle;
  float spin;
  float phase;
};

struct BriefcaseArt {
  SpriteDraw item;
  SpriteDraw arrow;
  CollisionBox mask;
};

struct Dumpster {
  std::vector<SpriteDraw> frames;
  CollisionBox bounds;
  SpriteDraw arrow;
  std::vector<SpriteDraw> depositFrames;
};

struct AlleyEncounter {
  int ticks = 0;

  // The deposit pose starts at frame 1 and advances by 0.5; the lid advances by 0.2.
  bool depositing() const { return ticks < 10; }
  std::size_t lidFrame() const { return static_cast<std::size_t>(ticks / 5); }
};

struct SubwayDoor {
  glm::vec2 position;
  bool opens;
};

struct SubwayTrain {
  SpriteDraw draw;
  CollisionBox bounds;
  std::vector<SubwayDoor> doors;
  std::vector<SpriteDraw> frames;
  std::vector<CollisionBox> openObstacles;
  NavigationGrid openNavigation;
};

struct SubwayTrainState {
  int ticks = 0;
  bool solid = true;
  bool cleared = false;

  bool controlsLocked() const;
  bool enemiesSpawned() const;
  bool doorsClosing() const;
  std::size_t doorFrame() const;
};

struct WalkGeometry {
  std::span<const CollisionBox> obstacles;
  const NavigationGrid& navigation;
};

struct WalkRoomState {
  std::vector<DoorState> doors;
  std::vector<EnemyState> enemies;
  std::vector<WeaponDrop> weapons;
  std::mt19937 random{0x4d657472U};
  std::optional<BriefcaseDrop> briefcase;
  std::optional<SubwayTrainState> train;
  std::optional<AlleyEncounter> alley;
};

struct WalkRoom {
  GmxScene scenery;
  PixelRect view;
  std::string title;
  glm::vec2 spawn{0, 0};
  PlayerInventory spawnInventory;
  CollisionBox playerMask{-8, -8, 8, 8};
  bool persistent = false;
  std::vector<CollisionBox> obstacles;
  std::vector<CollisionBox> furniture;
  std::vector<CollisionBox> alleyExitBarriers;
  std::vector<DoorDefinition> doors;
  std::vector<EnemySpawn> enemies;
  EnemyAssets enemyAssets;
  NavigationGrid navigation;
  std::vector<SpriteDraw> body;
  std::vector<SpriteDraw> legs;
  std::vector<SpriteDraw> bagWalk;
  std::vector<SpriteDraw> bagAttack;
  std::vector<SpriteDraw> bagExecution;
  std::array<std::vector<SpriteDraw>, 5> armedWalks;
  std::array<std::vector<SpriteDraw>, 5> attacks;
  std::array<std::vector<SpriteDraw>, 5> executions;
  std::array<std::vector<SpriteDraw>, 3> deathFrames;
  std::optional<Car> car;
  std::optional<Stairway> stairs;
  std::optional<BriefcaseArt> briefcaseArt;
  std::optional<SubwayTrain> train;
  std::optional<Dumpster> dumpster;

  WalkGeometry geometry(const WalkRoomState& state) const;
  glm::vec2 arrivalFrom(const std::filesystem::path& previous) const;
};

WalkRoom loadWalkRoom(const std::filesystem::path& path);

}
