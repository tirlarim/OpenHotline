#pragma once

#include "Enemy.hpp"
#include "Sound.hpp"

#include <types/types.h>

namespace openhotline {

// How one gun fires, from scrPlayerShoot and scrEnemyShoot.
struct Gun {
  i32 pellets;
  // Pellets leave up to this many degrees to each side of the aim.
  f32 spread;
  f32 slowest;
  f32 fastest;
  i32 reload;
  f32 light;
  f32 shake;
  Sound sound;
  // The distances from the player to the muzzle and to the place where the shell flies out.
  f32 muzzle = 16;
  f32 ejector = 5;
  // The frames of the shot in each step with a human shield.
  f32 frameSpeed = 0.5F;
};

// The gun of the player. Other weapons have none.
const Gun* playerGun(WeaponKind weapon);
// The same gun in the hands of an enemy.
const Gun* enemyGun(WeaponKind weapon);

// Fires a gun of the player. A wall right in front of the muzzle takes the whole load.
// Behind a human shield the gun is closer to the middle and kicks less.
void fireGun(const WalkRoom& room, WeaponKind weapon, glm::vec2 player, f32 direction, f32 side, WalkRoomState& state,
             bool shielded = false);
// Fires a gun of an enemy and uses one of his shots.
void fireEnemyGun(const WalkRoom& room, EnemyState& enemy, f32 aim, WalkRoomState& state);
// Fires the rifle of an ambusher, which never runs out.
void fireAmbusherGun(const EnemyState& enemy, WalkRoomState& state);
// Walls stop bullets. Furniture, windows and thin walls let them through.
bool stopsBullet(const WalkRoom& room, const WalkRoomState& state, const CollisionShape& shape);
// Bullets and thrown weapons go through a window and break it. Its frame still stops everybody.
// Returns whether a panel broke.
bool breakGlass(const WalkRoom& room, WalkRoomState& state, const CollisionShape& shape, glm::vec2 along);
// Shots of the player and thrown weapons burst the aquarium. They fly on over its frame.
void burstAquarium(const WalkRoom& room, WalkRoomState& state, const CollisionShape& shape);

}
