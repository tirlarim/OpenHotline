#include "WalkRoom.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/mat2x2.hpp>
#include <glm/trigonometric.hpp>

#include <algorithm>
#include <array>
#include <cmath>

namespace openhotline {
namespace {

bool overlaps(const DoorDefinition& door, float angle, const CollisionBox& other) {
  // Both GMX door masks are filled rectangles. Test their rotated bounds on all separating axes.
  const auto rotation = glm::radians(angle);
  const auto c = std::cos(rotation);
  const auto s = std::sin(rotation);
  const glm::mat2 axes(c, -s, s, c);

  const glm::vec2 minimum(door.mask.left, door.mask.top);
  const glm::vec2 maximum(door.mask.right, door.mask.bottom);
  const auto center = door.draw.position + axes * ((minimum + maximum) * 0.5F * door.draw.scale);
  const auto halfSize = (maximum - minimum) * 0.5F * glm::abs(door.draw.scale);
  const glm::vec2 otherMin(other.left, other.top);
  const glm::vec2 otherMax(other.right, other.bottom);
  const auto otherHalfSize = (otherMax - otherMin) * 0.5F;
  const auto delta = (otherMin + otherMax) * 0.5F - center;

  const std::array separatingAxes{glm::vec2(1, 0), glm::vec2(0, 1), axes[0], axes[1]};
  for (const auto axis : separatingAxes) {
    const auto doorRadius = halfSize.x * std::abs(glm::dot(axis, axes[0])) +
                            halfSize.y * std::abs(glm::dot(axis, axes[1]));
    const auto otherRadius = glm::dot(otherHalfSize, glm::abs(axis));
    if (std::abs(glm::dot(delta, axis)) >= doorRadius + otherRadius) return false;
  }
  return true;
}

}

void DoorState::step(const DoorDefinition& door, std::span<const CollisionBox> furniture) {
  if (door.solid || swingSpeed == 0) return;

  // objDoorH and objDoorV have the same Step event.
  angle += swingSpeed;
  if (std::ranges::any_of(furniture, [&](const auto& box) { return overlaps(door, angle, box); })) {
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
  else swingSpeed = 0;
}

void DoorState::contactPlayer(const DoorDefinition& door, glm::vec2 position, CollisionBox playerMask) {
  if (door.solid || std::abs(swingSpeed) > 3.5F) return;
  const CollisionBox player{
      position.x + playerMask.left, position.y + playerMask.top,
      position.x + playerMask.right, position.y + playerMask.bottom
  };
  if (!overlaps(door, angle, player)) return;

  // Collision with objPlayer selects a swing direction using the hinge and current door tip.
  const auto hinge = door.draw.position;
  const auto tipOffset = 32 * std::sin(glm::radians(angle));
  if (door.horizontal) {
    const bool behindHinge = position.x < hinge.x && position.y != hinge.y;
    const auto referenceY = behindHinge ? hinge.y : hinge.y - tipOffset;
    swingSpeed = position.y < referenceY ? -7.0F : 7.0F;
  } else {
    const bool behindHinge = position.y < hinge.y && position.x != hinge.x;
    const auto referenceX = behindHinge ? hinge.x : hinge.x + tipOffset;
    swingSpeed = position.x < referenceX ? 8.0F : -8.0F;
  }
}

}
