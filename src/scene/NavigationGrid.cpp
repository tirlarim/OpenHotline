#include "NavigationGrid.hpp"

#include <glm/geometric.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <queue>
#include <utility>

namespace openhotline {
namespace {

constexpr std::array neighbors{
    glm::ivec2{1, 0}, glm::ivec2{0, 1}, glm::ivec2{-1, 0}, glm::ivec2{0, -1},
    glm::ivec2{1, 1}, glm::ivec2{-1, 1}, glm::ivec2{-1, -1}, glm::ivec2{1, -1}
};

bool contains(CollisionBox box, glm::vec2 point) {
  return point.x > box.left && point.x < box.right && point.y > box.top && point.y < box.bottom;
}

bool intersects(CollisionBox box, glm::vec2 start, glm::vec2 end) {
  const auto delta = end - start;
  f32 first = 0;
  f32 last = 1;
  const auto clip = [&](f32 origin, f32 direction, f32 minimum, f32 maximum) {
    if (std::abs(direction) < 0.00001F) return origin > minimum && origin < maximum;
    const auto a = (minimum - origin) / direction;
    const auto b = (maximum - origin) / direction;
    first = std::max(first, std::min(a, b));
    last = std::min(last, std::max(a, b));
    return first < last;
  };
  return clip(start.x, delta.x, box.left, box.right) &&
         clip(start.y, delta.y, box.top, box.bottom);
}

}

NavigationGrid::NavigationGrid(i32 width, i32 height, std::span<const CollisionBox> obstacles, f32 clearance)
    : columns_((width + cellSize - 1) / cellSize), rows_((height + cellSize - 1) / cellSize),
      width_(width), height_(height), clearance_(clearance), solids_(obstacles.begin(), obstacles.end()),
      cells_(static_cast<usize>(columns_ * rows_)) {
  expanded_.reserve(solids_.size());
  for (const auto solid : solids_) {
    expanded_.push_back({solid.left - clearance, solid.top - clearance,
                         solid.right + clearance, solid.bottom + clearance});
  }
  for (i32 y = 0; y < rows_; ++y) {
    for (i32 x = 0; x < columns_; ++x) cells_[static_cast<usize>(index(x, y))].free = pointClear(center(x, y));
  }
  for (i32 y = 0; y < rows_; ++y) {
    for (i32 x = 0; x < columns_; ++x) {
      auto& cell = cells_[static_cast<usize>(index(x, y))];
      if (!cell.free) continue;
      for (usize link = 0; link < neighbors.size(); ++link) {
        const auto offset = neighbors[link];
        if (!freeCell(x + offset.x, y + offset.y)) continue;
        if (link >= 4 && (!freeCell(x + offset.x, y) || !freeCell(x, y + offset.y))) continue;
        if (segmentClear(center(x, y), center(x + offset.x, y + offset.y))) {
          cell.links |= static_cast<u8>(1U << link);
        }
      }
    }
  }
}

glm::vec2 NavigationGrid::center(i32 x, i32 y) const {
  return glm::vec2(x, y) * static_cast<f32>(cellSize) + static_cast<f32>(cellSize) * 0.5F;
}

glm::vec2 NavigationGrid::center(i32 cell) const {
  return center(cell % columns_, cell / columns_);
}

bool NavigationGrid::freeCell(i32 x, i32 y) const {
  return x >= 0 && y >= 0 && x < columns_ && y < rows_ && cells_[static_cast<usize>(index(x, y))].free;
}

bool NavigationGrid::pointClear(glm::vec2 position) const {
  if (position.x < clearance_ || position.y < clearance_ ||
      position.x > static_cast<f32>(width_) - clearance_ ||
      position.y > static_cast<f32>(height_) - clearance_) return false;
  return std::ranges::none_of(expanded_, [&](auto box) { return contains(box, position); });
}

bool NavigationGrid::segmentClear(glm::vec2 start, glm::vec2 end) const {
  if (!pointClear(start) || !pointClear(end)) return false;
  return std::ranges::none_of(expanded_, [&](auto box) { return intersects(box, start, end); });
}

bool NavigationGrid::connect(glm::vec2 position, glm::vec2 node) const {
  // A player or enemy can stand closer to a wall than the grid's conservative clearance.
  // Permit a short connection out of that clearance margin, but never through a solid.
  if (std::ranges::any_of(solids_, [&](auto box) { return contains(box, position) || intersects(box, position, node); })) return false;
  return std::ranges::none_of(expanded_, [&](auto box) {
    return !contains(box, position) && intersects(box, position, node);
  });
}

i32 NavigationGrid::nearestCell(glm::vec2 position) const {
  const i32 x = static_cast<i32>(std::floor(position.x / cellSize));
  const i32 y = static_cast<i32>(std::floor(position.y / cellSize));
  i32 nearest = -1;
  f32 distance = std::numeric_limits<f32>::infinity();
  for (i32 yy = y - 3; yy <= y + 3; ++yy) {
    for (i32 xx = x - 3; xx <= x + 3; ++xx) {
      if (!freeCell(xx, yy)) continue;
      const auto point = center(xx, yy);
      const auto candidateDistance = glm::distance(position, point);
      if (candidateDistance < distance && connect(position, point)) {
        nearest = index(xx, yy);
        distance = candidateDistance;
      }
    }
  }
  return nearest;
}

std::vector<bool> NavigationGrid::region(glm::vec2 start) const {
  const auto first = nearestCell(start);
  if (first < 0) return {};
  std::vector<bool> reached(cells_.size());
  std::vector<i32> open{first};
  reached[static_cast<usize>(first)] = true;
  while (!open.empty()) {
    const auto current = open.back();
    open.pop_back();
    for (usize link = 0; link < neighbors.size(); ++link) {
      if ((cells_[static_cast<usize>(current)].links & (1U << link)) == 0) continue;
      const auto next = current + neighbors[link].y * columns_ + neighbors[link].x;
      if (reached[static_cast<usize>(next)]) continue;
      reached[static_cast<usize>(next)] = true;
      open.push_back(next);
    }
  }
  return reached;
}

bool NavigationGrid::inRegion(const std::vector<bool>& region, glm::vec2 position) const {
  if (region.empty()) return false;
  const auto cell = nearestCell(position);
  return cell >= 0 && region[static_cast<usize>(cell)];
}

std::vector<glm::vec2> NavigationGrid::path(glm::vec2 start, glm::vec2 goal) const {
  if (segmentClear(start, goal)) return {goal};
  const i32 first = nearestCell(start);
  const i32 last = nearestCell(goal);
  if (first < 0 || last < 0) return {};

  std::vector<f32> cost(cells_.size(), std::numeric_limits<f32>::infinity());
  std::vector<i32> parent(cells_.size(), -1);
  std::vector<bool> visited(cells_.size(), false);
  using Candidate = std::pair<f32, i32>;
  std::priority_queue<Candidate, std::vector<Candidate>, std::greater<>> open;
  cost[static_cast<usize>(first)] = 0;
  open.emplace(glm::distance(center(first), center(last)), first);

  while (!open.empty()) {
    const auto current = open.top().second;
    open.pop();
    const auto currentIndex = static_cast<usize>(current);
    if (visited[currentIndex]) continue;
    visited[currentIndex] = true;
    if (current == last) break;
    for (usize link = 0; link < neighbors.size(); ++link) {
      if ((cells_[currentIndex].links & (1U << link)) == 0) continue;
      const auto offset = neighbors[link];
      const auto next = current + offset.y * columns_ + offset.x;
      const auto nextIndex = static_cast<usize>(next);
      const auto nextCost = cost[currentIndex] + glm::distance(center(current), center(next));
      if (nextCost >= cost[nextIndex]) continue;
      cost[nextIndex] = nextCost;
      parent[nextIndex] = current;
      open.emplace(nextCost + glm::distance(center(next), center(last)), next);
    }
  }
  if (!visited[static_cast<usize>(last)]) return {};

  std::vector<glm::vec2> route;
  for (i32 cell = last; cell != -1; cell = parent[static_cast<usize>(cell)]) route.push_back(center(cell));
  std::ranges::reverse(route);
  if (segmentClear(route.back(), goal)) route.push_back(goal);

  // Skip intermediate grid points only where the complete segment is collision-free.
  std::vector<glm::vec2> result;
  auto position = start;
  for (usize next = 0; next < route.size();) {
    usize furthest = next;
    while (furthest + 1 < route.size() && segmentClear(position, route[furthest + 1])) ++furthest;
    result.push_back(route[furthest]);
    position = route[furthest];
    next = furthest + 1;
  }
  return result;
}

}
