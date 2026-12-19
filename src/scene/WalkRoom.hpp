#pragma once

#include "GmxScene.hpp"
#include "Collision.hpp"
#include "Effects.hpp"
#include "Enemy.hpp"
#include "Hud.hpp"
#include "Letters.hpp"
#include "MaskMenu.hpp"
#include "NavigationGrid.hpp"
#include "RoomId.hpp"
#include "Sound.hpp"

#include <types/types.h>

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
  // A door that was almost at rest creaks when it starts to swing.
  static constexpr f32 quietSpeed = 2;

  f32 angle = 0;
  f32 swingSpeed = 0;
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
  i32 animationSteps = 0;
  f32 departureSteps = 0;

  usize frame() const;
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
  f32 speed;
  f32 angle;
  f32 spin;
  f32 phase;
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
  std::vector<SpriteDraw> vomitFrames;
  // The talking head of the conversation.
  std::vector<SpriteDraw> hoboFace;
};

struct AlleyEncounter {
  i32 ticks = 0;

  // The deposit pose starts at frame 1 and advances by 0.5; the lid advances by 0.2.
  bool depositing() const { return ticks < 10; }
  usize lidFrame() const { return static_cast<usize>(ticks / 5); }
};

// Scenery that moves in place, such as fire and laundry.
struct Decoration {
  std::vector<SpriteDraw> frames;
  f32 firstFrame;
  f32 frameSpeed;
  std::optional<glm::vec2> shadow;
};

// A letter that moves only for a player who is near or has an eye for secrets.
struct HiddenToken {
  usize letter = 0;
  std::vector<SpriteDraw> frames;
  CollisionBox bounds;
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
  i32 ticks = 0;
  bool solid = true;
  bool cleared = false;

  bool controlsLocked() const;
  bool enemiesSpawned() const;
  bool doorsClosing() const;
  usize doorFrame() const;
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
  // The hidden letter is no longer in the room.
  bool letterTaken = false;
  EffectState effects;
  // What the last step made audible.
  std::vector<Sound> sounds;
};

struct WalkRoom {
  RoomId id = RoomId::Other;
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
  // Masks on the head, by mask number.
  std::vector<SpriteDraw> masks;
  // The player pulls a mask over his head. The cover has its own frames for each mask.
  std::vector<SpriteDraw> maskSlip;
  std::array<std::vector<SpriteDraw>, wearableMasks> maskSlipCovers;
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
  std::vector<Decoration> decorations;
  std::optional<HiddenToken> token;
  EffectArt effectArt;
  HudArt hudArt;
  // The room has the pulsing GMX gradient behind its tiles.
  bool gradient = false;

  WalkGeometry geometry(const WalkRoomState& state) const;
  glm::vec2 arrivalFrom(const std::filesystem::path& previous) const;
};

WalkRoom loadWalkRoom(const std::filesystem::path& path);

}
