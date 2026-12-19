#include "TestSupport.hpp"

namespace openhotline::test {
namespace {

usize count(const std::vector<Effect>& effects, EffectSprite sprite) {
  return static_cast<usize>(std::ranges::count(effects, sprite, &Effect::sprite));
}

std::vector<SpriteDraw> roomDraws(const WalkSession& session, std::string_view sprite) {
  std::vector<SpriteDraw> draws;
  session.appendRoomDraws(draws, false);
  std::erase_if(draws, [&](const SpriteDraw& draw) { return !draw.texture.filename().string().starts_with(sprite); });
  return draws;
}

TEST_F(MetroTest, LethalStrikeSpillsBloodAndLeavesAPool) {
  const auto room = loadWalkRoom(rooms / "rmTrainstationEntrance.room.gmx");
  auto player = makeCombatTrial(room, CombatTrial::Strike, WeaponKind::Bat);
  EXPECT_TRUE(player.state().effects.particles.empty());
  player.step({.look = glm::vec2(60, 0), .attackPressed = true});
  ASSERT_TRUE(player.state().enemies.front().corpse);

  const auto& effects = player.state().effects;
  EXPECT_EQ(count(effects.particles, EffectSprite::BloodSpray), 8u);
  EXPECT_GE(count(effects.particles, EffectSprite::BloodDrop), 2u);
  EXPECT_EQ(count(effects.particles, EffectSprite::BloodSmoke), 4u);
  EXPECT_EQ(effects.shake, 7);

  walk(player, {0, 0}, 300);
  EXPECT_TRUE(effects.particles.empty()) << "Blood in the air must land or fade";
  EXPECT_GE(count(effects.stains, EffectSprite::BloodStain), 10u);
  EXPECT_GE(count(effects.stains, EffectSprite::BloodPool), 1u);
  EXPECT_EQ(effects.shake, 0);
  EXPECT_EQ(effects.shakeOffset, glm::vec2(0));

  const auto stains = effects.stains.size();
  walk(player, {0, 0}, 300);
  EXPECT_EQ(effects.stains.size(), stains) << "A body bleeds once, and stains stay";
  EXPECT_EQ(roomDraws(player, "sprBloodSplat_").size() + roomDraws(player, "sprBloodPool_").size(), stains);
}

TEST_F(MetroTest, PunchShakesWithoutBloodUntilTheExecution) {
  const auto room = loadWalkRoom(rooms / "rmTrainstationEntrance.room.gmx");
  auto punch = makeCombatTrial(room, CombatTrial::Strike, WeaponKind::None);
  punch.step({.look = glm::vec2(60, 0), .attackPressed = true});
  ASSERT_TRUE(punch.state().enemies.front().knockedOut);
  EXPECT_TRUE(punch.state().effects.particles.empty());
  EXPECT_EQ(punch.state().effects.shake, 3);

  for (const auto weapon : {WeaponKind::None, WeaponKind::Bat, WeaponKind::Knife}) {
    SCOPED_TRACE(static_cast<i32>(weapon));
    auto finish = makeCombatTrial(room, CombatTrial::Execution, weapon);
    finish.step({.executePressed = true});
    ASSERT_TRUE(finish.executing());
    for (i32 tick = 0; tick < 200 && finish.executing(); ++tick) finish.step({.attackPressed = true});
    ASSERT_FALSE(finish.executing());
    EXPECT_EQ(count(finish.state().effects.stains, EffectSprite::BloodPool), 1u);
    walk(finish, {0, 0}, 120);
    EXPECT_GE(count(finish.state().effects.stains, EffectSprite::BloodStain), 1u);
  }
}

TEST_F(MetroTest, BloodStaysWhenReturningToAFloor) {
  WalkRun run(rooms / "rmTrainstationEntrance.room.gmx");
  startTrial(run, RunTrial::Stairs);
  for (i32 tick = 0; tick < 30; ++tick) run.step({.movement = {0, -1}});
  run.step({.movement = {1, 0}, .attackPressed = true});
  ASSERT_EQ(run.player().remainingEnemies(), 0u);
  for (i32 tick = 0; tick < 120; ++tick) run.step({});
  const auto stains = run.player().state().effects.stains.size();
  ASSERT_GT(stains, 0u);
  bool moved = false;
  for (i32 tick = 0; tick < 300 && !moved; ++tick) moved = run.step({.movement = {0, -1}});
  ASSERT_TRUE(moved);
  EXPECT_TRUE(run.player().state().effects.stains.empty());
  for (i32 tick = 0; tick < 40; ++tick) run.step({});
  moved = false;
  for (i32 tick = 0; tick < 300 && !moved; ++tick) moved = run.step({.movement = {0, 1}});
  ASSERT_TRUE(moved);
  EXPECT_EQ(run.player().state().effects.stains.size(), stains);
}

}
}
