#include "TestSupport.hpp"
#include "scene/Trials.hpp"

namespace oh::test {
namespace {

TEST_F(GameTest, HitsShowTheirPointsAndRaiseTheCounter) {
  const auto room = loadRoom(rooms / "rmTrainstationEntrance.room");
  auto player = makeCombatTrial(room, CombatTrial::Strike, WeaponKind::Bat);
  const auto target = player.state().enemies.front().position;
  player.step({.look = glm::vec2(60, 0), .attackPressed = true});
  ASSERT_EQ(player.hud().popups().size(), 1u);
  const auto& popup = player.hud().popups().front();
  EXPECT_EQ(popup.points, "+400pts") << "200 points for the kill, and 200 times 1 because nobody hunts the player";
  EXPECT_NEAR(popup.position.x, target.x, 0.1F);
  EXPECT_LT(popup.position.y, target.y - 11);

  i32 previous = player.hud().shownScore();
  for (i32 tick = 0; tick < 60; ++tick) {
    player.step({});
    EXPECT_GE(player.hud().shownScore(), previous) << "The counter must not run backwards";
    previous = player.hud().shownScore();
  }
  EXPECT_EQ(player.hud().scoreText(), "400pts");
  walk(player, {0, 0}, 60);
  EXPECT_TRUE(player.hud().popups().empty()) << "Points must fade away";
  const auto results = player.score().summary(0);
  EXPECT_EQ(player.score().points(), results.kills.points + results.boldness);
}

TEST_F(GameTest, RunningScoreMatchesTheResults) {
  MissionScore score;
  score.record(CombatAward::MeleeKillArmedEnemy, {100, 100}, 2);
  score.record(CombatAward::PunchKnockout, {130, 100}, 1);
  score.record(CombatAward::WeaponExecution, {220, 100}, 1);
  const auto awards = score.takeAwards();
  ASSERT_EQ(awards.size(), 3u);
  EXPECT_EQ(awards[0].points, 600);
  EXPECT_EQ(awards[1].points, 600);
  EXPECT_EQ(awards[2].points, 1'000);
  EXPECT_TRUE(score.takeAwards().empty());
  i32 combo = 0;
  for (i32 tick = 0; tick < 130 && combo == 0; ++tick) combo = score.advanceCombo();
  EXPECT_EQ(combo, 2);
  const auto results = score.summary(0);
  EXPECT_EQ(score.points(), results.kills.points + results.boldness + results.combos);
}

TEST_F(GameTest, TakingAWeaponInFrontOfAnEnemyIsDangerous) {
  const auto room = loadRoom(rooms / "rmTrainstationEntrance.room");
  const auto pickUp = [&](std::vector<EnemyMode> hunters, i32 ammo = 24) {
    auto state = makeCombatTrial(room, CombatTrial::Pickup, WeaponKind::Bat).state();
    state.weapons.back().ammo = ammo;
    for (usize index = 0; index < 2; ++index) {
      auto& enemy = state.enemies[index];
      enemy = spawnEnemy({EnemyKind::Stationary, {500, 100}, 0.0F}, state.random);
      if (index < hunters.size()) enemy.mode = hunters[index];
    }
    RoomSession player(room, {300, 280}, std::move(state));
    player.step({.look = glm::vec2(60, 0), .secondaryReleased = true});
    EXPECT_EQ(player.inventory().weapon, WeaponKind::Bat);
    return player.score();
  };
  // 60 points times the factor, which is 1 more than the number of hunters. Without somebody who sees the player there is no
  // danger at all.
  constexpr auto sees = EnemyMode::Charge;
  constexpr auto aims = EnemyMode::Aim;
  constexpr auto follows = EnemyMode::Navigate;
  for (const auto& safe : {pickUp({}), pickUp({sees}, 0), pickUp({aims}), pickUp({follows}), pickUp({aims, follows})}) {
    EXPECT_EQ(safe.points(), 0);
    EXPECT_TRUE(safe.summary(0).feats.empty());
    EXPECT_EQ(safe.summary(0).flexibility, 500) << "The weapon counts anyway";
  }
  for (const auto& hunters : {std::vector{sees}, std::vector{sees, sees}, std::vector{aims, sees}, std::vector{follows, sees}}) {
    const auto score = pickUp(hunters);
    EXPECT_EQ(score.points(), 60 * (1 + static_cast<i32>(hunters.size())));
    EXPECT_EQ(score.summary(0).feats, std::vector{Feat{Feat::Kind::DangerousPickup}});
  }
}

TEST_F(GameTest, BannersFollowTheMission) {
  GameRun run(rooms / "rmTrainstationEntrance.room");
  EXPECT_EQ(run.player().hud().title(), chapterText(Chapter::Metro).street);
  EXPECT_TRUE(run.player().hud().bannerText().empty());
  startTrial(run, RunTrial::Stairs);
  for (i32 tick = 0; tick < 30; ++tick) run.step({.movement = {0, -1}});
  EXPECT_TRUE(run.player().hud().bannerText().empty());
  run.step({.movement = {1, 0}, .attackPressed = true});
  EXPECT_EQ(run.player().hud().bannerText(), texts().hud->stage_clear);
  for (i32 tick = 0; tick < 80; ++tick) run.step({});
  EXPECT_TRUE(run.player().hud().bannerText().empty()) << "The banner appears once";

  GameRun alley(rooms / "rmAlley.room");
  startTrial(alley, RunTrial::Alley);
  alley.step({.attackPressed = true});
  for (i32 tick = 0; tick < 12; ++tick) alley.step({});
  auto state = alley.player().state();
  state.enemies.front().knockedOut = true;
  state.enemies.front().recovery = 500;
  RoomSession fight(alley.room(), state.enemies.front().position, state);
  EXPECT_EQ(fight.cursorAction(), CursorAction::Execute);
  fight.step({.executePressed = true});
  ASSERT_TRUE(fight.executing());
  for (i32 tick = 0; tick < 200 && fight.executing(); ++tick) fight.step({.attackPressed = true});
  EXPECT_EQ(fight.hud().bannerText(), texts().hud->chapter_clear);
  EXPECT_EQ(fight.hud().prompt(), texts().hud->go_to_car);
}

TEST_F(GameTest, HintsAndPromptsMatchTheSituation) {
  const auto room = loadRoom(rooms / "rmTrainstationEntrance.room");
  const auto hint = [](RoomSession player) {
    player.step({});
    return std::string(player.hud().hint());
  };
  EXPECT_EQ(hint(RoomSession(room, room.spawn)), texts().hud->hint_aim);
  EXPECT_EQ(hint(makeCombatTrial(room, CombatTrial::Pickup, WeaponKind::Bat)), texts().hud->hint_take);
  EXPECT_EQ(hint(makeCombatTrial(room, CombatTrial::Execution, WeaponKind::None)), texts().hud->hint_execute);
  EXPECT_EQ(makeCombatTrial(room, CombatTrial::Pickup, WeaponKind::Bat).cursorAction(), CursorAction::PickUp);
  EXPECT_EQ(RoomSession(room, room.spawn).cursorAction(), CursorAction::None);

  auto attack = makeAiTrial(room, AiTrial::MeleeAttack);
  for (i32 tick = 0; tick < 200 && !attack.dead(); ++tick) attack.step({});
  ASSERT_TRUE(attack.dead());
  attack.step({});
  EXPECT_EQ(attack.hud().scoreText(), texts().hud->dead);
  EXPECT_EQ(attack.hud().prompt(), texts().hud->restart);
  EXPECT_TRUE(attack.hud().hint().empty());
}

TEST_F(GameTest, TouchScreenKeepsItsSignsWhileTheRoomFadesOut) {
  // The player has no say while the picture fades, but the screen is still the same.
  GameRun run(rooms / "rmTrainstationEntrance.room");
  startTrial(run, RunTrial::Car);
  const auto& car = run.player().car();
  for (i32 tick = 0; tick < 200 && car.phase != CarPhase::Departing; ++tick) run.step({.movement = {0, 1}, .assist = true});
  ASSERT_EQ(car.phase, CarPhase::Departing);
  for (i32 tick = 0; tick < 17; ++tick) {
    ASSERT_FALSE(run.step({.assist = true}));
    EXPECT_TRUE(run.player().hud().touch()) << "Step " << tick << " of the fade";
  }
}

TEST_F(GameTest, HintsNameTheButtonsOfAGamepad) {
  // scrScoreDrawStory names the left trigger, the left shoulder, A and Start when a gamepad plays.
  const Settings settings;
  EXPECT_EQ(withKeys(texts().hud->hint_take, settings), "[RIGHT MOUSE] TO TAKE WEAPON");
  EXPECT_EQ(withKeys(texts().hud->hint_take, settings, PadBrand::Xbox), "[LT] TO TAKE WEAPON");
  EXPECT_EQ(withKeys(texts().hud->hint_throw, settings, PadBrand::Xbox), "[LT] TO THROW WEAPON");
  EXPECT_EQ(withKeys(texts().hud->hint_execute, settings, PadBrand::Xbox), "[A] FOR GROUND KILLS");
  EXPECT_EQ(withKeys(texts().hud->hint_aim, settings, PadBrand::Xbox), "[LB] TO AIM");
  EXPECT_EQ(withKeys(texts().hud->restart, settings, PadBrand::Xbox), "START TO RESTART!");
  EXPECT_EQ(withKeys("{take} {look} {execute} {lock} {restart}", settings, PadBrand::PlayStation), "L2 L1 X R3 OPTIONS");
  EXPECT_EQ(withKeys("{take} {look} {execute} {lock} {restart}", settings, PadBrand::Nintendo), "ZL L B RS +");
  EXPECT_EQ(withKeys(texts().results->gamepad_prompt, settings, PadBrand::Xbox), "A CONTINUE     X REPLAY");
  EXPECT_EQ(withKeys(texts().results->gamepad_prompt, settings, PadBrand::PlayStation), "X CONTINUE     SQUARE REPLAY");
  EXPECT_EQ(withKeys(texts().results->gamepad_prompt, settings, PadBrand::Nintendo), "A CONTINUE     Y REPLAY");

  // The player has no say while the picture fades, but the gamepad is still in his hands.
  GameRun run(rooms / "rmTrainstationEntrance.room");
  startTrial(run, RunTrial::Car);
  const auto& car = run.player().car();
  for (i32 tick = 0; tick < 200 && car.phase != CarPhase::Departing; ++tick) run.step({.movement = {0, 1}, .pad = PadBrand::Xbox});
  ASSERT_EQ(car.phase, CarPhase::Departing);
  EXPECT_TRUE(run.player().hud().pad());
  for (i32 tick = 0; tick < 17; ++tick) {
    ASSERT_FALSE(run.step({.pad = PadBrand::Xbox}));
    EXPECT_TRUE(run.player().hud().pad()) << "Step " << tick << " of the fade";
  }
}

TEST_F(GameTest, TouchScreenShowsTheRoundsAtItsButtons) {
  const auto room = loadRoom(rooms / "rmTrainstationEntrance.room");
  auto state = RoomSession(room, room.spawn).state();
  RoomSession player(room, room.spawn, std::move(state), {.weapon = WeaponKind::Rifle, .ammo = 20});
  for (i32 tick = 0; tick < 12; ++tick) player.step({.assist = true});
  EXPECT_TRUE(player.hud().prompt().empty()) << "A thumb walks where the sign lies";
  EXPECT_EQ(player.hud().rounds(), "20/24rnds");
  player.step({});
  EXPECT_EQ(player.hud().prompt(), "20/24rnds") << "A mouse has the sign again";

  auto attack = makeAiTrial(room, AiTrial::MeleeAttack);
  for (i32 tick = 0; tick < 200 && !attack.dead(); ++tick) attack.step({.assist = true});
  ASSERT_TRUE(attack.dead());
  attack.step({.assist = true});
  EXPECT_EQ(attack.hud().prompt(), texts().hud->tap_to_restart) << "There may be no key to press";
  EXPECT_TRUE(attack.hud().rounds().empty());
}

TEST_F(GameTest, InterfaceStaysInsideEveryView) {
  const auto room = loadRoom(rooms / "rmTrainstationEntrance.room");
  auto player = makeAiTrial(room, AiTrial::MeleeAttack);
  for (i32 tick = 0; tick < 300; ++tick) player.step({});
  for (const glm::vec2 view : {glm::vec2(480, 270), glm::vec2(700, 270), glm::vec2(480, 600)}) {
    std::vector<SpriteDraw> draws;
    player.appendHudDraws(draws, view, glm::vec2(0));
    ASSERT_FALSE(draws.empty());
    for (const auto& draw : draws) {
      EXPECT_GE(draw.position.x, -1);
      EXPECT_GE(draw.position.y, -1);
      EXPECT_LE(draw.position.x, view.x + 1);
      EXPECT_LE(draw.position.y, view.y + 1);
    }
    const auto& crosshair = draws.back();
    EXPECT_TRUE(crosshair.texture.filename().string().starts_with("sprCursor_"));
    EXPECT_LT(glm::distance(crosshair.position, viewOffset(player, player.position()) + view * 0.5F), 0.01F);
  }
}

TEST_F(GameTest, CrosshairGlowsUntilItLocksOn) {
  // objEffector draws the crosshair white and additive. scrLockInEffectStep makes it red and plain while it holds an
  // enemy in a fight, and white again once the player is dead.
  const auto room = loadRoom(rooms / "rmTrainstationEntrance.room");
  auto player = makeAiTrial(room, AiTrial::MeleeAttack);
  constexpr glm::vec2 view{480, 270};
  const auto crosshair = [&] {
    std::vector<SpriteDraw> draws;
    const auto look = cursorOver(player, player.state().enemies.front().position);
    player.appendHudDraws(draws, view, look);
    return draws.back();
  };
  const auto look = [&] { return cursorOver(player, player.state().enemies.front().position); };
  player.step({.look = look()});
  const auto free = crosshair();
  ASSERT_TRUE(free.texture.filename().string().starts_with("sprCursor_"));
  EXPECT_TRUE(free.additive);
  player.step({.look = look(), .lockPressed = true});
  ASSERT_TRUE(player.lockedEnemy());
  const auto held = crosshair();
  EXPECT_FALSE(held.additive);
  EXPECT_NE(held.color, free.color);
  for (i32 tick = 0; tick < 200 && !player.dead(); ++tick) player.step({.look = look()});
  ASSERT_TRUE(player.dead());
  const auto dead = crosshair();
  EXPECT_TRUE(dead.additive) << "Nobody fights any more";
  EXPECT_EQ(dead.color, free.color);
}

TEST_F(GameTest, RoundsStandOnTheSignOfAMission) {
  const auto room = loadRoom(rooms / "rmTrainstationEntrance.room");
  auto state = RoomSession(room, room.spawn).state();
  RoomSession player(room, room.spawn, std::move(state), {.weapon = WeaponKind::Rifle, .ammo = 20});
  const auto white = [&] {
    std::vector<SpriteDraw> draws;
    player.appendHudDraws(draws, {480, 270}, std::nullopt);
    return std::ranges::any_of(draws, [](const SpriteDraw& draw) { return draw.texture.filename() == "fntScoreUpdate" && draw.color == 0xffffffff; });
  };
  for (i32 tick = 0; tick < 12; ++tick) player.step({});
  EXPECT_EQ(player.hud().prompt(), "20/24rnds");
  EXPECT_FALSE(white()) << "Nothing has changed the score";
  // The player drops the gun.
  player.step({.secondaryPressed = true, .secondaryHeld = true});
  player.step({.secondaryReleased = true});
  EXPECT_TRUE(player.inventory().unarmed());
  EXPECT_EQ(player.hud().prompt(), texts().hud->no_gun);
  for (i32 tick = 0; tick < 60; ++tick) player.step({});
  EXPECT_EQ(player.hud().prompt(), "") << "The sign has left the view";

  auto strike = makeCombatTrial(room, CombatTrial::Strike, WeaponKind::Bat);
  for (i32 tick = 0; tick < 10; ++tick) strike.step({.attackPressed = tick == 0});
  player = std::move(strike);
  EXPECT_TRUE(white()) << "The number rises in white";
}

}
}
