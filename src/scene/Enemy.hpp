#pragma once

#include "Collision.hpp"
#include "GmxScene.hpp"

#include <types/types.h>

#include <array>
#include <optional>
#include <random>

namespace openhotline {

enum class EnemyKind { Pee, Smoke, Mobile, Stationary, Briefcase, Unarmed, Hobo };
enum class EnemySprite {
  Pee, Smoke, Club, Pipe, Bat, Knife, Briefcase, Unarmed, KnockedOut,
  AttackClub, AttackPipe, AttackBat, AttackKnife,
  SearchClub, SearchPipe, SearchBat, SearchKnife,
  BackBlunt, FrontBlunt, BackCut, BackBashed, BluntKill, FrontSlit, SubwayDead,
  HoboBat, HoboUnarmed, HoboAttack, HoboKnockedOut, HoboBashed, HoboGround, Count
};
enum class WeaponKind : i32 { None = -1, Club = 2, Pipe = 3, Bat = 4, Knife = 5 };
constexpr usize weaponSlot(WeaponKind weapon) {
  return weapon == WeaponKind::None ? 0 : static_cast<usize>(weapon) - 1;
}

struct PlayerInventory {
  WeaponKind weapon = WeaponKind::None;
  i32 ammo = 0;
  bool briefcase = false;

  bool unarmed() const { return weapon == WeaponKind::None && !briefcase; }
};

enum class EnemyMode { Idle, Patrol, Standby, Charge, Navigate, Search, Return, SeekWeapon, Flee };

struct EnemySpawn {
  EnemyKind kind;
  glm::vec2 position;
  std::optional<f32> direction;
};

struct EnemyArt {
  std::vector<SpriteDraw> frames;
  CollisionBox mask{};
  bool legs = false;
};

struct EnemyAssets {
  std::array<EnemyArt, static_cast<usize>(EnemySprite::Count)> actors;
  std::vector<SpriteDraw> legs;
  std::vector<SpriteDraw> hoboLegs;
  std::vector<SpriteDraw> hoboBash;
  std::vector<SpriteDraw> weapons;
  CollisionBox weaponMask{};
  std::array<CollisionBox, 5> weaponHitMasks{};

  const EnemyArt& art(EnemySprite sprite) const { return actors[static_cast<usize>(sprite)]; }
};

struct EnemyState {
  EnemyKind kind;
  glm::vec2 position;
  glm::vec2 spawn;
  f32 direction = 0;
  f32 startDirection = 0;
  f32 speed = 0;
  f32 frame = 0;
  WeaponKind weapon = WeaponKind::None;
  i32 ammo = 0;
  i32 checkDelay = 0;
  i32 alertDelay = -1;
  i32 smokeDelay = 0;
  f32 recovery = 0;
  i32 attackReload = 0;
  f32 scaleY = 1;
  EnemyMode mode = EnemyMode::Idle;
  glm::vec2 pathGoal{0, 0};
  std::vector<glm::vec2> path;
  usize waypoint = 0;
  bool attacking = false;
  bool knockedOut = false;
  bool active = true;
  bool executing = false;
  bool bled = false;
  std::optional<EnemySprite> corpse;

  EnemySprite sprite() const;
  bool alerted() const { return mode == EnemyMode::Charge || mode == EnemyMode::Navigate; }
};

struct WeaponDrop {
  WeaponKind kind;
  glm::vec2 position;
  f32 direction;
  f32 speed;
  f32 angle;
  f32 spin;
  f32 scaleY;
  i32 ammo;
};

struct WalkRoom;
struct WalkRoomState;
struct DoorState;
class MissionScore;

// The number of armed enemies that are after the player.
i32 exposureFactor(const WalkRoomState& state);

struct EnemyHit {
  WeaponKind weapon;
  glm::vec2 attacker;
};

WeaponDrop spawnWeaponDrop(WeaponKind kind, glm::vec2 position, f32 direction, f32 speed,
                           i32 ammo, std::mt19937& random);
bool combatLineClear(const WalkRoom& room, const WalkRoomState& state, glm::vec2 from, glm::vec2 to);
void playerMelee(const WalkRoom& room, glm::vec2 player, f32 direction, PlayerInventory inventory,
                 WalkRoomState& state, MissionScore& score);
void finishEnemy(EnemyState& enemy, PlayerInventory inventory, WalkRoomState& state, MissionScore& score);

EnemyState spawnEnemy(const EnemySpawn& spawn, std::mt19937& random);
std::optional<EnemyHit> stepEnemies(const WalkRoom& room, std::optional<glm::vec2> player,
                                  WalkRoomState& state, MissionScore& score, bool lethal = true);

}
