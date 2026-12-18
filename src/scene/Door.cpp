#include "WalkRoom.hpp"

#include <glm/trigonometric.hpp>

#include <algorithm>
#include <cmath>

namespace openhotline {
namespace {

float swingDirection(const DoorDefinition& door, float angle, glm::vec2 position) {
  const auto hinge = door.draw.position;
  const auto tipOffset = 32 * std::sin(glm::radians(angle));
  if (door.horizontal) {
    const bool behindHinge = position.x < hinge.x && position.y != hinge.y;
    const auto referenceY = behindHinge ? hinge.y : hinge.y - tipOffset;
    return position.y < referenceY ? -1.0F : 1.0F;
  }
  const bool behindHinge = position.y < hinge.y && position.x != hinge.x;
  const auto referenceX = behindHinge ? hinge.x : hinge.x + tipOffset;
  return position.x < referenceX ? 1.0F : -1.0F;
}

}

CollisionShape DoorState::shape(const DoorDefinition& door) const {
  return collisionShape(door.mask, door.draw.position, angle, door.draw.scale);
}

void DoorState::step(const DoorDefinition& door, std::span<const CollisionBox> furniture) {
  if (door.solid || swingSpeed == 0) return;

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

void DoorState::contactPlayer(const DoorDefinition& door, glm::vec2 position, CollisionBox playerMask) {
  if (door.solid || !overlaps(shape(door), collisionShape(playerMask, position))) return;
  swinger = Swinger::Player;
  if (std::abs(swingSpeed) > 3.5F) return;

  // Collision with objPlayer selects a swing direction using the hinge and current door tip.
  swingSpeed = swingDirection(door, angle, position) * (door.horizontal ? 7.0F : 8.0F);
}

DoorState::EnemyContact DoorState::contactEnemy(const DoorDefinition& door, glm::vec2 position,
                                              const CollisionShape& enemy) {
  if (door.solid || !overlaps(shape(door), enemy)) return EnemyContact::None;
  if (std::abs(swingSpeed) > 3.5F) {
    return swinger == Swinger::Enemy ? EnemyContact::None : EnemyContact::KnockedOut;
  }
  swinger = Swinger::Enemy;
  swingSpeed = 8 * swingDirection(door, angle, position);
  return EnemyContact::Opened;
}

}
