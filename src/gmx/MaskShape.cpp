#include "MaskShape.hpp"
#include <glm/vec2.hpp>
#include <optional>
#include <algorithm>
#include <concepts>
#include <cstdlib>

namespace oh::gmx {
namespace {

// The pixels of the mask, row by row. Written by hand: neither the libraries of the project nor those of the SDK split a
// bitmap into boxes, and vImage would only do the first of the steps below.
class Grid {
public:
  Grid(i32 width, i32 height, bool value) : width_(width), height_(height), cells_(static_cast<usize>(width * height), value) {}

  i32 width() const { return width_; }
  i32 height() const { return height_; }
  bool inside(i32 x, i32 y) const { return x >= 0 && y >= 0 && x < width_ && y < height_; }
  bool at(i32 x, i32 y) const { return cells_[index(x, y)]; }
  void set(i32 x, i32 y, bool value) { cells_[index(x, y)] = value; }

private:
  usize index(i32 x, i32 y) const { return static_cast<usize>(y * width_ + x); }

  i32 width_;
  i32 height_;
  std::vector<bool> cells_;
};

// The pixels of this value that lie in a square of them with this side, all inside the mask.
Grid covered(const Grid& grid, bool value, i32 side) {
  const auto width = grid.width();
  const auto height = grid.height();
  // The sums of the pixels of the other value above and to the left of each corner.
  std::vector<i32> sums(static_cast<usize>((width + 1) * (height + 1)), 0);
  const auto sum = [&](i32 x, i32 y) -> i32& { return sums[static_cast<usize>(y * (width + 1) + x)]; };
  for (i32 y = 0; y < height; ++y) {
    for (i32 x = 0; x < width; ++x) sum(x + 1, y + 1) = sum(x, y + 1) + sum(x + 1, y) - sum(x, y) + (grid.at(x, y) != value ? 1 : 0);
  }
  Grid result(width, height, false);
  for (i32 y = 0; y + side <= height; ++y) {
    for (i32 x = 0; x + side <= width; ++x) {
      if (sum(x + side, y + side) - sum(x, y + side) - sum(x + side, y) + sum(x, y) != 0) continue;
      for (i32 row = y; row < y + side; ++row) {
        for (i32 column = x; column < x + side; ++column) result.set(column, row, true);
      }
    }
  }
  return result;
}

// Visits the pixels connected to the first ones that are part, side by side or, with corners, also diagonally.
template<std::invocable<i32, i32> Visit>
void fill(const Grid& part, Grid& seen, std::vector<glm::ivec2> stack, bool corners, Visit&& visit) {
  while (!stack.empty()) {
    const auto pixel = stack.back();
    stack.pop_back();
    visit(pixel.x, pixel.y);
    for (i32 dy = -1; dy <= 1; ++dy) {
      for (i32 dx = -1; dx <= 1; ++dx) {
        if ((dx == 0 && dy == 0) || (!corners && dx != 0 && dy != 0)) continue;
        const auto x = pixel.x + dx;
        const auto y = pixel.y + dy;
        if (!part.inside(x, y) || !part.at(x, y) || seen.at(x, y)) continue;
        seen.set(x, y, true);
        stack.emplace_back(x, y);
      }
    }
  }
}

// The pixels without the pieces that are too small.
Grid withoutSpecks(const Grid& solid) {
  auto result = solid;
  Grid seen(solid.width(), solid.height(), false);
  for (i32 y = 0; y < solid.height(); ++y) {
    for (i32 x = 0; x < solid.width(); ++x) {
      if (!solid.at(x, y) || seen.at(x, y)) continue;
      seen.set(x, y, true);
      std::vector<glm::ivec2> piece;
      fill(solid, seen, {{x, y}}, true, [&](i32 column, i32 row) { piece.emplace_back(column, row); });
      if (piece.size() >= static_cast<usize>(smallestPiece)) continue;
      for (const auto pixel : piece) result.set(pixel.x, pixel.y, false);
    }
  }
  return result;
}

// What collides: everything but the open space that reaches the edge of the mask.
Grid collidingPixels(const Grid& solid) {
  const auto width = solid.width();
  const auto height = solid.height();
  const auto open = covered(solid, false, smallestOpening);
  Grid outside(width, height, false);
  std::vector<glm::ivec2> edge;
  for (i32 y = 0; y < height; ++y) {
    for (i32 x = 0; x < width; ++x) {
      if ((x == 0 || y == 0 || x == width - 1 || y == height - 1) && open.at(x, y)) {
        outside.set(x, y, true);
        edge.emplace_back(x, y);
      }
    }
  }
  fill(open, outside, std::move(edge), false, [](i32, i32) {});
  Grid colliding(width, height, false);
  for (i32 y = 0; y < height; ++y) {
    for (i32 x = 0; x < width; ++x) colliding.set(x, y, !outside.at(x, y));
  }
  return colliding;
}

struct Run {
  i32 begin;
  i32 end;
};

std::vector<Run> runs(const Grid& colliding, i32 y) {
  std::vector<Run> result;
  for (i32 x = 0; x < colliding.width();) {
    if (!colliding.at(x, y)) {
      ++x;
      continue;
    }
    const auto begin = x;
    while (x < colliding.width() && colliding.at(x, y)) ++x;
    result.push_back({begin, x});
  }
  return result;
}

// The opaque pixels without wires, sparks and other details that no body would stop at.
Grid cleanPixels(PixelRect mask, const std::function<bool(i32 x, i32 y)>& opaque) {
  Grid solid(mask.width, mask.height, false);
  for (i32 y = 0; y < mask.height; ++y) {
    for (i32 x = 0; x < mask.width; ++x) solid.set(x, y, opaque(mask.x + x, mask.y + y));
  }
  return withoutSpecks(covered(solid, true, thickestLine + 1));
}

}

std::optional<PixelRect> steadyBox(PixelRect mask, const std::function<bool(i32 x, i32 y)>& opaque) {
  const auto pixels = cleanPixels(mask, opaque);
  auto left = mask.width, top = mask.height, right = 0, bottom = 0;
  for (i32 y = 0; y < mask.height; ++y) {
    for (i32 x = 0; x < mask.width; ++x) {
      if (!pixels.at(x, y)) continue;
      left = std::min(left, x);
      top = std::min(top, y);
      right = std::max(right, x + 1);
      bottom = std::max(bottom, y + 1);
    }
  }
  if (right == 0) return std::nullopt;
  return PixelRect{mask.x + left, mask.y + top, right - left, bottom - top};
}

std::vector<PixelRect> maskShape(PixelRect mask, const std::function<bool(i32 x, i32 y)>& opaque) {
  const auto colliding = collidingPixels(cleanPixels(mask, opaque));

  // Rows with the same runs, give or take a small step at their ends, are one box over all of them.
  std::vector<PixelRect> boxes;
  std::vector<Run> current;
  i32 top = 0;
  const auto close = [&](i32 bottom) {
    for (const auto run : current) boxes.push_back({mask.x + run.begin, mask.y + top, run.end - run.begin, bottom - top});
  };
  for (i32 y = 0; y <= mask.height; ++y) {
    const auto row = y < mask.height ? runs(colliding, y) : std::vector<Run>{};
    const bool same = !row.empty() && row.size() == current.size() && std::ranges::equal(row, current, [](Run a, Run b) {
      return std::abs(a.begin - b.begin) <= largestStep && std::abs(a.end - b.end) <= largestStep;
    });
    if (same) {
      for (usize index = 0; index < row.size(); ++index) current[index] = {std::min(row[index].begin, current[index].begin), std::max(row[index].end, current[index].end)};
      continue;
    }
    close(y);
    current = row;
    top = y;
  }
  // A mask without any solid piece keeps its box, like a mask that is the whole shape.
  const bool whole = boxes.size() == 1 && boxes.front().x == mask.x && boxes.front().y == mask.y && boxes.front().width == mask.width && boxes.front().height == mask.height;
  if (whole) boxes.clear();
  return boxes;
}

}
