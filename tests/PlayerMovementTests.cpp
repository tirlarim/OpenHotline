#include "TestSupport.hpp"
#include "scene/Alley.hpp"
#include "scene/PlayerCombat.hpp"
#include "scene/PlayerMovement.hpp"

namespace oh::test {
namespace {

// Both rules below change the ways out of the room in the middle of a step, so nobody may remember whether they are open.

TEST_F(GameTest, PlayerWalksSlowerOnTheStairs) {
  // scrPlayerMoveKeyboard sets the speed to 2.25 on the shadows of the steps, after the masks that make him faster.
  const auto room = loadRoom(rooms / "rmSequence12bDownstairs.room");
  ASSERT_FALSE(room.stairShadows.empty());
  const auto length = [](const CollisionBox& box) { return std::max(box.right - box.left, box.bottom - box.top); };
  const auto& shadow = *std::ranges::max_element(room.stairShadows, {}, length);
  ASSERT_GE(length(shadow), 48);
  const glm::vec2 along = shadow.upright() ? glm::vec2(0, 1) : glm::vec2(1, 0);
  const auto start = shadow.center() - along * (length(shadow) * 0.5F - 4);
  const auto pace = [&](i32 mask, glm::vec2 from) {
    RoomSession player(room, from);
    player.wearMask(mask);
    for (i32 tick = 0; tick < 6; ++tick) player.step({.movement = along});
    const auto before = player.position();
    player.step({.movement = along});
    return glm::length(player.position() - before);
  };
  EXPECT_FLOAT_EQ(pace(richardMask, start), 2.25F);
  EXPECT_FLOAT_EQ(pace(brandonMask, start), 2.25F) << "The stairs slow Brandon down too";
}

TEST_F(GameTest, CarOpensForAPlayerAsSoonAsTheHoboIsDead) {
  const auto room = loadRoom(rooms / "rmAlley.room");
  auto state = RoomSession(room, room.spawn).state();
  findScene<AlleyScene>(state.scenes)->encounter = AlleyEncounter{15};
  state.enemies.push_back(spawnEnemy({EnemyKind::Hobo, {52, 304}, std::nullopt}, state.random));
  const Player player{.position = room.car->doorway.center()};
  const Ground ground{room, state};
  EXPECT_FALSE(placeFree(player, ground, player.position)) << "He still has somebody to fight";
  MissionScore score;
  finishEnemy(state.enemies.back(), {.weapon = WeaponKind::Bat}, state, score);
  EXPECT_TRUE(placeFree(player, ground, player.position));
  EXPECT_FALSE(placeFree(player, ground, {-100, -100})) << "Nobody stands outside of the room";
}

TEST_F(GameTest, DiagonalStepRestsInAGapNarrowerThanThePlayer) {
  // Beside the stairs of the house a post and a wall leave a gap of 13 pixels, and the player is 16 wide. A diagonal step
  // into it stops there. Before, the wall zeroed the speed across, the other axis nudged him aside like a straight step,
  // and he shook between the nudge and the post.
  const auto room = loadRoom(rooms / "rmSequence12bDownstairs.room");
  RoomSession player(room, {536, 90});
  ASSERT_EQ(player.position(), glm::vec2(536, 90));
  std::vector<glm::vec2> path;
  for (i32 tick = 0; tick < 60; ++tick) {
    player.step({.movement = {-1, 1}});
    path.push_back(player.position());
  }
  for (usize tick = 30; tick < path.size(); ++tick) EXPECT_EQ(path[tick], path[29]) << "He stands still at step " << tick;
}

TEST_F(GameTest, HostageWhoFallsClosesTheStairs) {
  const auto room = loadRoom(rooms / "rmTrainstationEntrance.room");
  auto state = RoomSession(room, room.spawn).state();
  for (auto& enemy : state.enemies) enemy.active = false;
  const auto& stairs = room.stairs.front().trigger;
  Player player{.position = stairs.center(), .inventory = {WeaponKind::Pistol, 5}};
  MissionScore score;
  Hud hud;
  const PlayerWorld world{room, state, score, hud};
  state.enemies.front().active = true;
  state.enemies.front().knockedOut = true;
  takeShield(player, world, 0);
  EXPECT_TRUE(stairsOpen(room, state)) << "Nobody else is left";
  EXPECT_TRUE(placeFree(player, world.ground(), player.position));

  // While he only falls down, he counts as an enemy again.
  state.enemies.front().active = true;
  EXPECT_FALSE(stairsOpen(room, state));
  EXPECT_FALSE(placeFree(player, world.ground(), player.position));
  dropShield(player, world, EnemySprite::BackRifle, 0, 0, 1);
  EXPECT_FALSE(player.shield);
  EXPECT_EQ(state.enemies.front().position, player.position) << "The stairs were closed, so the body could not slide";
  EXPECT_TRUE(stairsOpen(room, state)) << "He is dead now";
}

TEST(PlayerTest, MasksChangeWhatHeCanDo) {
  EXPECT_EQ(Player{.mask = brandonMask}.walkSpeed(), 4);
  EXPECT_EQ(Player{.mask = grahamMask}.walkSpeed(), 3.5F);
  EXPECT_EQ((Player{.mask = brandonMask, .masked = false}.walkSpeed()), 3) << "Only the mask on his face counts";
  EXPECT_TRUE(Player{.mask = tonyMask}.strongFists());
  EXPECT_TRUE(Player{.mask = nigelMask}.reversed());
  EXPECT_EQ(capacity(Player{.mask = richardMask}, WeaponKind::Rifle), magazine(WeaponKind::Rifle));
  EXPECT_GT(capacity(Player{.mask = ramiMask}, WeaponKind::Rifle), magazine(WeaponKind::Rifle));
}

}
}
