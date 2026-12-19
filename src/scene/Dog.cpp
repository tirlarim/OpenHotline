#include "Angles.hpp"
#include "EnemyRules.hpp"

#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>

// objDogPatrol follows the walls. It is faster than the player and kills with one bite.
namespace openhotline {
namespace {

constexpr f32 walkSpeed = 1;
constexpr f32 chaseSpeed = 5;
// On a path to a player behind furniture, and to one who is out of sight.
constexpr f32 runSpeed = 3;
constexpr f32 trackSpeed = 2;
constexpr i32 checkSteps = 20;

// A dog sees over furniture and through broken windows, but not through glass.
Sight lookOut(const EnemyEnvironment& world, const EnemyState& dog, glm::vec2 target, const WalkRoomState& state) {
  const auto sight = look(world, dog, target);
  if (sight != Sight::ThroughFurniture) return sight;
  const auto delta = target - dog.position;
  const auto distance = glm::length(delta);
  for (f32 covered = 0; covered < distance - 8; covered += 4) {
    const auto shape = enemyShape(world.room, dog, dog.position + delta * (covered / distance));
    for (usize index = 0; index < world.room.glass.size(); ++index) {
      if (!state.brokenGlass[index] && overlaps(shape, world.room.glass[index].bounds)) return Sight::Blocked;
    }
  }
  return sight;
}

// Walks straight on until there is a wall to follow.
void roam(EnemyState& dog) {
  stopPath(dog);
  dog.mode = EnemyMode::Patrol;
  dog.speed = walkSpeed;
  dog.direction = std::round(dog.direction * 0.1F) * 10;
  dog.seeksWall = true;
  dog.rounding = false;
}

void run(const EnemyEnvironment& world, EnemyState& dog, glm::vec2 player, f32 speed) {
  if (!startPath(world, dog, player, EnemyMode::Navigate)) roam(dog);
  else dog.pathSpeed = speed;
}

bool blocked(const EnemyEnvironment& world, const EnemyState& dog, f32 direction, bool behindDoors) {
  const auto shape = enemyShape(world.room, dog, dog.position + 8.0F * directionVector(direction));
  if (!freePosition(world, shape)) return true;
  if (!behindDoors) return false;
  for (usize door = 0; door < world.doors.size(); ++door) {
    if (overlaps(shape, world.doors[door].shape(world.room.doors[door]))) return true;
  }
  return false;
}

// scrFollowWall keeps the wall on the left side and takes closed doors for a part of it.
void followWall(const EnemyEnvironment& world, EnemyState& dog) {
  dog.direction = std::round(dog.direction * 0.1F) * 10;
  const auto straight = [&] { return std::abs(std::remainder(dog.direction, 90.0F)) < 0.01F; };
  if (dog.seeksWall) {
    dog.rounding = false;
    if (!straight()) dog.direction -= 10;
    if (blocked(world, dog, dog.direction, false)) dog.seeksWall = false;
  } else if (blocked(world, dog, dog.direction, true)) {
    dog.direction -= 10;
  } else if (!blocked(world, dog, dog.direction + 90, true)) {
    // The wall has ended, so the dog goes around it. After half a turn in all it leaves the wall and looks for another one.
    dog.direction += 10;
    dog.rounding = true;
    dog.turned += 10;
    if (dog.turned > 180 && straight()) dog.seeksWall = true;
  } else if (straight()) {
    dog.rounding = false;
  } else {
    dog.direction += dog.rounding ? 10 : -10;
  }
  moveEnemy(world, dog, walkSpeed * directionVector(dog.direction));
}

// Rushes at the player and bounces off the walls.
void charge(const EnemyEnvironment& world, EnemyState& dog, glm::vec2 player) {
  const auto delta = player - dog.position;
  const auto distance = glm::length(delta);
  if (distance > 4) {
    auto velocity = dog.speed * directionVector(dog.direction) + delta / distance * 0.5F;
    if (const auto length = glm::length(velocity); length > chaseSpeed) velocity *= chaseSpeed / length;
    const auto free = [&](glm::vec2 move) { return freePosition(world, enemyShape(world.room, dog, dog.position + move)); };
    if (!free({velocity.x, 0})) velocity.x = -velocity.x;
    if (!free({0, velocity.y})) velocity.y = -velocity.y;
    dog.speed = glm::length(velocity);
    if (dog.speed > 0) dog.direction = directionOf(velocity);
    moveEnemy(world, dog, velocity);
  } else {
    dog.speed = 0;
  }
  switch (look(world, dog, player)) {
    case Sight::Clear: break;
    case Sight::ThroughFurniture: run(world, dog, player, runSpeed); break;
    case Sight::Blocked: run(world, dog, player, trackSpeed); break;
  }
}

void chase(const EnemyEnvironment& world, EnemyState& dog, glm::vec2 player) {
  if (dog.checkDelay > 0) {
    --dog.checkDelay;
  } else {
    // GMX counts this delay twice, so its dogs run past a player in plain sight to the end of their path.
    dog.checkDelay = checkSteps;
    const auto sight = look(world, dog, player);
    if (sight == Sight::Clear) {
      startCharge(dog);
      dog.direction = directionOf(player - dog.position);
      dog.speed = dog.pathSpeed;
      return;
    }
    if (sight == Sight::ThroughFurniture) run(world, dog, player, runSpeed);
  }
  if (dog.mode == EnemyMode::Navigate && followPath(world, dog, dog.pathSpeed) != PathProgress::Moving) roam(dog);
}

// objDogBite tears at the dead player. Then the dog goes on with its round.
void eat(const EnemyEnvironment& world, EnemyState& dog) {
  // It waits until the body has come to rest.
  if (dog.recovery > 0) return;
  dog.frame += 0.15F;
  if (dog.frame < static_cast<f32>(world.room.enemyAssets.art(EnemySprite::DogEat).frames.size())) return;
  dog.frame = 0;
  const auto back = -directionVector(dog.direction);
  for (i32 pixel = 0; pixel < 8 && !freePosition(world, enemyShape(world.room, dog, dog.position)); ++pixel) dog.position += back;
  roam(dog);
}

}

void alarmDog(const EnemyEnvironment& world, EnemyState& dog, glm::vec2 player) {
  if (dog.mode != EnemyMode::Charge) run(world, dog, player, runSpeed);
}

bool stepDog(const EnemyEnvironment& house, EnemyState& dog, std::optional<glm::vec2> player, const WalkRoomState& state) {
  const EnemyEnvironment world{house.room, house.geometry, house.doors, false, house.exits};
  if (dog.mode == EnemyMode::Eat) {
    eat(world, dog);
    return false;
  }
  if (!player && dog.mode != EnemyMode::Patrol) roam(dog);

  // A dog that trusts the mask comes only when it hears a shot.
  if (dog.mode == EnemyMode::Patrol && player && !state.tameDogs) {
    if (dog.checkDelay > 0) {
      --dog.checkDelay;
    } else {
      dog.checkDelay = 30;
      // A dog does not hesitate like a man.
      const auto sight = lookOut(world, dog, *player, state);
      if (sight == Sight::Clear) startCharge(dog);
      if (sight == Sight::ThroughFurniture) run(world, dog, *player, runSpeed);
    }
  }
  if (dog.mode == EnemyMode::Charge) charge(world, dog, *player);
  else if (dog.mode == EnemyMode::Navigate) chase(world, dog, *player);
  else followWall(world, dog);
  animate(world.room, dog, dog.mode == EnemyMode::Navigate ? std::max(0.3F, dog.speed * 0.1F) : dog.speed * 0.1F);
  return player && dog.speed > 1 && overlaps(enemyShape(world.room, dog, dog.position), collisionShape(world.room.playerMask, *player));
}

}
