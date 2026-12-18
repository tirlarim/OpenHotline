#pragma once

#include "Collision.hpp"

#include <cstdint>
#include <span>
#include <vector>

namespace openhotline {

// Metro uses the GMX 16-pixel navigation grid. Edges include body-mask clearance.
class NavigationGrid {
public:
  static constexpr int cellSize = 16;

  NavigationGrid() = default;
  NavigationGrid(int width, int height, std::span<const CollisionBox> obstacles, float clearance);

  std::vector<glm::vec2> path(glm::vec2 start, glm::vec2 goal) const;
  bool segmentClear(glm::vec2 start, glm::vec2 end) const;
  bool freeCell(int x, int y) const;
  int columns() const { return columns_; }
  int rows() const { return rows_; }
  glm::vec2 center(int x, int y) const;

private:
  struct Cell {
    bool free = false;
    std::uint8_t links = 0;
  };

  int index(int x, int y) const { return y * columns_ + x; }
  glm::vec2 center(int index) const;
  int nearestCell(glm::vec2 position) const;
  bool pointClear(glm::vec2 position) const;
  bool connect(glm::vec2 position, glm::vec2 node) const;

  int columns_ = 0;
  int rows_ = 0;
  int width_ = 0;
  int height_ = 0;
  float clearance_ = 0;
  std::vector<CollisionBox> solids_;
  std::vector<CollisionBox> expanded_;
  std::vector<Cell> cells_;
};

}
