#include "PlayerMovement.hpp"
#include "Angles.hpp"
#include "PlayerCombat.hpp"
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <algorithm>
#include <cmath>

namespace oh {
namespace {

bool mayLeave(const RoomState& state) { return missionDone(state) || state.outsiders; }

f32 sweep(const Player& player, const Ground& ground, f32 distance, bool horizontal) {
  if (distance == 0) return 0;
  const auto& mask = ground.room.playerMask;
  const f32 center = horizontal ? player.position.x : player.position.y;
  const f32 crossCenter = horizontal ? player.position.y : player.position.x;
  const f32 front = center + (horizontal ? mask.right : mask.bottom);
  const f32 back = center + (horizontal ? mask.left : mask.top);
  const f32 crossMin = crossCenter + (horizontal ? mask.top : mask.left);
  const f32 crossMax = crossCenter + (horizontal ? mask.bottom : mask.right);
  const auto area = ground.room.ground();
  distance = std::clamp(distance, (horizontal ? area.left : area.top) - back, (horizontal ? area.right : area.bottom) - front);

  const auto block = [&](const CollisionBox& box) {
    const f32 obstacleCrossMin = horizontal ? box.top : box.left;
    const f32 obstacleCrossMax = horizontal ? box.bottom : box.right;
    if (obstacleCrossMin >= crossMax || obstacleCrossMax <= crossMin) return;
    const f32 near = horizontal ? box.left : box.top;
    const f32 far = horizontal ? box.right : box.bottom;
    if (distance > 0 && front <= near) distance = std::min(distance, near - front);
    if (distance < 0 && back >= far) distance = std::max(distance, far - back);
  };
  const bool doorOpen = carReady(ground.room, ground.state, player.inventory, ground.talks);
  const auto geometry = ground.room.geometry(ground.state);
  const CollisionBox body{horizontal ? back : crossMin, horizontal ? crossMin : back, horizontal ? front : crossMax, horizontal ? crossMax : front};
  const auto translation = horizontal ? glm::vec2(distance, 0) : glm::vec2(0, distance);
  geometry.collisions.along(body, translation, [&](usize obstacle) {
    if (doorOpen && geometry.obstacles[obstacle] == ground.room.car->doorway) return;
    // The edges of an upright box decide exactly, as in GameMaker. A turned shape needs the test of its axes.
    if (const auto* shape = geometry.collisions.turned(obstacle)) {
      distance *= reachBefore(body, horizontal ? glm::vec2(distance, 0) : glm::vec2(0, distance), *shape);
    } else {
      block(geometry.obstacles[obstacle]);
    }
  });
  for (const auto& stairs : blockedStairs(ground.room, ground.state)) block(stairs.trigger);
  // objHorBarrier lets the player enter before the objective is complete.
  if (!mayLeave(ground.state)) {
    for (const auto& barrier : ground.room.exitBarriers) {
      if (barrier.sideways == horizontal && distance * static_cast<f32>(barrier.exit) > 0) block(barrier.bounds);
    }
  }
  return distance;
}

}

bool placeFree(const Player& player, const Ground& ground, glm::vec2 position) {
  const auto& mask = ground.room.playerMask;
  const auto left = position.x + mask.left;
  const auto top = position.y + mask.top;
  const auto right = position.x + mask.right;
  const auto bottom = position.y + mask.bottom;
  const auto area = ground.room.ground();
  if (left < area.left || top < area.top || right > area.right || bottom > area.bottom) return false;
  const auto intersects = [&](const CollisionBox& box) {
    return left < box.right && right > box.left && top < box.bottom && bottom > box.top;
  };
  if (!mayLeave(ground.state) && std::ranges::any_of(ground.room.exitBarriers, [&](const auto& barrier) {
        const auto& box = barrier.bounds;
        const bool leaves = barrier.sideways
            ? (barrier.exit < 0 ? position.x < player.position.x && player.position.x + mask.left >= box.right
                                : position.x > player.position.x && player.position.x + mask.right <= box.left)
            : (barrier.exit < 0 ? position.y < player.position.y && player.position.y + mask.top >= box.bottom
                                : position.y > player.position.y && player.position.y + mask.bottom <= box.top);
        return leaves && intersects(box);
      })) return false;
  const bool doorOpen = carReady(ground.room, ground.state, player.inventory, ground.talks);
  const auto geometry = ground.room.geometry(ground.state);
  return std::ranges::none_of(blockedStairs(ground.room, ground.state), intersects, &Stairway::trigger) &&
         !geometry.collisions.overlapsAny(CollisionBox{left, top, right, bottom}, [&](usize obstacle) {
           return !(doorOpen && geometry.obstacles[obstacle] == ground.room.car->doorway);
         });
}

void moveAxis(Player& player, const Ground& ground, bool horizontal, f32 walkSpeed, glm::vec2 direction) {
  auto& velocity = horizontal ? player.velocity.x : player.velocity.y;
  const auto otherVelocity = horizontal ? player.velocity.y : player.velocity.x;
  auto& coordinate = horizontal ? player.position.x : player.position.y;
  const auto movement = sweep(player, ground, velocity, horizontal);
  if (movement == velocity) {
    coordinate += movement;
    return;
  }

  // scrPlayerMoveKeyboard tries an 8-pixel side offset at a wall or doorway before stopping. The source does it only for a
  // straight step. Here a diagonal one that the wall has stopped across slips around a corner too, which a stick on the
  // touch screen needs, because it is hardly ever straight. But never against the way that he pushes: in a gap narrower
  // than him he would shake between the nudge and the wall.
  const auto pushed = horizontal ? direction.y : direction.x;
  if (otherVelocity == 0) {
    for (const auto side : {-1.0F, 1.0F}) {
      if (side * pushed < 0) continue;
      auto target = player.position;
      if (horizontal) target += glm::vec2(velocity, side * 8);
      else target += glm::vec2(side * 8, velocity);
      const auto nudge = side * walkSpeed;
      if (placeFree(player, ground, target) && sweep(player, ground, nudge, !horizontal) == nudge) {
        auto& crossCoordinate = horizontal ? player.position.y : player.position.x;
        crossCoordinate += nudge;
        return;
      }
    }
  }
  coordinate += movement;
  velocity = 0;
}

void walk(Player& player, const Ground& ground, glm::vec2 direction, f32 speed) {
  constexpr f32 acceleration = 0.5F;
  player.velocity += glm::clamp(direction * speed - player.velocity, -acceleration, acceleration);
  moveAxis(player, ground, true, speed, direction);
  moveAxis(player, ground, false, speed, direction);
}

void pushDoors(const Player& player, const Room& room, RoomState& state) {
  const auto body = touchingShape(player, room, state);
  for (usize index = 0; index < state.doors.size(); ++index) {
    auto& door = state.doors[index];
    const bool quiet = std::abs(door.swingSpeed) < DoorState::quietSpeed;
    door.contactPlayer(room.doors[index], player.position, body);
    if (quiet && std::abs(door.swingSpeed) > DoorState::quietSpeed) state.sounds.push_back(Sound::DoorOpen);
  }
}

// In the source whoever is outside when the barrier closes can never be reached again, and the mission never ends.
// Here the player may go out to him.
void watchExits(const Player& player, const Room& room, RoomState& state) {
  constexpr f32 near = 48;
  state.shutExits.clear();
  state.outsiders = false;
  if (missionDone(state)) return;
  const auto& mask = room.playerMask;
  const CollisionBox body{player.position.x + mask.left, player.position.y + mask.top, player.position.x + mask.right, player.position.y + mask.bottom};
  for (const auto& barrier : room.exitBarriers) {
    if (!barrier.behind(body)) continue;
    state.shutExits.push_back(barrier.bounds);
    if (!room.street || glm::distance(barrier.bounds.center(), player.position) > near) continue;
    state.outsiders = state.outsiders || std::ranges::any_of(state.enemies, [&](const EnemyState& enemy) {
      return enemy.active && !enemy.corpse && room.street->contains(enemy.position);
    });
  }
}

void slideBody(Player& player, const PlayerWorld& world) {
  // objPlayerDead comes to rest with friction 0.1. The camera stops tracking the destroyed player.
  auto& corpse = *player.death;
  if (corpse.speed == 0) return;
  const auto delta = corpse.speed * directionVector(corpse.direction);
  if (placeFree(player, world.ground(), player.position + delta)) {
    player.position += delta;
    corpse.speed = std::max(0.0F, corpse.speed - 0.1F);
  } else {
    corpse.speed = 0;
  }
  if (corpse.speed > 0 || !corpse.shot) return;
  const auto pools = std::uniform_int_distribution<i32>(2, 3)(world.state.random);
  const auto distance = std::uniform_real_distribution<f32>(0, 24)(world.state.random);
  for (i32 index = 0; index < pools; ++index) {
    const glm::vec2 offset{std::uniform_real_distribution<f32>(-2, 2)(world.state.random), std::uniform_real_distribution<f32>(-2, 2)(world.state.random)};
    addBloodPool(world.state.effects, player.position + distance * directionVector(corpse.direction) + offset);
  }
}

bool noticedFrom(const Player& player, const Ground& ground, glm::vec2 watcher, CollisionBox mask, f32 reach) {
  const auto delta = player.position - watcher;
  const auto distance = glm::length(delta);
  if (distance > reach) return false;
  if (distance <= 8) return true;
  // scrLook: only walls and doors are in the way. Everybody sees over the furniture and through a window.
  const auto step = delta / distance * 4.0F;
  const auto samples = static_cast<i32>(std::round((distance - 8) / 4));
  for (i32 index = 0; index < samples; ++index) {
    const auto shape = collisionShape(mask, watcher + step * static_cast<f32>(index));
    const auto geometry = ground.room.geometry(ground.state);
    if (geometry.collisions.overlapsAny(shape, [&](usize obstacle) { return !ground.room.low(geometry.obstacles[obstacle]); })) return false;
    for (usize door = 0; door < ground.state.doors.size(); ++door) {
      if (overlaps(shape, ground.state.doors[door].shape(ground.room.doors[door]))) return false;
    }
  }
  return true;
}

CollisionShape reach(const Player& player, const Room& room) {
  return collisionShape(room.playerMask, player.position + 12.0F * directionVector(player.facing));
}

std::optional<glm::vec2> standNear(const Player& player, const Ground& ground, glm::vec2 place, f32 reach) {
  const auto& grid = ground.room.geometry(ground.state).navigation;
  const auto region = grid.region(player.position);
  const auto stands = [&](glm::vec2 spot) { return placeFree(player, ground, spot) && (region.empty() || grid.inRegion(region, spot)); };
  if (stands(place)) return place;
  for (f32 distance = 2; distance <= reach; distance += 2) {
    for (f32 direction = 0; direction < 360; direction += 15) {
      const auto spot = place + distance * directionVector(direction);
      if (stands(spot)) return spot;
    }
  }
  return std::nullopt;
}

void letGoForScene(Player& player, RoomState& state) {
  if (player.inventory.weapon != WeaponKind::None) letGoOfWeapon(player, state, 1);
  player.inventory = {};
  player.velocity = {0, 0};
  player.attacking = false;
  player.throwsKnife = false;
  player.secondaryHold = 0;
  player.lock.reset();
}

void returnFromScene(Player& player, const Ground& ground, i32 reload, std::optional<glm::vec2> otherwise) {
  player.reload = reload;
  player.velocity = {0, 0};
  player.secondaryHold = 0;
  if (placeFree(player, ground, player.position)) return;
  constexpr f32 wholeHall = 200;
  player.position = standNear(player, ground, player.position, wholeHall).value_or(otherwise.value_or(player.position));
}

}
