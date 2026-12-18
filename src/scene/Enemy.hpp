#pragma once

#include "Collision.hpp"
#include "GmxScene.hpp"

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
enum class WeaponKind : int { None = -1, Club = 2, Pipe = 3, Bat = 4, Knife = 5 };
constexpr std::size_t weaponSlot(WeaponKind weapon) {
  return weapon == WeaponKind::None ? 0 : static_cast<std::size_t>(weapon) - 1;
}

struct PlayerInventory {
  WeaponKind weapon = WeaponKind::None;
  int ammo = 0;
  bool briefcase = false;

  bool unarmed() const { return weapon == WeaponKind::None && !briefcase; }
};

enum class EnemyMode { Idle, Patrol, Standby, Charge, Navigate, Search, Return, SeekWeapon, Flee };

struct EnemySpawn {
  EnemyKind kind;
  glm::vec2 position;
  std::optional<float> direction;
};

struct EnemyArt {
  std::vector<SpriteDraw> frames;
  CollisionBox mask{};
  bool legs = false;
};

struct EnemyAssets {
  std::array<EnemyArt, static_cast<std::size_t>(EnemySprite::Count)> actors;
  std::vector<SpriteDraw> legs;
  std::vector<SpriteDraw> hoboLegs;
  std::vector<SpriteDraw> hoboBash;
  std::vector<SpriteDraw> weapons;
  CollisionBox weaponMask{};
  std::array<CollisionBox, 5> weaponHitMasks{};

  const EnemyArt& art(EnemySprite sprite) const { return actors[static_cast<std::size_t>(sprite)]; }
};

struct EnemyState {
  EnemyKind kind;
  glm::vec2 position;
  glm::vec2 spawn;
  float direction = 0;
  float startDirection = 0;
  float speed = 0;
  float frame = 0;
  WeaponKind weapon = WeaponKind::None;
  int ammo = 0;
  int checkDelay = 0;
  int alertDelay = -1;
  int smokeDelay = 0;
  float recovery = 0;
  int attackReload = 0;
  float scaleY = 1;
  EnemyMode mode = EnemyMode::Idle;
  glm::vec2 pathGoal{0, 0};
  std::vector<glm::vec2> path;
  std::size_t waypoint = 0;
  bool attacking = false;
  bool knockedOut = false;
  bool active = true;
  bool executing = false;
  std::optional<EnemySprite> corpse;

  EnemySprite sprite() const;
  bool alerted() const { return mode == EnemyMode::Charge || mode == EnemyMode::Navigate; }
};

struct WeaponDrop {
  WeaponKind kind;
  glm::vec2 position;
  float direction;
  float speed;
  float angle;
  float spin;
  float scaleY;
  int ammo;
};

struct WalkRoom;
struct WalkRoomState;
struct DoorState;
class MissionScore;

struct EnemyHit {
  WeaponKind weapon;
  glm::vec2 attacker;
};

WeaponDrop spawnWeaponDrop(WeaponKind kind, glm::vec2 position, float direction, float speed,
                           int ammo, std::mt19937& random);
bool combatLineClear(const WalkRoom& room, const WalkRoomState& state, glm::vec2 from, glm::vec2 to);
void playerMelee(const WalkRoom& room, glm::vec2 player, float direction, PlayerInventory inventory,
                 WalkRoomState& state, MissionScore& score);
void finishEnemy(EnemyState& enemy, PlayerInventory inventory, WalkRoomState& state, MissionScore& score);

EnemyState spawnEnemy(const EnemySpawn& spawn, std::mt19937& random);
std::optional<EnemyHit> stepEnemies(const WalkRoom& room, std::optional<glm::vec2> player,
                                  WalkRoomState& state, MissionScore& score, bool lethal = true);

}
