#pragma once
#include <types/types.h>
#include <glm/mat2x2.hpp>
#include <glm/vec2.hpp>

namespace oh {

struct CollisionBox {
  f32 left;
  f32 top;
  f32 right;
  f32 bottom;

  bool upright() const { return bottom - top > right - left; }
  glm::vec2 center() const { return {(left + right) * 0.5F, (top + bottom) * 0.5F}; }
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
// The shape stands at an angle that is no right angle.
bool turned(const CollisionShape& shape);
// How much of the translation an upright box moves before it touches the shape, from 0 to 1. A box that overlaps the shape
// already goes the whole way, so a body that is stuck can leave.
f32 reachBefore(const CollisionBox& body, glm::vec2 translation, const CollisionShape& obstacle);

}
