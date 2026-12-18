#pragma once

#include "Collision.hpp"
#include "GmxScene.hpp"

#include <array>
#include <optional>
#include <random>

namespace openhotline {

enum class EnemyKind { Pee, Smoke, Mobile, Stationary, Briefcase, Unarmed };
enum class EnemySprite { Pee, Smoke, Club, Pipe, Bat, Knife, Briefcase, Unarmed, KnockedOut, Count };
enum class WeaponKind : int { None = -1, Club = 2, Pipe = 3, Bat = 4, Knife = 5 };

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
  std::vector<SpriteDraw> weapons;
  CollisionBox weaponMask{};

  const EnemyArt& art(EnemySprite sprite) const { return actors[static_cast<std::size_t>(sprite)]; }
};

struct EnemyState {
  EnemyKind kind;
  glm::vec2 position;
  glm::vec2 spawn;
  float direction = 0;
  float speed = 0;
  float frame = 0;
  WeaponKind weapon = WeaponKind::None;
  int ammo = 0;
  int checkDelay = 0;
  int alertDelay = -1;
  int smokeDelay = 0;
  float recovery = 0;
  bool alert = false;
  bool knockedOut = false;

  EnemySprite sprite() const;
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
struct DoorState;

EnemyState spawnEnemy(const EnemySpawn& spawn, std::mt19937& random);
void stepEnemies(const WalkRoom& room, glm::vec2 player, std::vector<DoorState>& doors,
                 std::vector<EnemyState>& enemies, std::vector<WeaponDrop>& weapons,
                 std::mt19937& random);

}
