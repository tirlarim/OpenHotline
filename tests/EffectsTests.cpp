#include "TestSupport.hpp"

namespace oh::test {
namespace {

usize count(const std::vector<Effect>& effects, EffectSprite sprite) {
  return static_cast<usize>(std::ranges::count(effects, sprite, &Effect::sprite));
}

TEST_F(GameTest, LethalStrikeSpillsBloodAndLeavesAPool) {
  const auto room = loadRoom(rooms / "rmTrainstationEntrance.room");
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

TEST_F(GameTest, PunchShakesWithoutBloodUntilTheExecution) {
  const auto room = loadRoom(rooms / "rmTrainstationEntrance.room");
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

TEST_F(GameTest, EveryHunterMakesTheFlashOfAKillLonger) {
  const auto room = loadRoom(rooms / "rmTrainstationEntrance.room");
  // The flash in the step of the kill: 12 steps, and 4 times the factor.
  const auto flash = [&](PlayerInventory inventory, bool hunted) {
    const auto trial = makeCombatTrial(room, CombatTrial::Strike, WeaponKind::None);
    auto state = trial.state();
    if (hunted) state.enemies.front().mode = EnemyMode::Charge;
    RoomSession player(room, trial.position(), std::move(state), inventory);
    player.setInvulnerable(true);
    for (i32 tick = 0; tick < 10 && !player.state().enemies.front().corpse; ++tick) {
      player.step({.look = glm::vec2(60, 0), .attackHeld = true, .attackPressed = tick == 0});
    }
    EXPECT_EQ(player.state().enemies.front().corpse.has_value(), !inventory.unarmed());
    return player.state().effects.flash;
  };
  // Nobody hears a silenced gun, so the victim does not notice the player before the bullet hits him.
  for (const auto& inventory : {PlayerInventory{WeaponKind::Bat}, PlayerInventory{WeaponKind::SilencedUzi, 30}}) {
    SCOPED_TRACE(static_cast<i32>(inventory.weapon));
    EXPECT_EQ(flash(inventory, false), 16);
    EXPECT_EQ(flash(inventory, true), 20);
  }
  EXPECT_EQ(flash({}, true), 0) << "A punch kills nobody";
}

TEST_F(GameTest, BloodStaysWhenReturningToAFloor) {
  GameRun run(rooms / "rmTrainstationEntrance.room");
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

TEST_F(GameTest, AlleySceneryMoves) {
  const auto room = loadRoom(rooms / "rmAlley.room");
  RoomSession player(room, room.spawn);
  // Everything here also draws its shadow.
  EXPECT_EQ(roomDraws(player, "sprBurningTrashcan_").size(), 4u);
  EXPECT_EQ(roomDraws(player, "sprClothesline").size(), 12u);
  std::set<std::string> frames;
  for (i32 tick = 0; tick < 60; ++tick) {
    player.step({});
    frames.insert(roomDraws(player, "sprBurningTrashcan_").front().texture.filename().string());
  }
  EXPECT_EQ(frames.size(), 5u) << "The fire must play all its frames";
  for (const auto& draw : room.scenery.draws) {
    EXPECT_FALSE(draw.texture.filename().string().starts_with("sprBurningTrashcan_")) << "The cached scenery still has a frozen fire";
    EXPECT_FALSE(draw.texture.filename().string().starts_with("sprMaskDropFront_")) << "Russell is exclusive to the console versions";
  }
}

TEST_F(GameTest, GradientCoversAnyViewAndFlashesAfterACombo) {
  const auto room = loadRoom(rooms / "rmTrainstationEntrance.room");
  ASSERT_TRUE(room.gradient);
  auto state = RoomSession(room, room.spawn).state();
  for (const glm::vec2 size : {glm::vec2(480, 270), glm::vec2(900, 270)}) {
    std::vector<SpriteDraw> draws;
    const RoomSession player(room, room.spawn, state);
    player.appendBackgroundDraws(draws, size);
    ASSERT_EQ(draws.size(), 1u);
    EXPECT_GE(draws.front().scale.x, size.x);
    EXPECT_LE(draws.front().position.y, player.camera().center.y - size.y * 0.5F);
  }
  flashBackground(state.effects, 20, true);
  std::vector<SpriteDraw> draws;
  RoomSession(room, room.spawn, state).appendBackgroundDraws(draws, {480, 270});
  ASSERT_EQ(draws.size(), 2u);
  EXPECT_EQ(draws.back().texture, additiveTexture);
}

TEST_F(GameTest, FurnitureStandsOverItsShadowAndWallsDoNot) {
  const auto room = loadRoom(rooms / "rmSequence1.room");
  const auto shades = [&](std::string_view sprite) {
    return std::ranges::count_if(room.scenery.draws, [&](const SpriteDraw& draw) {
      return draw.texture.filename().string().starts_with(sprite) && draw.color == 0x80000000;
    });
  };
  EXPECT_EQ(shades("sprPlayerTable_"), 1);
  EXPECT_EQ(shades("sprPlayerFridge_"), 1);
  EXPECT_EQ(shades("sprWall"), 0);
}

}
}
