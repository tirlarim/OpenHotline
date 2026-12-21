#include "Collision.hpp"
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <utility>

namespace oh {

CollisionShape collisionShape(CollisionBox mask, glm::vec2 position, f32 angle, glm::vec2 scale) {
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

bool turned(const CollisionShape& shape) {
  constexpr f32 rounding = 1e-4F;
  return std::abs(shape.axes[0].x * shape.axes[0].y) > rounding;
}

f32 reachBefore(const CollisionBox& body, glm::vec2 translation, const CollisionShape& obstacle) {
  const auto box = collisionShape(body);
  // The two intervals of every separating axis meet at one time and part at another. The box touches the shape when the
  // last of them meets, if none has parted before.
  f32 enter = -std::numeric_limits<f32>::infinity();
  f32 exit = std::numeric_limits<f32>::infinity();
  const std::array<glm::vec2, 4> axes{glm::vec2(1, 0), glm::vec2(0, 1), obstacle.axes[0], obstacle.axes[1]};
  for (const auto axis : axes) {
    const auto radius = [&](const CollisionShape& shape) {
      return shape.halfSize.x * std::abs(glm::dot(axis, shape.axes[0])) + shape.halfSize.y * std::abs(glm::dot(axis, shape.axes[1]));
    };
    const auto gap = glm::dot(obstacle.center - box.center, axis);
    const auto reach = radius(box) + radius(obstacle);
    const auto speed = glm::dot(translation, axis);
    if (speed == 0) {
      if (std::abs(gap) >= reach) return 1;
      continue;
    }
    auto first = (gap - reach) / speed;
    auto last = (gap + reach) / speed;
    if (first > last) std::swap(first, last);
    enter = std::max(enter, first);
    exit = std::min(exit, last);
  }
  if (enter >= exit || enter >= 1 || exit <= 0 || enter < 0) return 1;
  return enter;
}

}
