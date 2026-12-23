#include "EnemyRules.hpp"
#include "Angles.hpp"
#include <glm/geometric.hpp>
#include <algorithm>
#include <array>
#include <cmath>

namespace oh {

f32 randomBetween(std::mt19937& random, f32 minimum, f32 maximum) {
  return std::uniform_real_distribution<f32>(minimum, maximum)(random);
}

i32 randomInt(std::mt19937& random, i32 minimum, i32 maximum) {
  return std::uniform_int_distribution<i32>(minimum, maximum)(random);
}

f32 turnToward(f32 direction, f32 target, f32 amount) {
  const auto delta = std::remainder(target - direction, 360.0F);
  return direction + std::clamp(delta, -amount, amount);
}

CollisionShape enemyShape(const Room& room, const EnemyState& enemy, glm::vec2 position) {
  // objEnemy turns only its picture. Its square mask keeps still, so it fits through every gap of the path grid.
  // The same goes for everybody who idles. A turned mask would reach into the wall in front of him and take his sight.
  const bool idles = !enemy.knockedOut && !enemy.corpse && (enemy.kind == EnemyKind::Pee || enemy.kind == EnemyKind::Smoke ||
                                                            enemy.kind == EnemyKind::Sitting || enemy.kind == EnemyKind::Doorman ||
                                                            enemy.kind == EnemyKind::Drinking || enemy.kind == EnemyKind::Phoning);
  // objHobo turns only its picture too. Only the body that he leaves when he falls turns its mask.
  const bool hobo = enemy.kind == EnemyKind::Hobo && !enemy.knockedOut && !enemy.corpse;
  const bool turns = !idles && !hobo && enemy.kind != EnemyKind::Gunman && enemy.kind != EnemyKind::Guard && enemy.kind != EnemyKind::Sentry &&
                     enemy.kind != EnemyKind::Dog && enemy.kind != EnemyKind::Waiter && enemy.kind != EnemyKind::Brute && enemy.kind != EnemyKind::Officer && enemy.kind != EnemyKind::Chief;
  return collisionShape(room.enemyAssets.art(enemy.sprite()).mask, position, turns ? enemy.direction : 0, {1, enemy.scaleY});
}

namespace {

bool clearOf(const EnemyEnvironment& world, const CollisionShape& shape, bool overFurniture) {
  const auto bounds = enclosingBox(shape);
  const auto& room = world.room;
  const auto area = room.ground();
  if (bounds.left < area.left || bounds.top < area.top || bounds.right > area.right || bounds.bottom > area.bottom) return false;
  const auto& obstacles = world.geometry.obstacles;
  if (world.geometry.collisions.overlapsAny(shape, [&](usize index) {
        const auto& obstacle = obstacles[index];
        // The edges decide a body that only touches an obstacle, not the rounding of the test with the turned shape.
        if (bounds.left >= obstacle.right || bounds.right <= obstacle.left || bounds.top >= obstacle.bottom || bounds.bottom <= obstacle.top) return false;
        return !overFurniture || room.obstructs(obstacle, shape);
      })) return false;
  if (overFurniture) return true;
  const auto crosses = [&](const CollisionBox& fence) { return overlaps(shape, fence); };
  return std::ranges::none_of(world.exits, crosses) && (!world.fences || std::ranges::none_of(room.enemyFences, crosses));
}

}

bool freePosition(const EnemyEnvironment& world, const CollisionShape& shape) {
  return clearOf(world, shape, false);
}

bool clearOfWalls(const EnemyEnvironment& world, const CollisionShape& shape) {
  return clearOf(world, shape, true);
}

namespace {

// Less than a wall with the longest step of a piece, so it cannot jump over one.
constexpr CollisionBox pieceMask{-5, -5, 5, 5};

bool flyingLimb(const Effect& piece) { return piece.sprite == EffectSprite::Limb || piece.sprite == EffectSprite::EmployeePiece; }

bool flyingThing(const Effect& thing) {
  switch (thing.sprite) {
    case EffectSprite::PistolShell:
    case EffectSprite::RifleShell:
    case EffectSprite::Shell:
    case EffectSprite::Magazine:
    case EffectSprite::PoliceHat:
    case EffectSprite::InspectorHat: return true;
    default: return false;
  }
}

}

glm::vec2 pieceStart(const EnemyEnvironment& world, glm::vec2 body, glm::vec2 piece) {
  const auto way = piece - body;
  const auto steps = static_cast<i32>(std::ceil(glm::length(way)));
  auto place = body;
  for (i32 step = 1; step <= steps; ++step) {
    const auto next = body + way * (static_cast<f32>(step) / static_cast<f32>(steps));
    if (!freePosition(world, collisionShape(pieceMask, next))) break;
    place = next;
  }
  return place;
}

void stopPieces(const EnemyEnvironment& world, EffectState& effects) {
  for (auto& piece : effects.stains) {
    if (piece.speed <= 0) continue;
    if (flyingThing(piece)) {
      if (clearOfWalls(world, collisionShape(CollisionBox{-1, -1, 1, 1}, piece.position))) continue;
      piece.position = piece.previous;
      piece.speed = 0;
      continue;
    }
    const auto free = [&](glm::vec2 place) { return freePosition(world, collisionShape(pieceMask, place)); };
    if (!flyingLimb(piece) || free(piece.position)) continue;
    // objBodyPart bounces off and loses half of its speed.
    const auto step = piece.position - piece.previous;
    auto back = step;
    const bool sideways = !free(piece.previous + glm::vec2(step.x, 0));
    const bool upright = !free(piece.previous + glm::vec2(0, step.y));
    if (sideways || !upright) back.x = -step.x;
    if (upright || !sideways) back.y = -step.y;
    piece.position = piece.previous;
    piece.direction = directionOf(back);
    piece.speed *= 0.5F;
  }
}

bool clearSight(const EnemyEnvironment& world, const EnemyState& enemy, glm::vec2 target,
                f32 precision) {
  const auto& room = world.room;
  const auto& doors = world.doors;
  const auto delta = target - enemy.position;
  const auto distance = glm::length(delta);
  if (distance <= precision) return true;
  const auto step = delta / distance * precision;
  const auto samples = static_cast<i32>(std::round(distance / precision));
  // A man who leans on a wall touches it with his mask in every direction. He still sees past it.
  const bool leans = !clearOfWalls(world, enemyShape(room, enemy, enemy.position));
  for (i32 index = 1; index <= samples; ++index) {
    const auto place = enemy.position + step * static_cast<f32>(index);
    const auto shape = leans ? collisionShape(room.enemyAssets.weaponMask, place) : enemyShape(room, enemy, place);
    if (!clearOfWalls(world, shape)) return false;
    for (usize door = 0; door < doors.size(); ++door) {
      if (overlaps(shape, doors[door].shape(room.doors[door]))) return false;
    }
  }
  return true;
}

Sight look(const EnemyEnvironment& world, const EnemyState& enemy, glm::vec2 target) {
  const auto& room = world.room;
  const auto& doors = world.doors;
  const auto delta = target - enemy.position;
  const auto distance = glm::length(delta);
  if (distance <= 8) return Sight::Clear;
  const auto step = delta / distance * 4.0F;
  const auto samples = static_cast<i32>(std::round((distance - 8) / 4));
  auto result = Sight::Clear;
  for (i32 index = 0; index < samples; ++index) {
    const auto shape = enemyShape(room, enemy, enemy.position + step * static_cast<f32>(index));
    // scrLook looks over furniture and through windows, and reports them as a see-through obstruction.
    const auto bounds = enclosingBox(shape);
    bool blocked = false;
    world.geometry.collisions.overlapping(shape, [&](usize index) {
      const auto& obstacle = world.geometry.obstacles[index];
      if (bounds.left >= obstacle.right || bounds.right <= obstacle.left || bounds.top >= obstacle.bottom || bounds.bottom <= obstacle.top) return true;
      blocked = !std::ranges::contains(room.furniture, obstacle) && !std::ranges::contains(room.glass, obstacle, &GlassPanel::bounds);
      if (!blocked) result = Sight::ThroughFurniture;
      return !blocked;
    });
    if (blocked) return Sight::Blocked;
    for (usize door = 0; door < doors.size(); ++door) {
      if (overlaps(shape, doors[door].shape(room.doors[door]))) return Sight::Blocked;
    }
  }
  return result;
}

bool moveEnemy(const EnemyEnvironment& world, EnemyState& enemy, glm::vec2 delta) {
  const auto& room = world.room;
  const auto before = enemy.position;
  const auto target = before + delta;
  if (freePosition(world, enemyShape(room, enemy, target))) {
    enemy.position = target;
    return enemy.position != before;
  }
  const auto tryMove = [&](glm::vec2 move) {
    const auto position = enemy.position + move;
    if (freePosition(world, enemyShape(room, enemy, position))) enemy.position = position;
  };
  tryMove({delta.x, 0});
  tryMove({0, delta.y});
  return enemy.position != before;
}

// objEnemyMelee and the path of a gunman do the same in the source.
bool leaveWall(const EnemyEnvironment& world, EnemyState& enemy, f32 way, i32 limit) {
  const auto fits = [&](glm::vec2 position) { return freePosition(world, enemyShape(world.room, enemy, position)); };
  if (fits(enemy.position)) return true;
  for (i32 pixel = 1; pixel <= limit; ++pixel) {
    for (const f32 turn : {0.0F, 45.0F, -45.0F, 90.0F, -90.0F, 135.0F, -135.0F, 180.0F}) {
      const auto position = enemy.position + static_cast<f32>(pixel) * directionVector(way + turn);
      if (!fits(position)) continue;
      enemy.position = position;
      return true;
    }
  }
  return false;
}

void animate(const Room& room, EnemyState& enemy, f32 increment) {
  const auto frames = static_cast<f32>(room.enemyAssets.art(enemy.sprite()).frames.size());
  enemy.frame = std::fmod(enemy.frame + increment, frames);
}

void stopPath(EnemyState& enemy) {
  enemy.path.clear();
  enemy.waypoint = 0;
}

bool startPath(const EnemyEnvironment& world, EnemyState& enemy, glm::vec2 target, EnemyMode mode) {
  enemy.path = world.geometry.navigation.path(enemy.position, target);
  enemy.pathGoal = target;
  enemy.waypoint = 0;
  enemy.mode = mode;
  enemy.checkDelay = 20;
  enemy.speed = 2;
  return !enemy.path.empty();
}

PathProgress followPath(const EnemyEnvironment& world, EnemyState& enemy, f32 speed) {
  while (enemy.waypoint < enemy.path.size() && glm::distance(enemy.position, enemy.path[enemy.waypoint]) < 0.05F) {
    // A passage can be exactly as wide as his body. Then the rest of the way to the point would hold him back.
    const auto point = enemy.path[enemy.waypoint++];
    if (freePosition(world, enemyShape(world.room, enemy, point))) enemy.position = point;
  }
  if (enemy.waypoint == enemy.path.size()) {
    stopPath(enemy);
    enemy.speed = 0;
    return PathProgress::Arrived;
  }
  const auto delta = enemy.path[enemy.waypoint] - enemy.position;
  const auto distance = glm::length(delta);
  const auto previousDirection = enemy.direction;
  enemy.direction = directionOf(delta);
  enemy.speed = speed;
  const auto movement = delta / distance * std::min(speed, distance);
  const auto before = enemy.position;
  moveEnemy(world, enemy, movement);
  if (glm::dot(enemy.position - before, delta) / distance > 0.25F * glm::length(movement)) return PathProgress::Moving;
  // A body that turns can touch the furniture beside it. Then he walked on the spot, or slid to and fro by a hair. In the
  // source nothing stops anybody on a path, and the grid has already kept the path away from everything solid.
  constexpr CollisionBox middle{-1, -1, 1, 1};
  if (freePosition(world, collisionShape(middle, before + movement))) {
    enemy.position = before + movement;
    return PathProgress::Moving;
  }
  if (enemy.position != before) return PathProgress::Moving;
  // A diagonal body rotation can be wider than the grid margin at a door jamb.
  // Try a cardinal correction with its matching body orientation before replanning.
  for (const auto axis : {glm::vec2(movement.x, 0), glm::vec2(0, movement.y)}) {
    if (glm::length(axis) < 0.001F) continue;
    enemy.direction = directionOf(axis);
    if (moveEnemy(world, enemy, axis)) return PathProgress::Moving;
  }
  enemy.direction = previousDirection;
  return PathProgress::Blocked;
}

void startSearch(EnemyState& enemy) {
  stopPath(enemy);
  enemy.mode = EnemyMode::Search;
  enemy.speed = 0;
  enemy.frame = 0;
  enemy.attacking = false;
  enemy.alertDelay = -1;
  enemy.checkDelay = 20;
}

void resumePost(const EnemyEnvironment& world, EnemyState& enemy) {
  stopPath(enemy);
  enemy.alertDelay = -1;
  enemy.attacking = false;
  enemy.frame = 0;
  if (enemy.kind == EnemyKind::Stationary || enemy.kind == EnemyKind::Hobo) {
    if (glm::distance(enemy.position, enemy.spawn) > 4 &&
        startPath(world, enemy, enemy.spawn, EnemyMode::Return)) return;
    enemy.mode = EnemyMode::Standby;
    enemy.speed = 0;
    enemy.direction = enemy.startDirection;
  } else if (enemy.kind != EnemyKind::Sentry || glm::distance(enemy.position, enemy.spawn) <= 4 ||
             !startPath(world, enemy, enemy.spawn, EnemyMode::Return)) {
    enemy.mode = EnemyMode::Patrol;
    // A gunman stands still until he turns again, and a sentry until he sees somebody.
    enemy.speed = enemy.kind == EnemyKind::Gunman || enemy.kind == EnemyKind::Sentry ? 0.0F : 1.0F;
  }
}

void startCharge(EnemyState& enemy) {
  stopPath(enemy);
  if (enemy.mode == EnemyMode::Search) enemy.frame = 0;
  enemy.mode = EnemyMode::Charge;
  enemy.alertDelay = -1;
}

void navigate(const EnemyEnvironment& world, EnemyState& enemy, glm::vec2 player) {
  if (enemy.checkDelay == 0) {
    enemy.checkDelay = 20;
    if (look(world, enemy, player) == Sight::Clear) {
      startCharge(enemy);
      enemy.speed = 2;
      enemy.direction = directionOf(player - enemy.position);
    } else if (glm::distance(enemy.pathGoal, player) > NavigationGrid::cellSize) {
      if (!startPath(world, enemy, player, EnemyMode::Navigate)) startSearch(enemy);
    }
  }
  if (enemy.mode == EnemyMode::Navigate) {
    const auto progress = followPath(world, enemy);
    if (progress == PathProgress::Arrived) {
      if (look(world, enemy, player) == Sight::Clear) startCharge(enemy);
      else startSearch(enemy);
    }
    if (progress == PathProgress::Blocked) {
      // Somebody who gets no further still looks around.
      const auto check = enemy.checkDelay;
      if (startPath(world, enemy, player, EnemyMode::Navigate)) enemy.checkDelay = check;
      else startSearch(enemy);
    }
  }
}

glm::vec2 turnBack(glm::vec2 velocity, const std::function<bool(glm::vec2)>& blocked) {
  // He turns back only if there is room behind him. The source also turns him between two walls that almost touch him. He
  // turned up to 30 times in a second there and shook. Now he goes along such walls until he is out.
  const auto roomy = [&](glm::vec2 way) {
    constexpr std::array steps{1.0F, 2.5F, 4.0F};
    return std::ranges::none_of(steps, [&](f32 count) { return blocked(way * count); });
  };
  const auto onAxis = [&](glm::vec2 axis, f32 amount) {
    const auto ahead = amount < 0 ? -axis : axis;
    const bool back = roomy(-ahead);
    if (!blocked(axis * amount) && (back || roomy(ahead))) return amount;
    return back ? -amount : 0.0F;
  };
  const glm::vec2 turned{onAxis({1, 0}, velocity.x), onAxis({0, 1}, velocity.y)};
  return turned == glm::vec2(0) ? turned : glm::normalize(turned);
}

void patrol(const EnemyEnvironment& world, EnemyState& enemy) {
  enemy.speed = 1;
  enemy.direction = std::round(enemy.direction * 0.1F) * 10;
  // Somebody who has got between two walls would turn around himself there. A guard finds the way back to his round.
  const auto closed = [&](f32 direction) {
    return !freePosition(world, enemyShape(world.room, enemy, enemy.position + 8.0F * directionVector(direction)));
  };
  if (enemy.kind == EnemyKind::Guard && closed(0) && closed(90) && closed(180) && closed(270) &&
      glm::distance(enemy.position, enemy.spawn) > 16 && startPath(world, enemy, enemy.spawn, EnemyMode::Return)) return;
  const auto ahead = enemy.position + 8.0F * directionVector(enemy.direction);
  if (!freePosition(world, enemyShape(world.room, enemy, ahead)) ||
      std::abs(std::remainder(enemy.direction, 90.0F)) > 0.01F) enemy.direction += 10;
  moveEnemy(world, enemy, directionVector(enemy.direction));
}

bool isIdle(const EnemyState& enemy) {
  return enemy.kind == EnemyKind::Pee || enemy.kind == EnemyKind::Smoke || enemy.kind == EnemyKind::Sitting ||
         enemy.kind == EnemyKind::Doorman || enemy.kind == EnemyKind::Drinking || enemy.kind == EnemyKind::Phoning;
}

bool isWaiter(const EnemyState& enemy) {
  return enemy.kind == EnemyKind::Waiter;
}

bool armed(const EnemyState& enemy) {
  return isIdle(enemy) || enemy.kind == EnemyKind::Brute || enemy.weapon != WeaponKind::None;
}

bool combatTarget(const EnemyState& enemy) {
  return enemy.active && !enemy.corpse && !enemy.knockedOut &&
         enemy.kind != EnemyKind::Briefcase && enemy.kind != EnemyKind::Hobo && enemy.kind != EnemyKind::Ambusher &&
         !isWaiter(enemy) && !isGuest(enemy.kind);
}

bool lockTarget(const EnemyState& enemy) {
  return combatTarget(enemy) || ((enemy.kind == EnemyKind::Ambusher || isWaiter(enemy)) && enemy.active && !enemy.corpse);
}

// An armed victim hunts the player too until he falls.
bool hunts(const EnemyState& enemy) {
  return combatTarget(enemy) && (armed(enemy) || enemy.kind == EnemyKind::Dog) && enemy.alerted();
}

bool playerSeen(const RoomState& state) {
  return std::ranges::any_of(state.enemies, [](const EnemyState& enemy) { return hunts(enemy) && enemy.mode == EnemyMode::Charge; });
}

i32 exposureFactor(const RoomState& state) {
  // In the project of version 1.1, objSurfacer sets global.factor to 1 in every step, and then every alert armed enemy and
  // every alert dog adds 1. objEnemyFat, objInspector and objChief only read it. scrGetFactor of the GMX forgets the 1 and
  // the dogs, but the par scores are still those of version 1.1.
  return 1 + static_cast<i32>(std::ranges::count_if(state.enemies, [](const EnemyState& enemy) {
    return hunts(enemy) && enemy.kind != EnemyKind::Brute && enemy.kind != EnemyKind::Chief;
  }));
}

WeaponKind randomPoliceGun(std::mt19937& random) {
  return randomInt(random, 0, 1) == 0 ? WeaponKind::Rifle : WeaponKind::Shotgun;
}

WeaponKind randomGun(std::mt19937& random) {
  constexpr std::array guns{WeaponKind::Rifle, WeaponKind::Shotgun, WeaponKind::DoubleBarrel};
  return guns[static_cast<usize>(randomInt(random, 0, 2))];
}

bool lineClear(const EnemyEnvironment& world, glm::vec2 from, glm::vec2 to) {
  const auto& room = world.room;
  const auto& doors = world.doors;
  const auto delta = to - from;
  const i32 steps = std::max(1, static_cast<i32>(std::ceil(glm::length(delta) / 4)));
  for (i32 index = 0; index <= steps; ++index) {
    const f32 progress = static_cast<f32>(index) / static_cast<f32>(steps);
    const auto shape = collisionShape(room.enemyAssets.weaponMask, from + delta * progress);
    if (!clearOfWalls(world, shape)) return false;
    for (usize door = 0; door < doors.size(); ++door) {
      if (overlaps(shape, doors[door].shape(room.doors[door]))) return false;
    }
  }
  return true;
}

bool combatLineClear(const Room& room, const RoomState& state, glm::vec2 from, glm::vec2 to) {
  return lineClear({room, room.geometry(state), state.doors}, from, to);
}

}
