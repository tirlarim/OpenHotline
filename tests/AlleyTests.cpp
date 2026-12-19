#include "TestSupport.hpp"

namespace openhotline::test {
namespace {

TEST_F(MetroTest, DumpsterRequiresAimedContactWithTheBagAndOpensOnce) {
  WalkRun run(rooms / "rmAlley.room.gmx");
  ASSERT_TRUE(run.room().dumpster);
  const WalkInput attack{.attackPressed = true};
  run.step(attack);
  EXPECT_FALSE(run.player().state().alley);
  startTrial(run, RunTrial::Alley);
  const auto approach = run.player().position();
  EXPECT_FALSE(overlaps(run.room(), approach));

  WalkSession empty(run.room(), approach, std::nullopt, {}, 90);
  empty.step(attack);
  EXPECT_FALSE(empty.state().alley);
  run.step({.look = glm::vec2(0, 50), .attackPressed = true});
  EXPECT_FALSE(run.player().state().alley);
  EXPECT_TRUE(run.player().inventory().briefcase);
  run.step({.look = glm::vec2(0, -50), .attackPressed = true});
  ASSERT_TRUE(run.player().depositingBriefcase());
  EXPECT_TRUE(run.player().inventory().unarmed());
  ASSERT_EQ(run.player().remainingEnemies(), 1u);
  EXPECT_EQ(run.player().state().enemies.front().position, glm::vec2(52, 304));
  EXPECT_EQ(run.player().state().enemies.front().sprite(), EnemySprite::HoboBat);

  std::vector<SpriteDraw> draws;
  run.player().appendPlayerDraws(draws);
  ASSERT_FALSE(draws.empty());
  EXPECT_EQ(draws.back().texture.filename(), "sprPLeaveBag_1.png");
  for (i32 tick = 1; tick <= 15; ++tick) {
    const auto input = tick <= 10 ? WalkInput{.movement = {-1, 0}, .attackHeld = true} : WalkInput{};
    run.step(input);
    EXPECT_EQ(run.player().position(), approach);
    EXPECT_EQ(run.player().state().alley->lidFrame(), static_cast<usize>(tick / 5));
    EXPECT_EQ(run.player().depositingBriefcase(), tick < 10);
  }
  draws.clear();
  run.player().appendRoomDraws(draws, false);
  EXPECT_EQ(std::ranges::count_if(draws, [](const SpriteDraw& draw) {
    return draw.texture.filename() == "sprDumpster_3.png";
  }), 2);
  draws.clear();
  run.player().appendPlayerDraws(draws);
  ASSERT_FALSE(draws.empty());
  EXPECT_EQ(draws.back().texture.filename(), "sprPWalkUnarmed_0.png");
  EXPECT_EQ(run.player().state().enemies.size(), 1u);

  WalkSession walker(run.room(), approach, std::nullopt, {.briefcase = true}, 90);
  walk(walker, {0, -1}, 60);
  EXPECT_GE(walker.position().y + run.room().playerMask.top, run.room().dumpster->bounds.bottom);
}

TEST_F(MetroTest, WalkFromAlleyEntranceToDumpsterAndRetryTheActualAmbush) {
  WalkRun run(rooms / "rmAlley.room.gmx");
  walkTo(run, {0, 1}, 205);
  walkTo(run, {-1, 0}, 52);
  walkTo(run, {0, 1}, 391);
  walkTo(run, {1, 0}, 420);
  walkTo(run, {0, -1}, 288);
  EXPECT_LT(glm::distance(run.player().position(), glm::vec2(423, 287)), 15);
  run.step({.attackPressed = true});
  ASSERT_TRUE(run.player().depositingBriefcase()) << run.player().position().x << ' ' << run.player().position().y;
  const auto checkpoint = run.player().position();
  for (i32 tick = 0; tick < 10; ++tick) run.step({});
  walkTo(run, {0, 1}, 388);
  walkTo(run, {-1, 0}, 54);
  for (i32 tick = 0; tick < 150 && !run.player().dead(); ++tick) run.step({});
  ASSERT_TRUE(run.player().dead());
  EXPECT_GT(run.player().state().enemies.front().position.y, 320) << "The hobo must leave his spawn and reach the player";

  for (i32 repeat = 0; repeat < 2; ++repeat) {
    run.retry();
    EXPECT_EQ(run.player().position(), checkpoint);
    EXPECT_FALSE(run.player().dead());
    EXPECT_FALSE(run.player().inventory().briefcase);
    ASSERT_EQ(run.player().state().enemies.size(), 1u);
    EXPECT_EQ(run.player().state().enemies.front().position, glm::vec2(52, 304));
    EXPECT_EQ(run.player().state().enemies.front().weapon, WeaponKind::Bat);
    EXPECT_TRUE(run.player().state().weapons.empty());
  }
}

TEST_F(MetroTest, HoboDropsOnlyOneBatAndFistsNeedMultipleExecutionClicks) {
  WalkRun run(rooms / "rmAlley.room.gmx");
  startTrial(run, RunTrial::Alley);
  run.step({.attackPressed = true});
  for (i32 tick = 0; tick < 10; ++tick) run.step({});
  ASSERT_EQ(run.player().state().enemies.size(), 1u);
  const auto& room = run.room();
  const auto& state = run.player().state();
  const auto approach = state.enemies.front().position + glm::vec2(0, 21);
  const WalkInput attack{.attackPressed = true};
  WalkSession withKnife(room, approach, state, {.weapon = WeaponKind::Knife}, 90);
  withKnife.step(attack);
  EXPECT_FALSE(withKnife.state().enemies.front().knockedOut);
  EXPECT_TRUE(withKnife.state().weapons.empty());

  WalkSession withBat(room, approach, state, {.weapon = WeaponKind::Bat}, 90);
  withBat.step(attack);
  EXPECT_TRUE(withBat.state().enemies.front().knockedOut);
  EXPECT_FALSE(withBat.alleyCleared());

  WalkSession player(room, approach, state, {}, 90);
  player.step(attack);
  ASSERT_TRUE(player.state().enemies.front().knockedOut);
  EXPECT_FALSE(player.alleyCleared());
  ASSERT_EQ(player.state().weapons.size(), 1u);
  EXPECT_EQ(player.state().weapons.front().kind, WeaponKind::Bat);
  EXPECT_EQ(player.state().weapons.front().ammo, 0);
  player.step({.executePressed = true});
  ASSERT_TRUE(player.executing());
  player.step(attack);
  ASSERT_TRUE(player.executing());
  for (i32 tick = 0; tick < 60 && player.executing(); ++tick) player.step(attack);
  EXPECT_FALSE(player.executing());
  EXPECT_TRUE(player.alleyCleared());
  EXPECT_TRUE(player.carReady());
  EXPECT_EQ(player.state().enemies.front().sprite(), EnemySprite::HoboBashed);
  EXPECT_EQ(player.score().summary(0).kills.points, 200);
  EXPECT_EQ(player.state().weapons.size(), 1u);
}

TEST_F(MetroTest, HoboRecoversAndCanFinishWithHisOwnBat) {
  WalkRun run(rooms / "rmAlley.room.gmx");
  startTrial(run, RunTrial::Alley);
  run.step({.attackHeld = true});
  for (i32 tick = 0; tick < 10; ++tick) run.step({});
  ASSERT_EQ(run.player().state().enemies.size(), 1u);
  const auto& room = run.room();
  const auto& state = run.player().state();
  const auto approach = state.enemies.front().position + glm::vec2(0, 21);
  WalkSession player(room, approach, state, {}, 90);
  player.step({.attackPressed = true});
  ASSERT_TRUE(player.state().enemies.front().knockedOut);
  auto knockedOut = player.state();

  for (i32 tick = 0; tick < 300 && player.state().enemies.front().weapon == WeaponKind::None; ++tick) {
    player.step({});
  }
  EXPECT_FALSE(player.state().enemies.front().knockedOut);
  EXPECT_EQ(player.state().enemies.front().kind, EnemyKind::Hobo);
  EXPECT_EQ(player.state().enemies.front().weapon, WeaponKind::Bat);
  EXPECT_TRUE(player.state().weapons.empty());

  WalkSession withBat(room, approach, std::move(knockedOut), {}, 90);
  for (i32 tick = 0; tick < 24; ++tick) withBat.step({});
  ASSERT_EQ(withBat.state().weapons.size(), 1u);
  withBat.step({.secondaryReleased = true});
  ASSERT_EQ(withBat.inventory().weapon, WeaponKind::Bat);
  walk(withBat, {0, -1}, 12);
  withBat.step({.executePressed = true});
  ASSERT_TRUE(withBat.executing());
  withBat.step({.attackPressed = true});
  for (i32 tick = 0; tick < 20 && withBat.executing(); ++tick) withBat.step({});
  EXPECT_TRUE(withBat.alleyCleared());
  EXPECT_EQ(withBat.state().enemies.front().sprite(), EnemySprite::HoboGround);
  EXPECT_EQ(withBat.state().enemies.front().frame, 3);
  EXPECT_EQ(withBat.score().summary(0).kills.points, 600);
  EXPECT_EQ(withBat.score().summary(0).flexibility, 500);
  EXPECT_EQ(withBat.inventory().weapon, WeaponKind::Bat);
  EXPECT_TRUE(withBat.state().weapons.empty());
}

TEST_F(MetroTest, AlleyExitAllowsEntryAndBlocksReturnUntilExecution) {
  WalkRun run(rooms / "rmAlley.room.gmx");
  const auto& room = run.room();
  ASSERT_EQ(room.alleyExitBarriers.size(), 3u);
  WalkSession arriving(room, room.spawn, std::nullopt, room.spawnInventory);
  walk(arriving, {0, 1}, 26);
  ASSERT_GT(arriving.position().y, 80);
  walk(arriving, {0, -1}, 62);
  EXPECT_NEAR(arriving.position().y + room.playerMask.top, 52, 0.01);
  EXPECT_FALSE(arriving.carReady());
  EXPECT_EQ(arriving.car().frame(), 0u);

  startTrial(run, RunTrial::Alley);
  run.step({.attackPressed = true});
  for (i32 tick = 0; tick < 15; ++tick) run.step({});
  auto state = run.player().state();
  ASSERT_EQ(state.enemies.size(), 1u);
  state.enemies.front().knockedOut = true;
  state.enemies.front().recovery = 500;
  WalkSession before(room, {152, 72}, std::move(state));
  walk(before, {0, -1}, 60);
  EXPECT_FALSE(before.carReady());
  EXPECT_EQ(before.car().phase, CarPhase::Parked);
  EXPECT_NEAR(before.position().y + room.playerMask.top, 52, 0.01);
}

TEST_F(MetroTest, AlleyDepartureBoardsNorthRollsLeftAndShowsFrozenResults) {
  WalkRun run(rooms / "rmAlley.room.gmx");
  startTrial(run, RunTrial::AlleyDeparture);
  ASSERT_TRUE(run.player().carReady());
  const auto& car = run.player().car();
  EXPECT_GT(run.player().position().y, 52);
  constexpr WalkInput north{.movement = {0, -1}};
  for (i32 tick = 0; tick < 32 && car.phase == CarPhase::Parked; ++tick) EXPECT_FALSE(run.step(north));
  ASSERT_EQ(car.phase, CarPhase::Boarding);
  EXPECT_GT(run.player().position().y, 0);
  EXPECT_EQ(run.player().facing(), 90);
  EXPECT_EQ(run.fade(), 0);

  constexpr WalkInput ignored{.movement = {1, 1}, .attackHeld = true};
  for (i32 tick = 0; tick < 90 && car.phase == CarPhase::Boarding; ++tick) {
    EXPECT_FALSE(run.step(ignored));
    EXPECT_EQ(run.player().position().x, 152);
    EXPECT_FALSE(run.player().attacking());
  }
  ASSERT_EQ(car.phase, CarPhase::Departing);
  EXPECT_EQ(car.frame(), 12u);
  EXPECT_EQ(run.player().position().y, -28);
  const auto framePosition = [&] {
    std::vector<SpriteDraw> draws;
    run.player().appendRoomDraws(draws, false);
    const auto frame = std::ranges::find_if(draws, [](const SpriteDraw& draw) {
      return draw.texture.filename() == "sprPlayerCar_12.png";
    });
    EXPECT_NE(frame, draws.end());
    return frame == draws.end() ? glm::vec2(0) : frame->position;
  };
  const auto parked = framePosition();
  for (i32 tick = 0; tick < 17; ++tick) EXPECT_FALSE(run.step(ignored));
  EXPECT_LT(framePosition().x, parked.x);
  EXPECT_EQ(framePosition().y, parked.y);
  EXPECT_FALSE(run.results());
  ASSERT_TRUE(run.step(ignored));

  ASSERT_TRUE(run.results());
  EXPECT_EQ(run.fade(), 1);
  const auto& summary = run.results()->summary;
  EXPECT_EQ(summary.kills.defeated, 1);
  EXPECT_EQ(summary.kills.points, 600);
  EXPECT_EQ(summary.total(), summary.kills.points + (18'000 - summary.elapsedSteps) / 2);
  const auto steps = summary.elapsedSteps;
  EXPECT_GT(steps, 18);
  const auto scene = run.results()->scene();
  EXPECT_EQ(scene.camera.width, 480);
  EXPECT_EQ(scene.camera.height, 270);
  EXPECT_TRUE(std::ranges::any_of(scene.draws, [](const SpriteDraw& draw) {
    return draw.texture.filename() == "fntPointShow.png";
  }));
  for (i32 tick = 0; tick < 60; ++tick) EXPECT_FALSE(run.step(ignored));
  EXPECT_EQ(run.fade(), 0);
  EXPECT_EQ(summary.elapsedSteps, steps);
  EXPECT_EQ(car.departureSteps, 18);
  run.retry();
  EXPECT_FALSE(run.results());
  EXPECT_TRUE(run.player().carReady());
  EXPECT_EQ(car.phase, CarPhase::Parked);
  EXPECT_GT(run.player().position().y, 52);
}

}
}
