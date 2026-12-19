#include "MissionBot.hpp"

#include "scene/Angles.hpp"

namespace openhotline::test {
namespace {

class OfficeTest : public MetroTest {
protected:
  // Leaves nobody alive on this floor.
  static WalkRoomState emptied(const WalkRoom& room) {
    auto state = WalkSession(room, room.spawn).state();
    for (auto& enemy : state.enemies) enemy.active = false;
    return state;
  }

  // Steps into the elevator at the lower end of the floor and waits there.
  static void ride(WalkRun& run, RoomId next) {
    for (i32 tick = 0; tick < 300 && run.room().id != next; ++tick) run.step({.movement = {0, tick < 40 ? 1.0F : 0.0F}});
    ASSERT_EQ(run.room().id, next);
  }

  static constexpr glm::vec2 cabin{464, 488};
};

TEST_F(OfficeTest, ElevatorPastTheEdgeOfTheRoomTakesThePlayerToItsMiddle) {
  WalkRun run(rooms / "rmOfficeEntrance.room");
  run.setTrial(WalkSession(run.room(), {464, 430}, emptied(run.room())));
  ride(run, RoomId::OfficeFloor2);
  EXPECT_LT(glm::distance(run.player().position(), cabin), 3);
  EXPECT_FALSE(run.player().ride());
  // A sentry looks at the door from the other side. A shot out of the cabin hits him.
  auto state = run.player().state();
  for (auto& enemy : state.enemies) enemy.active = glm::distance(enemy.position, glm::vec2(460, 432)) < 1;
  ASSERT_EQ(WalkSession::remainingEnemies(state), 1u);
  run.setTrial(WalkSession(run.room(), cabin, std::move(state), {.weapon = WeaponKind::Rifle, .ammo = 24}, 90));
  for (i32 tick = 0; tick < 200 && run.player().remainingEnemies() > 0; ++tick) {
    run.setInvulnerable(true);
    run.step({.look = glm::vec2(-4, -56), .attackHeld = tick > 120});
  }
  EXPECT_EQ(run.player().remainingEnemies(), 0u);
}

}
}
