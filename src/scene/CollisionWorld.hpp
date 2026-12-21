#pragma once
#include "Collision.hpp"
#include <types/types.h>
#include <glm/vec2.hpp>
#include <concepts>
#include <functional>
#include <memory>
#include <span>

namespace oh {

// The obstacles of one geometry of a room as static bodies of a Box2D world. The world only answers queries and never
// steps. Copies share it, because the obstacles of a geometry never change.
class CollisionWorld {
public:
  CollisionWorld() = default;
  explicit CollisionWorld(std::span<const CollisionBox> obstacles);

  // Box2D finds the obstacles near a body with a margin of this size and leaves the decision to the exact tests of the
  // game. Its own tests count touching as overlap and stop a cast a little before the contact, but a body of the game stands
  // right against a wall.
  static constexpr f32 margin = 0.01F;

  // Calls visit with the index of every obstacle that overlaps the shape. visit returns false to stop.
  void overlapping(const CollisionShape& shape, const std::function<bool(usize obstacle)>& visit) const;
  bool overlapsAny(const CollisionShape& shape, const std::function<bool(usize obstacle)>& counts) const;
  // The same for an upright box, which compares the edges, so a box beside an obstacle never overlaps it.
  bool overlapsAny(const CollisionBox& box, const std::function<bool(usize obstacle)>& counts) const;
  // Calls visit with the index of every obstacle that the box may meet on its way along the translation, and of some that
  // only lie beside it or overlap it already. The caller measures the exact distance to each of them.
  void along(const CollisionBox& body, glm::vec2 translation, const std::function<void(usize obstacle)>& visit) const;

private:
  struct World;
  std::shared_ptr<const World> world_;
};

}
