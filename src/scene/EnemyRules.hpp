#pragma once

// What all enemies share: sight, movement and the search for the player. Only the enemy rules include this.

#include "Enemy.hpp"
#include "Room.hpp"
#include <types/types.h>
#include <functional>
#include <random>
#include <span>
#include <vector>

namespace oh {

struct EnemyEnvironment {
  const Room& room;
  RoomGeometry geometry;
  const std::vector<DoorState>& doors;
  // Dogs run over the stairs, because they always come back.
  bool fences = true;
  std::span<const CollisionBox> exits = {};
  // Somebody who stands does not look further than this. A mask makes it shorter.
  f32 sight = 220;
};

f32 randomBetween(std::mt19937& random, f32 minimum, f32 maximum);
i32 randomInt(std::mt19937& random, i32 minimum, i32 maximum);
f32 turnToward(f32 direction, f32 target, f32 amount);

CollisionShape enemyShape(const Room& room, const EnemyState& enemy, glm::vec2 position);
bool freePosition(const EnemyEnvironment& world, const CollisionShape& shape);
// Like freePosition, but over the furniture. GMX looks only for objSolid on the way of shots, throws and glances, and here
// cars are in the way too.
bool clearOfWalls(const EnemyEnvironment& world, const CollisionShape& shape);
// A piece of a body, a shell or a hat stops at a wall. A piece falls where nothing is between it and the body.
void stopPieces(const EnemyEnvironment& world, EffectState& effects);
glm::vec2 pieceStart(const EnemyEnvironment& world, glm::vec2 body, glm::vec2 piece);
bool clearSight(const EnemyEnvironment& world, const EnemyState& enemy, glm::vec2 target, f32 precision);

enum class Sight { Clear, Blocked, ThroughFurniture };
Sight look(const EnemyEnvironment& world, const EnemyState& enemy, glm::vec2 target);

bool moveEnemy(const EnemyEnvironment& world, EnemyState& enemy, glm::vec2 delta);
// A body that turns beside a wall or a pool can reach into it, and then every way is blocked. This moves it out by up to
// limit pixels, first along way and then ever further aside. Returns false if he is still stuck.
bool leaveWall(const EnemyEnvironment& world, EnemyState& enemy, f32 way, i32 limit);
inline bool leaveWall(const EnemyEnvironment& world, EnemyState& enemy) { return leaveWall(world, enemy, enemy.direction, 6); }
void animate(const Room& room, EnemyState& enemy, f32 increment);

void stopPath(EnemyState& enemy);
bool startPath(const EnemyEnvironment& world, EnemyState& enemy, glm::vec2 target, EnemyMode mode);
enum class PathProgress { Moving, Arrived, Blocked };
PathProgress followPath(const EnemyEnvironment& world, EnemyState& enemy, f32 speed = 2);

void startSearch(EnemyState& enemy);
void startCharge(EnemyState& enemy);
// Goes back to whatever the enemy did before he noticed the player.
void resumePost(const EnemyEnvironment& world, EnemyState& enemy);
// One step of the way to a player who is out of sight.
void navigate(const EnemyEnvironment& world, EnemyState& enemy, glm::vec2 player);
// One step of an enemy with a gun.
void stepGunman(const EnemyEnvironment& world, EnemyState& enemy, std::optional<glm::vec2> player, RoomState& state);
// One step of an enemy who hides behind a barricade.
void stepAmbusher(const EnemyEnvironment& world, EnemyState& enemy, std::optional<glm::vec2> player, RoomState& state);
// An idle guard takes his rifle and comes.
void drawGun(EnemyState& enemy);
// One step of the people in the hotel.
void stepDoorman(const EnemyEnvironment& world, EnemyState& enemy, std::optional<glm::vec2> player);
void stepGuest(const EnemyEnvironment& world, EnemyState& guest, std::optional<glm::vec2> player);
void stepWaiter(const EnemyEnvironment& world, EnemyState& waiter, std::optional<glm::vec2> player, RoomState& state);
// One step of the chief of the police after his speech.
void stepChief(const EnemyEnvironment& world, EnemyState& chief, std::optional<glm::vec2> player, RoomState& state, MissionScore& score);
// He does something else until he notices the player.
bool isIdle(const EnemyState& enemy);
bool isWaiter(const EnemyState& enemy);
// He has a weapon, or will have one as soon as he notices the player.
bool armed(const EnemyState& enemy);
// No wall and no door is between these places.
bool lineClear(const EnemyEnvironment& world, glm::vec2 from, glm::vec2 to);
WeaponKind randomGun(std::mt19937& random);
WeaponKind randomPoliceGun(std::mt19937& random);
// Throws an enemy to the floor. He gets up again.
void stunEnemy(EnemyState& enemy, f32 direction, f32 speed, std::mt19937& random);
// One step of everything that somebody has thrown or dropped.
void stepWeapons(const EnemyEnvironment& world, RoomState& state, MissionScore& score);
// A brute loses blood from his wounds and staggers. Returns false while he does not move.
bool bleed(EnemyState& brute, RoomState& state, MissionScore& score);
// The picture of his body.
i32 bruteFrame(const EnemyState& brute, std::mt19937& random);
// Replaces a common death by a rare one now and then.
EnemySprite rareDeath(EnemySprite sprite, std::mt19937& random);
// One step of a body that still moves. Returns false for one that lies still.
bool stepDying(const EnemyEnvironment& world, EnemyState& enemy, RoomState& state);
// Walks along the walls.
void patrol(const EnemyEnvironment& world, EnemyState& enemy);
// Where somebody who walks about goes when something is in his way. Zero if he has no room at all.
glm::vec2 turnBack(glm::vec2 velocity, const std::function<bool(glm::vec2)>& blocked);
// One step of a dog. Returns true when it bites the player.
bool stepDog(const EnemyEnvironment& world, EnemyState& dog, std::optional<glm::vec2> player, const RoomState& state);
// The dog has heard or seen something and runs to the player.
void alarmDog(const EnemyEnvironment& world, EnemyState& dog, glm::vec2 player);

}
