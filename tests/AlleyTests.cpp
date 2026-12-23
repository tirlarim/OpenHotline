#include "TestSupport.hpp"
#include "scene/Alley.hpp"
#include "scene/EnemyRules.hpp"
#include <functional>

namespace oh::test {
namespace {

bool depositing(const RoomSession& player) {
  const auto& encounter = findScene<AlleyScene>(player.state().scenes)->encounter;
  return encounter && encounter->depositing();
}

TEST_F(GameTest, DumpsterRequiresAimedContactWithTheBagAndOpensOnce) {
  GameRun run(rooms / "rmAlley.room");
  ASSERT_TRUE(findArt<AlleyArt>(run.room().scenes));
  const PlayerInput attack{.attackPressed = true};
  run.step(attack);
  EXPECT_FALSE(findScene<AlleyScene>(run.player().state().scenes)->encounter);
  startTrial(run, RunTrial::Alley);
  const auto approach = run.player().position();
  EXPECT_FALSE(overlaps(run.room(), approach));

  RoomSession empty(run.room(), approach, std::nullopt, {}, 90);
  empty.step(attack);
  EXPECT_FALSE(findScene<AlleyScene>(empty.state().scenes)->encounter);
  run.step({.look = glm::vec2(0, 50), .attackPressed = true});
  EXPECT_FALSE(findScene<AlleyScene>(run.player().state().scenes)->encounter);
  EXPECT_TRUE(run.player().inventory().briefcase);
  EXPECT_FALSE(run.player().useAction()) << "His back is to the dumpster";
  run.step({.look = glm::vec2(0, -50)});
  EXPECT_EQ(run.player().useAction(), UseAction::Put) << "The attack button of a touch screen shows what it does here";
  run.step({.look = glm::vec2(0, -50), .attackPressed = true});
  ASSERT_TRUE(depositing(run.player()));
  EXPECT_FALSE(run.player().useAction());
  EXPECT_TRUE(run.player().heldByScene()) << "The touch screen hides its controls while he puts the briefcase away";
  EXPECT_TRUE(run.player().inventory().unarmed());
  ASSERT_EQ(run.player().remainingEnemies(), 1u);
  EXPECT_EQ(run.player().state().enemies.front().position, glm::vec2(52, 304));
  EXPECT_EQ(run.player().state().enemies.front().sprite(), EnemySprite::HoboBat);

  EXPECT_EQ(bodySprite(run.player()), "sprPLeaveBag_1");
  for (i32 tick = 1; tick <= 15; ++tick) {
    const auto input = tick <= 10 ? PlayerInput{.movement = {-1, 0}, .attackHeld = true} : PlayerInput{};
    run.step(input);
    EXPECT_EQ(run.player().position(), approach);
    EXPECT_EQ(findScene<AlleyScene>(run.player().state().scenes)->encounter->lidFrame(), static_cast<usize>(tick / 5));
    EXPECT_EQ(depositing(run.player()), tick < 10);
  }
  std::vector<SpriteDraw> draws;
  run.player().appendRoomDraws(draws, false);
  EXPECT_EQ(std::ranges::count_if(draws, [](const SpriteDraw& draw) {
    return draw.texture.filename() == "sprDumpster_3";
  }), 2);
  EXPECT_EQ(bodySprite(run.player()), "sprPWalkUnarmed_0");
  EXPECT_EQ(run.player().state().enemies.size(), 1u);

  RoomSession walker(run.room(), approach, std::nullopt, {.briefcase = true}, 90);
  walk(walker, {0, -1}, 60);
  EXPECT_GE(walker.position().y + run.room().playerMask.top, findArt<AlleyArt>(run.room().scenes)->bounds.bottom);
}

TEST_F(GameTest, WalkFromAlleyEntranceToDumpsterAndRetryTheActualAmbush) {
  GameRun run(rooms / "rmAlley.room");
  walkTo(run, {0, 1}, 205);
  walkTo(run, {-1, 0}, 52);
  walkTo(run, {0, 1}, 391);
  walkTo(run, {1, 0}, 420);
  walkTo(run, {0, -1}, 288);
  EXPECT_LT(glm::distance(run.player().position(), glm::vec2(423, 287)), 15);
  run.step({.attackPressed = true});
  ASSERT_TRUE(depositing(run.player())) << run.player().position().x << ' ' << run.player().position().y;
  const auto checkpoint = run.player().position();
  for (i32 tick = 0; tick < 10; ++tick) run.step({});
  finishConversation(run);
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
    EXPECT_TRUE(run.player().talking()) << "The checkpoint of GMX lies inside the conversation";
  }
}

TEST_F(GameTest, HoboDropsOnlyOneBatAndFistsNeedMultipleExecutionClicks) {
  GameRun run(rooms / "rmAlley.room");
  startTrial(run, RunTrial::Alley);
  run.step({.attackPressed = true});
  for (i32 tick = 0; tick < 10; ++tick) run.step({});
  ASSERT_EQ(run.player().state().enemies.size(), 1u);
  const auto& room = run.room();
  const auto& state = run.player().state();
  const auto approach = state.enemies.front().position + glm::vec2(0, 21);
  const PlayerInput attack{.attackPressed = true};
  RoomSession withKnife(room, approach, state, {.weapon = WeaponKind::Knife}, 90);
  withKnife.step(attack);
  EXPECT_FALSE(withKnife.state().enemies.front().knockedOut);
  EXPECT_TRUE(withKnife.state().weapons.empty());

  RoomSession withBat(room, approach, state, {.weapon = WeaponKind::Bat}, 90);
  withBat.step(attack);
  EXPECT_TRUE(withBat.state().enemies.front().knockedOut);
  EXPECT_FALSE(withBat.missionDone());

  RoomSession player(room, approach, state, {}, 90);
  player.step(attack);
  ASSERT_TRUE(player.state().enemies.front().knockedOut);
  EXPECT_FALSE(player.missionDone());
  ASSERT_EQ(player.state().weapons.size(), 1u);
  EXPECT_EQ(player.state().weapons.front().kind, WeaponKind::Bat);
  EXPECT_EQ(player.state().weapons.front().ammo, 0);
  player.step({.executePressed = true});
  ASSERT_TRUE(player.executing());
  player.step(attack);
  ASSERT_TRUE(player.executing());
  for (i32 tick = 0; tick < 60 && player.executing(); ++tick) player.step(attack);
  EXPECT_FALSE(player.executing());
  EXPECT_TRUE(player.missionDone());
  EXPECT_TRUE(player.carReady());
  EXPECT_EQ(player.state().enemies.front().sprite(), EnemySprite::HoboBashed);
  EXPECT_EQ(player.score().summary(0).kills.points, 200);
  EXPECT_EQ(player.state().weapons.size(), 1u);
}

TEST_F(GameTest, HoboRecoversAndCanFinishWithHisOwnBat) {
  GameRun run(rooms / "rmAlley.room");
  startTrial(run, RunTrial::Alley);
  run.step({.attackHeld = true});
  for (i32 tick = 0; tick < 10; ++tick) run.step({});
  ASSERT_EQ(run.player().state().enemies.size(), 1u);
  const auto& room = run.room();
  const auto& state = run.player().state();
  const auto approach = state.enemies.front().position + glm::vec2(0, 21);
  RoomSession player(room, approach, state, {}, 90);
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

  RoomSession withBat(room, approach, std::move(knockedOut), {}, 90);
  for (i32 tick = 0; tick < 24; ++tick) withBat.step({});
  ASSERT_EQ(withBat.state().weapons.size(), 1u);
  withBat.step({.secondaryReleased = true});
  ASSERT_EQ(withBat.inventory().weapon, WeaponKind::Bat);
  walk(withBat, {0, -1}, 12);
  withBat.step({.executePressed = true});
  ASSERT_TRUE(withBat.executing());
  withBat.step({.attackPressed = true});
  for (i32 tick = 0; tick < 20 && withBat.executing(); ++tick) withBat.step({});
  EXPECT_TRUE(withBat.missionDone());
  EXPECT_EQ(withBat.state().enemies.front().sprite(), EnemySprite::HoboGround);
  EXPECT_EQ(withBat.state().enemies.front().frame, 3);
  EXPECT_EQ(withBat.score().summary(0).kills.points, 600);
  EXPECT_EQ(withBat.score().summary(0).flexibility, 500);
  EXPECT_EQ(withBat.inventory().weapon, WeaponKind::Bat);
  EXPECT_TRUE(withBat.state().weapons.empty());
}

TEST_F(GameTest, AlleyExitAllowsEntryAndBlocksReturnUntilExecution) {
  GameRun run(rooms / "rmAlley.room");
  const auto& room = run.room();
  ASSERT_EQ(room.exitBarriers.size(), 3u);
  RoomSession arriving(room, room.spawn, std::nullopt, room.spawnInventory);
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
  RoomSession before(room, {152, 72}, std::move(state));
  walk(before, {0, -1}, 60);
  EXPECT_FALSE(before.carReady());
  EXPECT_EQ(before.car().phase, CarPhase::Parked);
  EXPECT_NEAR(before.position().y + room.playerMask.top, 52, 0.01);
}

// The ambush right after the hobo has got up from his bed. The player stands somewhere else.
RoomSession ambush(GameRun& run, glm::vec2 player, const std::function<void(EnemyState&)>& place) {
  startTrial(run, RunTrial::Alley);
  run.step({.attackPressed = true});
  for (i32 tick = 0; tick < 15; ++tick) run.step({});
  auto state = run.player().state();
  place(state.enemies.front());
  return {run.room(), player, std::move(state), {}, 90};
}

bool free(const RoomSession& player, const EnemyState& enemy) {
  const auto& room = player.room();
  const EnemyEnvironment world{room, room.geometry(player.state()), player.state().doors};
  return freePosition(world, enemyShape(room, enemy, enemy.position));
}

TEST_F(GameTest, HoboTurnsOnlyHisPictureAndNotHisMask) {
  GameRun run(rooms / "rmAlley.room");
  // objHobo draws himself with his direction, but his image_angle stays 0. A turned square would reach into the wall at
  // the corner of the passage, and then he could not move any more.
  auto player = ambush(run, {150, 200}, [](EnemyState& hobo) {
    hobo.position = {112, 168};
    hobo.direction = -178.7F;
  });
  const auto& hobo = player.state().enemies.front();
  ASSERT_EQ(hobo.weapon, WeaponKind::Bat);
  EXPECT_TRUE(free(player, hobo));
  auto turned = hobo;
  turned.direction = 45;
  const auto& room = player.room();
  EXPECT_EQ(enclosingBox(enemyShape(room, turned, turned.position)), enclosingBox(enemyShape(room, hobo, hobo.position)));
}

TEST_F(GameTest, FallenHoboMovesOutOfTheWallBesideHim) {
  GameRun run(rooms / "rmAlley.room");
  // He fell in the corner of the bed room, and his turned mask reaches into both walls there.
  auto player = ambush(run, {173, 241}, [](EnemyState& hobo) {
    hobo.position = {183.65F, 251.93F};
    hobo.direction = -45.4F;
    hobo.knockedOut = true;
    hobo.recovery = 100;
    hobo.weapon = WeaponKind::None;
  });
  ASSERT_FALSE(free(player, player.state().enemies.front()));
  player.step({});
  const auto& hobo = player.state().enemies.front();
  EXPECT_TRUE(free(player, hobo));
  EXPECT_TRUE(hobo.knockedOut);
  EXPECT_LT(glm::distance(hobo.position, glm::vec2(183.65F, 251.93F)), 16);
}

TEST_F(GameTest, FallenHoboDoesNotSlideOutOfTheAlley) {
  GameRun run(rooms / "rmAlley.room");
  // The player hits him at the way out from below. The fallen body grows and reaches into the barrier, and it must not
  // slide out to the street, where neither of them could reach the other any more.
  auto player = ambush(run, {120, 64}, [](EnemyState& hobo) {
    hobo.position = {120, 55};
    hobo.direction = 90;
    hobo.speed = 2;
    hobo.knockedOut = true;
    hobo.recovery = 100;
    hobo.weapon = WeaponKind::None;
  });
  for (i32 tick = 0; tick < 60; ++tick) {
    player.step({});
    const auto& hobo = player.state().enemies.front();
    ASSERT_GE(hobo.position.y, 52) << tick;
  }
  EXPECT_TRUE(free(player, player.state().enemies.front()));
}

TEST_F(GameTest, AlleyDepartureBoardsNorthRollsLeftAndShowsFrozenResults) {
  GameRun run(rooms / "rmAlley.room");
  startTrial(run, RunTrial::AlleyDeparture);
  ASSERT_TRUE(run.player().carReady());
  const auto& car = run.player().car();
  EXPECT_GT(run.player().position().y, 52);
  constexpr PlayerInput north{.movement = {0, -1}};
  for (i32 tick = 0; tick < 32 && car.phase == CarPhase::Parked; ++tick) EXPECT_FALSE(run.step(north));
  ASSERT_EQ(car.phase, CarPhase::Boarding);
  EXPECT_GT(run.player().position().y, 0);
  EXPECT_EQ(run.player().facing(), 90);
  EXPECT_EQ(run.fade(), 0);

  const auto seat = run.player().position().x;
  EXPECT_NEAR(seat, 145.5F, 5.5F) << "The door is left of the middle of the car";
  constexpr PlayerInput ignored{.movement = {1, 1}, .attackHeld = true};
  for (i32 tick = 0; tick < 90 && car.phase == CarPhase::Boarding; ++tick) {
    EXPECT_FALSE(run.step(ignored));
    EXPECT_EQ(run.player().position().x, seat);
    EXPECT_FALSE(run.player().attacking());
  }
  ASSERT_EQ(car.phase, CarPhase::Departing);
  EXPECT_EQ(car.frame(), 12u);
  EXPECT_EQ(run.player().position().y, -28);
  const auto framePosition = [&] {
    std::vector<SpriteDraw> draws;
    run.player().appendRoomDraws(draws, false);
    const auto frame = std::ranges::find_if(draws, [](const SpriteDraw& draw) {
      return draw.texture.filename() == "sprPlayerCar_12";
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
  EXPECT_EQ(summary.boldness, 400) << "An execution that nobody has seen";
  EXPECT_EQ(summary.total(), summary.kills.points + summary.boldness + (18'000 - summary.elapsedSteps) / 2);
  const auto steps = summary.elapsedSteps;
  EXPECT_GT(steps, 18);
  const auto scene = run.results()->scene();
  EXPECT_EQ(scene.camera.width, 480);
  EXPECT_EQ(scene.camera.height, 270);
  EXPECT_TRUE(std::ranges::any_of(scene.draws, [](const SpriteDraw& draw) {
    return draw.texture.filename() == "fntPointShow";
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

// Runs the ambush up to the end of the execution with fists or with a bat. The hobo can wait somewhere else.
RoomSession afterHoboExecution(GameRun& run, bool bat, std::optional<glm::vec2> place = std::nullopt) {
  startTrial(run, RunTrial::Alley);
  run.step({.attackPressed = true});
  for (i32 tick = 0; tick < 10; ++tick) run.step({});
  auto state = run.player().state();
  if (place) state.enemies.front().position = *place;
  const auto approach = state.enemies.front().position + glm::vec2(0, 21);
  RoomSession player(run.room(), approach, std::move(state), {.weapon = bat ? WeaponKind::Bat : WeaponKind::None}, 90);
  player.step({.attackPressed = true});
  player.step({.executePressed = true});
  EXPECT_TRUE(player.executing());
  for (i32 tick = 0; tick < 120 && player.executing(); ++tick) player.step({.attackPressed = true});
  EXPECT_FALSE(player.executing());
  EXPECT_TRUE(player.missionDone());
  return player;
}

TEST_F(GameTest, PlayerIsSickAfterTheHobo) {
  for (const bool bat : {false, true}) {
    SCOPED_TRACE(bat ? "bat" : "fists");
    GameRun run(rooms / "rmAlley.room");
    auto player = afterHoboExecution(run, bat);
    i32 delay = 0;
    while (!player.vomiting() && delay < 400) {
      player.step({});
      ++delay;
    }
    EXPECT_EQ(delay, bat ? 160 : 180);
    EXPECT_TRUE(player.inventory().unarmed());

    const auto start = player.position();
    const auto stains = player.state().effects.stains.size();
    i32 duration = 0;
    i32 sounds = 0;
    while (player.vomiting() && duration < 600) {
      player.step({.movement = {1, 0}, .attackPressed = true});
      sounds += static_cast<i32>(std::ranges::count(player.state().sounds, Sound::Vomit));
      ++duration;
      if (player.vomiting()) EXPECT_EQ(player.position(), start) << "The player stays in place";
    }
    EXPECT_NEAR(duration, 250, 2) << "51 frames at 0.2 frames per step";
    EXPECT_EQ(sounds, 1);
    EXPECT_EQ(player.state().effects.stains.size(), stains + 1);
    EXPECT_EQ(player.state().effects.stains.back().sprite, EffectSprite::Vomit);
    EXPECT_FALSE(player.masked()) << "The mask stays off";
    for (i32 tick = 0; tick < 10; ++tick) player.step({.movement = {1, 0}});
    EXPECT_NE(player.position(), start) << "The player can walk again";
    for (i32 tick = 0; tick < 400; ++tick) {
      player.step({});
      ASSERT_FALSE(player.vomiting()) << "It happens once";
    }
  }
}

TEST_F(GameTest, PlayerWhoReachesTheCarInTimeIsNotSick) {
  GameRun run(rooms / "rmAlley.room");
  ASSERT_TRUE(run.room().car);
  const auto& car = *run.room().car;
  auto player = afterHoboExecution(run, false, car.frames.front().position - car.boardingDirection * 96.0F);
  for (i32 tick = 0; tick < 300; ++tick) {
    player.step({.movement = car.boardingDirection});
    ASSERT_FALSE(player.vomiting()) << "step " << tick;
  }
  EXPECT_EQ(player.car().phase, CarPhase::Departing);
}

// His checkpoint keeps the words that he has just begun.
TEST_F(GameTest, HoboRepeatsHisWordsOnlyIfThePlayerWants) {
  for (const bool skip : {false, true}) {
    SCOPED_TRACE(skip);
    GameRun run(rooms / "rmAlley.room");
    rewindOpenings(run, skip);
    startTrial(run, RunTrial::Alley);
    run.step({.attackPressed = true});
    ASSERT_TRUE(run.player().talking());
    for (i32 tick = 0; tick < 120; ++tick) run.step({});
    finishConversation(run);
    for (i32 death = 0; death < 2; ++death) {
      run.retry();
      EXPECT_EQ(run.player().rewinding(), skip) << "The noise is there from the first picture on";
      EXPECT_EQ(run.player().conversation().has_value(), !skip);
      EXPECT_FALSE(depositing(run.player())) << "The checkpoint is the one in front of him";
      if (skip) expectRewind(run);
      else finishConversation(run);
    }
    const auto start = run.player().position();
    for (i32 tick = 0; tick < 20; ++tick) run.step({.movement = {0, 1}});
    EXPECT_NE(run.player().position(), start) << "The fight goes on";
  }
}

TEST_F(GameTest, HoboSpeaksBeforeTheFight) {
  GameRun run(rooms / "rmAlley.room");
  startTrial(run, RunTrial::Alley);
  run.step({.attackPressed = true});
  ASSERT_TRUE(run.player().talking());
  const auto start = run.player().position();
  const auto& hobo = run.player().state().enemies.front();
  const auto distance = glm::distance(run.player().camera().center, hobo.position);
  for (i32 tick = 0; tick < 120; ++tick) run.step({.movement = {0, 1}, .look = glm::vec2(60, 0)});
  EXPECT_TRUE(run.player().talking()) << "The game waits for the player";
  EXPECT_EQ(run.player().position(), start);
  EXPECT_EQ(hobo.position, glm::vec2(52, 304));
  EXPECT_LT(glm::distance(run.player().camera().center, hobo.position), distance * 0.6F) << "The camera shows the speaker";

  const auto letters = [&] {
    std::vector<SpriteDraw> draws;
    run.player().appendHudDraws(draws, {480, 270}, std::nullopt);
    const auto& font = run.room().hudArt.score.texture;
    return std::ranges::count_if(draws, [&](const SpriteDraw& draw) { return draw.texture == font && draw.position.y > 200; });
  };
  EXPECT_GE(letters(), 2 * 38) << "Both lines in two layers";
  const auto crosshair = [&] {
    std::vector<SpriteDraw> draws;
    run.player().appendHudDraws(draws, {480, 270}, glm::vec2(60, 0));
    return std::ranges::any_of(draws, [](const SpriteDraw& draw) { return draw.texture.filename().string().starts_with("sprCursor_"); });
  };
  EXPECT_FALSE(crosshair()) << "There is nothing to aim at";

  run.step({.attackHeld = true, .attackPressed = true});
  EXPECT_FALSE(run.player().talking());
  run.step({.attackHeld = true});
  EXPECT_FALSE(run.player().attacking()) << "The click that ends the conversation is not a punch";
  EXPECT_TRUE(crosshair());
  EXPECT_TRUE(run.player().conversation()) << "The picture slides out";
  for (i32 tick = 0; tick < 30; ++tick) run.step({.movement = {0, 1}});
  EXPECT_FALSE(run.player().conversation());
  EXPECT_GT(run.player().position().y, start.y);
}

TEST_F(GameTest, ConversationTurnsPagesAndCanBeSkipped) {
  const std::vector<std::string> pages{"one\ntwo", "three\nfour"};
  Conversation reader({pages});
  reader.step(true, false);
  EXPECT_EQ(reader.page(), 0u) << "The click that opened the conversation does not turn the page";
  for (i32 tick = 0; tick < 10; ++tick) reader.step(false, false);
  reader.step(true, false);
  EXPECT_EQ(reader.page(), 1u);
  for (i32 tick = 0; tick < 10; ++tick) reader.step(false, false);
  EXPECT_TRUE(reader.talking());
  reader.step(true, false);
  EXPECT_FALSE(reader.talking());

  EXPECT_FALSE(Conversation({}).talking()) << "A translation can leave a speech out";
  Conversation skipped({pages});
  for (i32 tick = 0; tick < 30; ++tick) skipped.step(false, true);
  EXPECT_TRUE(skipped.talking());
  skipped.step(false, false);
  for (i32 tick = 0; tick < 31; ++tick) skipped.step(false, true);
  EXPECT_FALSE(skipped.talking());
  for (i32 tick = 0; tick < 18; ++tick) skipped.step(false, false);
  EXPECT_TRUE(skipped.finished());
}

TEST_F(GameTest, ConversationTimeIsNotPartOfTheMission) {
  const auto seconds = [&](i32 waiting) {
    GameRun run(rooms / "rmAlley.room");
    startTrial(run, RunTrial::Alley);
    run.step({.attackPressed = true});
    for (i32 tick = 0; tick < waiting; ++tick) run.step({});
    finishConversation(run);
    return run.elapsedSteps();
  };
  EXPECT_EQ(seconds(20), seconds(600));
}

}
