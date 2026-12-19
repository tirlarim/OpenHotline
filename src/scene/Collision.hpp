#pragma once

#include <types/types.h>

#include <glm/mat2x2.hpp>
#include <glm/vec2.hpp>

namespace openhotline {

struct CollisionBox {
  f32 left;
  f32 top;
  f32 right;
  f32 bottom;

  bool upright() const { return bottom - top > right - left; }
  bool operator==(const CollisionBox&) const = default;
};

struct CollisionShape {
  glm::vec2 center;
  glm::vec2 halfSize;
  glm::mat2 axes;
};

CollisionShape collisionShape(CollisionBox mask, glm::vec2 position = {0, 0},
                              f32 angle = 0, glm::vec2 scale = {1, 1});
CollisionBox enclosingBox(const CollisionShape& shape);
bool overlaps(const CollisionShape& first, const CollisionShape& second);
bool overlaps(const CollisionShape& shape, CollisionBox box);

}
