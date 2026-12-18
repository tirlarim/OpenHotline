#include "Collision.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>

#include <array>
#include <cmath>

namespace openhotline {

CollisionShape collisionShape(CollisionBox mask, glm::vec2 position, float angle, glm::vec2 scale) {
  const auto rotation = glm::radians(angle);
  const auto c = std::cos(rotation);
  const auto s = std::sin(rotation);
  const glm::mat2 axes(c, -s, s, c);
  const glm::vec2 minimum(mask.left, mask.top);
  const glm::vec2 maximum(mask.right, mask.bottom);
  return {position + axes * ((minimum + maximum) * 0.5F * scale),
          (maximum - minimum) * 0.5F * glm::abs(scale), axes};
}

CollisionBox enclosingBox(const CollisionShape& shape) {
  const auto half = glm::abs(shape.axes[0]) * shape.halfSize.x + glm::abs(shape.axes[1]) * shape.halfSize.y;
  const auto minimum = shape.center - half;
  const auto maximum = shape.center + half;
  return {minimum.x, minimum.y, maximum.x, maximum.y};
}

bool overlaps(const CollisionShape& first, const CollisionShape& second) {
  const auto delta = second.center - first.center;
  const std::array axes{first.axes[0], first.axes[1], second.axes[0], second.axes[1]};
  const auto radius = [](const CollisionShape& shape, glm::vec2 axis) {
    return shape.halfSize.x * std::abs(glm::dot(axis, shape.axes[0])) +
           shape.halfSize.y * std::abs(glm::dot(axis, shape.axes[1]));
  };
  for (const auto axis : axes) {
    if (std::abs(glm::dot(delta, axis)) >= radius(first, axis) + radius(second, axis)) return false;
  }
  return true;
}

bool overlaps(const CollisionShape& shape, CollisionBox box) {
  return overlaps(shape, collisionShape(box));
}

}
