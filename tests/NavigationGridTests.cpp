#include "TestSupport.hpp"

namespace openhotline::test {
namespace {

TEST(NavigationGridTest, RoutesAroundWallsAndRejectsSealedPartitions) {
  const std::array partial{CollisionBox{40, 0, 56, 64}};
  const NavigationGrid grid(96, 96, partial, 8);
  const glm::vec2 start(24, 24);
  const glm::vec2 goal(72, 24);
  EXPECT_FALSE(grid.segmentClear(start, goal)) << "Navigation failed to detect the intervening wall";
  const auto route = grid.path(start, goal);
  EXPECT_TRUE(!route.empty() && route.back() == goal) << "Navigation cannot find the route around a wall";
  auto previous = start;
  for (const auto point : route) {
    EXPECT_TRUE(grid.segmentClear(previous, point)) << "Navigation route crosses a wall";
    previous = point;
  }
  const std::array barrier{CollisionBox{40, 0, 56, 96}};
  const NavigationGrid blocked(96, 96, barrier, 8);
  EXPECT_TRUE(blocked.path(start, goal).empty()) << "Navigation crossed a sealed partition";
}

}
}
