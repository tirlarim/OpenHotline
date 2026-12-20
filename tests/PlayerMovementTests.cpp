#include "TestSupport.hpp"
#include "scene/Alley.hpp"
#include "scene/PlayerCombat.hpp"
#include "scene/PlayerMovement.hpp"

namespace oh::test {
namespace {

// Both rules below change the ways out of the room in the middle of a step, so nobody may remember whether they are open.

TEST_F(MetroTest, CarOpensForAPlayerAsSoonAsTheHoboIsDead) {
  const auto room = loadWalkRoom(rooms / "rmAlley.room");
  auto state = WalkSession(room, room.spawn).state();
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

TEST_F(MetroTest, HostageWhoFallsClosesTheStairs) {
  const auto room = loadWalkRoom(rooms / "rmTrainstationEntrance.room");
  auto state = WalkSession(room, room.spawn).state();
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
