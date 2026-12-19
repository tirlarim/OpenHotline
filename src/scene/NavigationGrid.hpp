#pragma once

#include "Collision.hpp"

#include <types/types.h>

#include <span>
#include <vector>

namespace openhotline {

// Metro uses the GMX 16-pixel navigation grid. Edges include body-mask clearance.
class NavigationGrid {
public:
  static constexpr i32 cellSize = 16;

  NavigationGrid() = default;
  NavigationGrid(i32 width, i32 height, std::span<const CollisionBox> obstacles, f32 clearance);

  std::vector<glm::vec2> path(glm::vec2 start, glm::vec2 goal) const;
  bool segmentClear(glm::vec2 start, glm::vec2 end) const;
  bool freeCell(i32 x, i32 y) const;
  // All cells that can be reached from a place, by index. Empty if the place is closed.
  std::vector<bool> region(glm::vec2 start) const;
  bool inRegion(const std::vector<bool>& region, glm::vec2 position) const;
  i32 columns() const { return columns_; }
  i32 rows() const { return rows_; }
  glm::vec2 center(i32 x, i32 y) const;

private:
  struct Cell {
    bool free = false;
    u8 links = 0;
  };

  i32 index(i32 x, i32 y) const { return y * columns_ + x; }
  glm::vec2 center(i32 index) const;
  i32 nearestCell(glm::vec2 position) const;
  bool pointClear(glm::vec2 position) const;
  bool connect(glm::vec2 position, glm::vec2 node) const;

  i32 columns_ = 0;
  i32 rows_ = 0;
  i32 width_ = 0;
  i32 height_ = 0;
  f32 clearance_ = 0;
  std::vector<CollisionBox> solids_;
  std::vector<CollisionBox> expanded_;
  std::vector<Cell> cells_;
};

}
