#include "WalkRoom.hpp"

#include <glm/trigonometric.hpp>

#include <algorithm>
#include <cmath>

namespace openhotline {
namespace {

f32 swingDirection(const DoorDefinition& door, f32 angle, glm::vec2 position) {
  const auto hinge = door.draw.position;
  const auto tipOffset = 32 * std::sin(glm::radians(angle));
  if (door.horizontal) {
    const bool behindHinge = (door.mirrored ? position.x > hinge.x : position.x < hinge.x) && position.y != hinge.y;
    // GMX looks for the end of a mirrored door on the wrong side of its hinge when the player touches it.
    const auto referenceY = behindHinge ? hinge.y : door.mirrored ? hinge.y + tipOffset : hinge.y - tipOffset;
    return (position.y < referenceY) == door.mirrored ? 1.0F : -1.0F;
  }
  const bool behindHinge = (door.mirrored ? position.y > hinge.y : position.y < hinge.y) && position.x != hinge.x;
  const auto referenceX = behindHinge ? hinge.x : door.mirrored ? hinge.x - tipOffset : hinge.x + tipOffset;
  return (position.x < referenceX) == door.mirrored ? -1.0F : 1.0F;
}

}

CollisionShape DoorState::shape(const DoorDefinition& door) const {
  // Far away from everything, so nobody can touch it.
  if (destroyed) return collisionShape({0, 0, 0, 0}, glm::vec2(-1e6F));
  return collisionShape(door.mask, door.draw.position, angle, door.draw.scale);
}

void DoorState::step(const DoorDefinition& door, std::span<const CollisionBox> furniture) {
  if (destroyed || locked(door) || swingSpeed == 0) return;

  // objDoorH and objDoorV have the same Step event.
  angle += swingSpeed;
  const auto rotated = shape(door);
  if (std::ranges::any_of(furniture, [&](const auto& box) { return overlaps(rotated, box); })) {
    angle -= swingSpeed;
    swingSpeed *= -0.5F;
  }
  if (angle < -135) {
    angle = -135;
    swingSpeed = std::abs(swingSpeed);
  }
  if (angle > 135) {
    angle = 135;
    swingSpeed = -std::abs(swingSpeed);
  }
  if (std::abs(swingSpeed) < 3.5F && angle > -6 && angle < 6) {
    angle = 0;
    swingSpeed = 0;
    return;
  }
  if (swingSpeed > 0.25F) swingSpeed -= 0.25F;
  else if (swingSpeed < 0) swingSpeed += 0.25F;
  else {
    swinger = Swinger::None;
    swingSpeed = 0;
  }
}

void DoorState::push(const DoorDefinition& door, f32 direction, f32 strength) {
  if (locked(door) || std::abs(swingSpeed) >= 8) return;
  const auto radians = glm::radians(direction);
  swingSpeed = std::clamp(swingSpeed + strength * (door.mirrored ? -1.0F : 1.0F) * (door.horizontal ? std::sin(radians) : std::cos(radians)), -8.0F, 8.0F);
  if (std::abs(swingSpeed) > 3.5F) swinger = Swinger::Player;
}

void DoorState::contactPlayer(const DoorDefinition& door, glm::vec2 position, CollisionBox playerMask) {
  if (locked(door) || !overlaps(shape(door), collisionShape(playerMask, position))) return;
  swinger = Swinger::Player;
  if (std::abs(swingSpeed) > 3.5F) return;

  // Collision with objPlayer selects a swing direction using the hinge and current door tip.
  swingSpeed = swingDirection(door, angle, position) * (door.horizontal && !door.mirrored ? 7.0F : 8.0F);
}

DoorState::EnemyContact DoorState::contactEnemy(const DoorDefinition& door, glm::vec2 position,
                                              const CollisionShape& enemy, bool sturdy) {
  if (locked(door) || !overlaps(shape(door), enemy)) return EnemyContact::None;
  if (std::abs(swingSpeed) > 3.5F && !sturdy) {
    return swinger == Swinger::Enemy ? EnemyContact::None : EnemyContact::KnockedOut;
  }
  swinger = Swinger::Enemy;
  swingSpeed = 8 * swingDirection(door, angle, position);
  return EnemyContact::Opened;
}

}
