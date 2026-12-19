#include "TestSupport.hpp"

namespace openhotline::test {
namespace {

constexpr auto entrance = "rmApartment1Entrance.room.gmx";
constexpr auto upstairs = "rmApartment1Upstairs.room.gmx";

TEST_F(MetroTest, BuildingFloorHasItsGuardsAndWeapon) {
  const auto room = loadWalkRoom(rooms / upstairs);
  ASSERT_EQ(room.id, RoomId::BuildingFloor);
  const auto count = [&](EnemyKind kind) { return std::ranges::count(room.enemies, kind, &EnemySpawn::kind); };
  EXPECT_EQ(room.enemies.size(), 6u);
  EXPECT_EQ(count(EnemyKind::Gunman), 2);
  EXPECT_EQ(count(EnemyKind::Sitting), 2);
  EXPECT_EQ(count(EnemyKind::Guard), 1);
  EXPECT_EQ(count(EnemyKind::Mobile), 1);
  ASSERT_TRUE(room.token);
  EXPECT_EQ(letterMessage(room.token->letter), "\"T\"");

  const WalkSession player(room, room.spawn);
  ASSERT_EQ(player.state().weapons.size(), 1u);
  EXPECT_EQ(player.state().weapons[0].position, glm::vec2(92, 100));
  EXPECT_EQ(player.state().weapons[0].ammo, magazine(player.state().weapons[0].kind));
  EXPECT_FALSE(player.stairsOpen());
  EXPECT_TRUE(std::ranges::all_of(player.state().enemies, [](const EnemyState& enemy) {
    return isGun(enemy.weapon) == (enemy.kind != EnemyKind::Mobile);
  }));
}

TEST_F(MetroTest, GuardWalksAlongTheWallsWithoutGettingStuck) {
  const auto room = loadWalkRoom(rooms / upstairs);
  // The player waits where nobody sees him.
  WalkSession player(room, room.spawn);
  std::vector<glm::vec2> places;
  for (i32 tick = 0; tick < 1'200; ++tick) {
    player.step({});
    const auto& enemies = player.state().enemies;
    const auto guard = std::ranges::find(enemies, EnemyKind::Guard, &EnemyState::kind);
    if (tick % 100 == 0) places.push_back(guard->position);
  }
  EXPECT_FALSE(player.dead());
  for (usize index = 1; index < places.size(); ++index) EXPECT_GT(glm::distance(places[index], places[index - 1]), 4);
}

TEST_F(MetroTest, MissionInTheBuildingLeadsToTheCarAndLeavesTheProfileAlone) {
  WalkRun run(rooms / entrance);
  EXPECT_EQ(run.music(), Music::Crystals);
  EXPECT_FALSE(run.player().carReady());
  walkTo(run, {1, 0}, 152);
  walkTo(run, {0, 1}, 48);
  walkTo(run, {1, 0}, 216);
  walkTo(run, {0, 1}, 420);
  // The mission has begun, so the door to the street is closed for now.
  for (i32 tick = 0; tick < 400 && run.room().id == RoomId::BuildingEntrance; ++tick) run.step({.movement = {1, 0}});
  ASSERT_EQ(run.room().id, RoomId::BuildingFloor);

  // One last enemy lies at the feet of a player with a knife.
  auto state = run.player().state();
  for (auto& enemy : state.enemies) enemy.active = false;
  auto& last = state.enemies.front();
  last.active = last.knockedOut = true;
  last.position = {530, 420};
  last.recovery = 600;
  last.weapon = WeaponKind::None;
  run.setTrial(WalkSession(run.room(), {530, 410}, std::move(state), {.weapon = WeaponKind::Knife}));
  EXPECT_FALSE(run.player().stairsOpen());
  run.step({.executePressed = true});
  ASSERT_TRUE(run.player().executing());
  bool heard = false;
  for (i32 tick = 0; tick < 120; ++tick) {
    run.step({});
    heard |= std::ranges::contains(run.sounds(), Sound::MissionClear);
  }
  EXPECT_TRUE(heard);
  EXPECT_TRUE(run.player().missionDone());
  EXPECT_EQ(run.music(), Music::Static);

  for (i32 tick = 0; tick < 400 && run.room().id == RoomId::BuildingFloor; ++tick) run.step({.movement = {-1, 0}});
  ASSERT_EQ(run.room().id, RoomId::BuildingEntrance);
  EXPECT_TRUE(run.player().missionDone());
  EXPECT_TRUE(run.player().carReady());
  walkTo(run, {0, -1}, 400);
  walkTo(run, {-1, 0}, 216);
  walkTo(run, {0, -1}, 48);
  walkTo(run, {-1, 0}, 148);
  const auto before = run.progress();
  for (i32 tick = 0; tick < 600 && !run.results(); ++tick) run.step({.movement = {0, -1}});
  ASSERT_TRUE(run.results());
  EXPECT_TRUE(run.results()->preview());
  EXPECT_FALSE(run.results()->newMask());
  for (i32 tick = 0; tick < 6'000 && !run.drive(); ++tick) run.step({.attackPressed = tick % 2 == 0, .executePressed = tick % 2 == 0});
  ASSERT_TRUE(run.drive());
  EXPECT_FALSE(run.results());
  EXPECT_EQ(run.progress(), before);
}

TEST_F(MetroTest, BuildingStartsWithTheChoiceOfAMask) {
  WalkRun run(rooms / entrance, {.rasmus = true});
  run.startWithMaskMenu();
  EXPECT_TRUE(run.player().choosingMask());
}

}
}
