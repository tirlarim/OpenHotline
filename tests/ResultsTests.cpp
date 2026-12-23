#include "TestSupport.hpp"
#include "scene/Alley.hpp"
#include "scene/EnemyRules.hpp"

namespace oh::test {
namespace {

bool depositing(const RoomSession& player) {
  const auto& encounter = findScene<AlleyScene>(player.state().scenes)->encounter;
  return encounter && encounter->depositing();
}

TEST_F(GameTest, ResultsCountStationKillsAndTheActualAlleyExecutionOnce) {
  GameRun run(rooms / "rmTrainstationEntrance.room");
  startTrial(run, RunTrial::Car);
  auto station = run.player().state();
  MissionScore score;
  score.pickUp(WeaponKind::Club);
  i32 stationKills = 0;
  for (auto& enemy : station.enemies) {
    if (!enemy.active) continue;
    finishEnemy(enemy, {.weapon = WeaponKind::Bat}, station, score);
    ++stationKills;
  }
  ASSERT_GT(stationKills, 0);
  run.setTrial(RoomSession(run.room(), run.player().position(), std::move(station),
                           {.briefcase = true}, 270, std::move(score)));
  for (i32 tick = 0; tick < 150 && !findArt<AlleyArt>(run.room().scenes); ++tick) run.step({.movement = {0, 1}});
  ASSERT_TRUE(findArt<AlleyArt>(run.room().scenes));

  walkTo(run, {0, 1}, 205);
  walkTo(run, {-1, 0}, 52);
  walkTo(run, {0, 1}, 391);
  walkTo(run, {1, 0}, 420);
  walkTo(run, {0, -1}, 288);
  run.step({.attackPressed = true});
  for (i32 tick = 0; tick < 15; ++tick) run.step({});
  run.retry();
  ASSERT_EQ(run.player().state().enemies.size(), 1u);
  ASSERT_FALSE(run.player().carReady());
  EXPECT_EQ(run.player().score().summary(0).kills.defeated, stationKills);
  EXPECT_GT(run.player().score().summary(0).combos, 0);
  const auto& room = run.room();
  RoomSession fight(room, {52, 325}, run.player().state(), {}, 90, run.player().score());
  fight.step({.attackPressed = true});
  fight.step({.executePressed = true});
  ASSERT_TRUE(fight.executing());
  for (i32 tick = 0; tick < 65 && fight.executing(); ++tick) fight.step({.attackPressed = true});
  ASSERT_TRUE(fight.carReady());
  run.setTrial(std::move(fight));

  i32 previousTotal = 0;
  for (i32 repeat = 0; repeat < 2; ++repeat) {
    for (i32 tick = 0; tick < 60 && run.player().position().y > 214; ++tick) {
      run.step({.movement = {0, -1}});
    }
    for (i32 tick = 0; tick < 55 && run.player().position().x < 145; ++tick) {
      run.step({.movement = {1, 0}});
    }
    for (i32 tick = 0; tick < 165 && !run.results(); ++tick) run.step({.movement = {0, -1}});
    ASSERT_TRUE(run.results());
    const auto& summary = run.results()->summary;
    EXPECT_EQ(summary.kills.defeated, stationKills + 1);
    EXPECT_EQ(summary.kills.points, stationKills * 600 + 200);
    EXPECT_EQ(summary.flexibility, 500);
    EXPECT_GT(summary.mobility, 0);
    if (repeat > 0) EXPECT_EQ(summary.total(), previousTotal);
    previousTotal = summary.total();
    run.retry();
  }
}

TEST_F(GameTest, ArmedMeleeScoresAlertedEnemiesBeforeReplacingTheVictim) {
  const auto room = loadRoom(rooms / "rmTrainstationEntrance.room");
  const auto trial = makeCombatTrial(room, CombatTrial::Strike, WeaponKind::Bat);
  auto state = trial.state();
  state.enemies.front().mode = EnemyMode::Charge;
  auto& witness = state.enemies.back();
  witness.active = true;
  witness.mode = EnemyMode::Navigate;
  witness.kind = EnemyKind::Unarmed;
  witness.weapon = WeaponKind::None;
  RoomSession player(room, trial.position(), std::move(state), trial.inventory());
  player.step({.attackPressed = true});
  const auto summary = player.score().summary(0);
  EXPECT_EQ(summary.kills.defeated, 1);
  EXPECT_EQ(summary.kills.points, 200);
  EXPECT_EQ(summary.boldness, 400) << "The victim himself doubles the factor, and a man without a weapon adds nothing";
  EXPECT_EQ(summary.feats, std::vector{Feat{Feat::Kind::Exposure}});
}

TEST(ResultsTest, TheFactorIsOneMoreThanTheHunters) {
  RoomState state;
  EXPECT_EQ(exposureFactor(state), 1);
  const auto add = [&](EnemyKind kind, WeaponKind weapon, EnemyMode mode) -> EnemyState& {
    auto& enemy = state.enemies.emplace_back(spawnEnemy({kind, {0, 0}}, state.random));
    enemy.weapon = weapon;
    enemy.mode = mode;
    return enemy;
  };
  add(EnemyKind::Stationary, WeaponKind::Club, EnemyMode::Standby);
  add(EnemyKind::Unarmed, WeaponKind::None, EnemyMode::Charge);
  EXPECT_FALSE(playerSeen(state));
  EXPECT_EQ(exposureFactor(state), 1);
  add(EnemyKind::Stationary, WeaponKind::Club, EnemyMode::Charge);
  EXPECT_EQ(exposureFactor(state), 2);
  add(EnemyKind::Gunman, WeaponKind::Rifle, EnemyMode::Aim).knockedOut = true;
  EXPECT_EQ(exposureFactor(state), 2);
  state.enemies.back().knockedOut = false;
  EXPECT_EQ(exposureFactor(state), 3);
  add(EnemyKind::Dog, WeaponKind::None, EnemyMode::Patrol);
  EXPECT_EQ(exposureFactor(state), 3);
  state.enemies.back().mode = EnemyMode::Charge;
  EXPECT_EQ(exposureFactor(state), 4);
}

TEST(ResultsTest, BrutesAndTheChiefSeeThePlayerButDoNotRaiseTheFactor) {
  for (const auto kind : {EnemyKind::Brute, EnemyKind::Chief}) {
    for (const bool police : {false, true}) {
      RoomState state;
      auto& enemy = state.enemies.emplace_back(spawnEnemy({.kind = kind, .position = {0, 0}, .police = police}, state.random));
      enemy.mode = EnemyMode::Charge;
      EXPECT_TRUE(playerSeen(state));
      EXPECT_EQ(exposureFactor(state), 1);
    }
  }
}

TEST_F(GameTest, EverybodyWhoFallsInOneStepHasTheSameFactor) {
  const auto room = loadRoom(rooms / "rmTrainstationEntrance.room");
  // Two armed men hunt the player, so the factor is 3 for both of them, although the first one falls before the second one.
  constexpr i32 factor = 3;
  const auto pair = [&](RoomState state, glm::vec2 place, glm::vec2 apart) {
    for (usize index = 0; index < 2; ++index) {
      auto& enemy = state.enemies[index];
      enemy = spawnEnemy({EnemyKind::Stationary, place + static_cast<f32>(index) * apart, 0}, state.random);
      enemy.weapon = WeaponKind::Club;
      enemy.mode = EnemyMode::Charge;
    }
    return state;
  };
  const auto expectBoth = [](const MissionScore& score, i32 kill, i32 boldness, const std::vector<Feat>& feats) {
    EXPECT_EQ(score.summary(0).kills.points, 2 * kill);
    EXPECT_EQ(score.summary(0).boldness, 2 * boldness);
    EXPECT_EQ(score.summary(0).feats, feats);
  };
  const std::vector exposures(2, Feat{Feat::Kind::DoubleExposure});
  const auto trial = makeCombatTrial(room, CombatTrial::Strike, WeaponKind::Bat);
  const auto place = trial.position() + glm::vec2(24, -4);
  {
    SCOPED_TRACE("blow");
    auto state = pair(trial.state(), place, {0, 8});
    MissionScore score;
    playerMelee(room, trial.position(), 0, trial.inventory(), state, score);
    expectBoth(score, 200, 200 * factor, exposures);
  }
  {
    SCOPED_TRACE("blast");
    auto state = pair(trial.state(), place, {0, 40});
    state.sureShots = true;
    for (usize index = 0; index < 2; ++index) {
      const auto body = state.enemies[index].position;
      state.bullets.push_back({.position = body, .previous = body, .origin = body, .direction = 0, .speed = 16});
    }
    MissionScore score;
    stepBullets(room, std::nullopt, state, score);
    expectBoth(score, 100, 80 * factor, exposures);
  }
  {
    SCOPED_TRACE("throw");
    auto state = pair(trial.state(), place, {0, 8});
    state.deadlyThrows = true;
    state.weapons = {{WeaponKind::Bat, place - glm::vec2(12, 0), 0, 8, 0, 1, 1, 0}};
    MissionScore score;
    stepWeapons({room, room.geometry(state), state.doors}, state, score);
    expectBoth(score, 300, 500 * factor, {});
  }
  {
    SCOPED_TRACE("door");
    const auto index = doorAt(room, {288, 357});
    const auto slam = makeDoorTrial(room, index, DoorTrial::PlayerSlam);
    const auto behind = std::ranges::find(slam.state().enemies, true, &EnemyState::active)->position;
    auto state = pair(slam.state(), behind + glm::vec2(-4, 10), {8, 0});
    state.doors[index].swingSpeed = 7;
    state.doors[index].swinger = DoorState::Swinger::Player;
    MissionScore score;
    stepEnemies(room, slam.position(), state, score);
    expectBoth(score, 0, 180 + 300 * factor, std::vector(2, Feat{Feat::Kind::DoorSlam}));
  }
}

TEST_F(GameTest, EveryVictimOfAShotHasHisOwnFeats) {
  using Kind = Feat::Kind;
  struct Victim {
    EnemyKind kind;
    bool police;
    std::vector<Feat> feats;
    // The points of the kill and the boldness for each factor. A brute, an inspector and the chief survive the bullet.
    i32 kill;
    i32 perFactor;
    i32 flash;
  };
  // Another man hunts the player, so the factor is 2. A kill flashes for 12 steps and 4 times the factor, a feat for 12.
  constexpr i32 factor = 2;
  const std::vector<Feat> all{{Kind::SneakyShot}, {Kind::SharpShooter}, {Kind::Exposure}};
  const std::vector<Feat> none;
  const std::vector victims{
      Victim{EnemyKind::Stationary, false, all, 100, 80, 20}, Victim{EnemyKind::Unarmed, false, all, 100, 40, 20},
      Victim{EnemyKind::Ambusher, false, all, 120, 80, 20}, Victim{EnemyKind::Dog, false, {{Kind::SharpShooter}, {Kind::Exposure}}, 120, 200, 20},
      Victim{EnemyKind::Brute, false, {{Kind::SneakyShot}, {Kind::SharpShooter}}, 0, 0, 12}, Victim{EnemyKind::Brute, true, {{Kind::SharpShooter}}, 0, 0, 12},
      Victim{EnemyKind::Chief, false, none, 0, 0, 0}, Victim{EnemyKind::Sentry, true, none, 120, 80, 0},
      Victim{EnemyKind::Unarmed, true, none, 120, 40, 0}, Victim{EnemyKind::Waiter, false, none, 120, 80, 0},
      Victim{EnemyKind::EatingGuest, false, none, 120, 80, 0}, Victim{EnemyKind::CallingGuest, false, none, 120, 80, 0},
      Victim{EnemyKind::ToiletGuest, false, none, 120, 80, 0}};
  const auto room = loadRoom(rooms / "rmPoliceHQFloor1.room");
  constexpr glm::vec2 place{276, 440};
  for (const auto& victim : victims) {
    SCOPED_TRACE(testing::Message() << "kind " << static_cast<i32>(victim.kind) << ", police " << victim.police);
    auto state = RoomSession(room, room.spawn).state();
    for (auto& enemy : state.enemies) enemy.active = false;
    auto& target = state.enemies[0];
    target = spawnEnemy({.kind = victim.kind, .position = place, .direction = 0, .police = victim.police}, state.random);
    if (victim.kind == EnemyKind::Stationary) target.weapon = WeaponKind::Club;
    // An ambusher stands up behind his barricade.
    if (victim.kind == EnemyKind::Ambusher) target.frame = 0;
    state.enemies[1] = spawnEnemy({.kind = EnemyKind::Sentry, .position = place - glm::vec2(0, 80), .direction = 0, .police = true}, state.random);
    state.enemies[1].mode = EnemyMode::Charge;
    state.sureShots = true;
    // It comes from far away and through a thin wall.
    state.bullets = {{.position = place, .previous = place, .origin = place + glm::vec2(200, 0), .direction = 180, .speed = 16, .entry = place}};
    MissionScore score;
    stepBullets(room, std::nullopt, state, score);
    const auto results = score.summary(0);
    EXPECT_TRUE(state.bullets.empty());
    EXPECT_EQ(state.enemies[0].corpse.has_value(), victim.kill > 0);
    EXPECT_EQ(results.feats, victim.feats);
    EXPECT_EQ(results.kills.points, victim.kill);
    EXPECT_EQ(results.boldness, victim.perFactor * factor);
    EXPECT_EQ(state.effects.flash, victim.flash);
  }
}

TEST_F(GameTest, FeatFlashesAlsoIfTheVictimSurvives) {
  const auto room = loadRoom(rooms / "rmTrainstationEntrance.room");
  const auto trial = makeCombatTrial(room, CombatTrial::Strike, WeaponKind::Bat);
  const auto shoot = [&](f32 distance, bool throughWall) {
    // One in four survives the first bullet.
    for (u32 seed = 0; seed < 100; ++seed) {
      auto state = trial.state();
      state.random.seed(seed);
      const auto place = state.enemies.front().position;
      state.bullets = {{.position = place, .previous = place, .origin = place + glm::vec2(distance, 0), .direction = 180, .speed = 16}};
      if (throughWall) state.bullets.front().entry = place;
      MissionScore score;
      stepBullets(room, std::nullopt, state, score);
      if (state.enemies.front().corpse) continue;
      EXPECT_TRUE(state.enemies.front().wounded);
      EXPECT_EQ(score.points(), 0);
      return std::pair{state.effects.flash, score.summary(0).feats};
    }
    throw RuntimeError("Nobody survives a bullet");
  };
  using Feats = std::vector<Feat>;
  EXPECT_EQ(shoot(100, false), std::pair(0, Feats{}));
  EXPECT_EQ(shoot(200, false), std::pair(12, Feats{{Feat::Kind::SharpShooter}}));
  EXPECT_EQ(shoot(100, true), std::pair(12, Feats{{Feat::Kind::SneakyShot}}));
}

TEST_F(GameTest, FeatWithoutPointsKeepsTheColorOfTheCombo) {
  const auto room = loadRoom(rooms / "rmTrainstationEntrance.room");
  auto state = makeCombatTrial(room, CombatTrial::Strike, WeaponKind::Bat).state();
  const auto place = state.enemies.front().position;
  // A brute survives a single bullet always.
  state.enemies.front() = spawnEnemy({EnemyKind::Brute, place, 0}, state.random);
  flashBackground(state.effects, 40, true);
  state.bullets = {{.position = place, .previous = place, .origin = place + glm::vec2(200, 0), .direction = 180, .speed = 16}};
  MissionScore score;
  stepBullets(room, std::nullopt, state, score);
  EXPECT_EQ(score.summary(0).feats, (std::vector<Feat>{{Feat::Kind::SharpShooter}}));
  EXPECT_EQ(state.effects.flash, 40);
  EXPECT_TRUE(state.effects.comboFlash);
}

TEST(ResultsTest, EveryAwardGrowsWithTheFactor) {
  // The points of the kill, the boldness that is always the same, and the boldness that the factor multiplies. The gun
  // kills are for three bullets.
  struct Formula {
    CombatAward award;
    i32 kill;
    i32 boldness;
    i32 perFactor;
  };
  constexpr std::array formulas{
      Formula{CombatAward::MeleeKillArmedEnemy, 200, 0, 200}, Formula{CombatAward::MeleeKillUnarmedEnemy, 100, 0, 100},
      Formula{CombatAward::PunchExecution, 200, 0, 400}, Formula{CombatAward::WeaponExecution, 600, 0, 400},
      Formula{CombatAward::DrillExecution, 600, 0, 500}, Formula{CombatAward::HoboBatExecution, 600, 0, 400},
      Formula{CombatAward::SplinterExecution, 200, 800, 400}, Formula{CombatAward::ThroatExecution, 200, 0, 400},
      Formula{CombatAward::MercyKill, 800, 0, 400}, Formula{CombatAward::PunchKnockout, 0, 200, 400},
      Formula{CombatAward::ThrowKnockout, 0, 0, 300}, Formula{CombatAward::ThrowKill, 300, 0, 500},
      Formula{CombatAward::DoorSlam, 0, 180, 300}, Formula{CombatAward::KnifeThrowKillUnarmedEnemy, 0, 0, 300},
      Formula{CombatAward::GunKillArmedEnemy, 100, 0, 80}, Formula{CombatAward::GunKillUnarmedEnemy, 100, 0, 40},
      Formula{CombatAward::AmbusherShot, 160, 0, 80}, Formula{CombatAward::PlainShot, 160, 0, 80},
      Formula{CombatAward::UnarmedPoliceShot, 160, 0, 40},
      Formula{CombatAward::DogShot, 160, 0, 200}, Formula{CombatAward::BruteShot, 560, 0, 150},
      // The factor multiplies the whole award here, so the boldness has everything above the first 2,060 points.
      Formula{CombatAward::ChiefShot, 2'060, -2'060, 2'060}};
  for (const auto& formula : formulas) {
    for (const i32 factor : {1, 2, 5}) {
      SCOPED_TRACE(testing::Message() << "award " << static_cast<i32>(formula.award) << ", factor " << factor);
      MissionScore score;
      score.record(formula.award, {0, 0}, factor, 3);
      const auto results = score.summary(0);
      EXPECT_EQ(results.kills.points, formula.kill);
      EXPECT_EQ(results.boldness, formula.boldness + formula.perFactor * factor);
      EXPECT_EQ(score.points(), results.kills.points + results.boldness);
    }
  }
}

TEST(ResultsTest, OneHunterIsAnExposure) {
  using Kind = Feat::Kind;
  const auto feats = [](CombatAward award, i32 hunters) {
    MissionScore score;
    score.record(award, {0, 0}, 1 + hunters);
    return score.summary(0).feats;
  };
  for (const auto award : {CombatAward::MeleeKillArmedEnemy, CombatAward::GunKillArmedEnemy, CombatAward::GunKillUnarmedEnemy, CombatAward::DogShot, CombatAward::AmbusherShot, CombatAward::BruteShot}) {
    SCOPED_TRACE(static_cast<i32>(award));
    EXPECT_TRUE(feats(award, 0).empty());
    EXPECT_EQ(feats(award, 1), std::vector{Feat{Kind::Exposure}});
    EXPECT_EQ(feats(award, 2), std::vector{Feat{Kind::DoubleExposure}});
    EXPECT_EQ(feats(award, 3), std::vector{Feat{Kind::TripleExposure}});
    EXPECT_EQ(feats(award, 4), std::vector{Feat{Kind::SevereExposure}});
    EXPECT_EQ(feats(award, 9), std::vector{Feat{Kind::SevereExposure}});
  }
}

TEST(ResultsTest, MetroParAndStrictGradeBoundaries) {
  EXPECT_EQ(MissionResults{}.parScore(), 13'000);
  const auto grade = [](i32 score) {
    return MissionResults{.kills = {0, score}, .elapsedSteps = 18'000}.grade();
  };
  EXPECT_EQ(grade(1'866), "F-");
  EXPECT_EQ(grade(1'867), "F");
  EXPECT_EQ(grade(5'600), "F");
  EXPECT_EQ(grade(5'601), "F+");
  EXPECT_EQ(grade(13'000), "D+");
  EXPECT_EQ(grade(13'066), "D+");
  EXPECT_EQ(grade(13'067), "C-");
  EXPECT_EQ(grade(22'400), "B");
  EXPECT_EQ(grade(22'401), "B+");
  EXPECT_EQ(grade(28'000), "A");
  EXPECT_EQ(grade(28'001), "A+");
}

TEST(ResultsTest, KnockoutExtendsAnExistingChainAndUnarmedKillsAddBoldness) {
  MissionScore score;
  score.record(CombatAward::MeleeKillArmedEnemy, {0, 0}, 2);
  for (i32 tick = 0; tick < 110; ++tick) score.advanceCombo();
  score.record(CombatAward::PunchKnockout, {2, 0}, 1);
  for (i32 tick = 0; tick < 40; ++tick) score.advanceCombo();
  score.record(CombatAward::MeleeKillUnarmedEnemy, {4, 0}, 1);
  for (i32 tick = 0; tick < 120; ++tick) score.advanceCombo();
  EXPECT_EQ(score.summary(18'001).combos, 0);
  score.advanceCombo();
  const auto results = score.summary(18'001);
  EXPECT_EQ(results.kills.defeated, 2);
  EXPECT_EQ(results.kills.points, 300);
  EXPECT_EQ(results.boldness, 400 + 600 + 100);
  EXPECT_EQ(results.combos, 1'100);
  EXPECT_EQ(results.mobility, 8);
  EXPECT_EQ(results.timeBonus(), 0);
  score.advanceCombo();
  EXPECT_EQ(score.summary(18'001).combos, 1'100);
}

TEST_F(GameTest, ScorePreviewShowsKnownGmxBonusesWithoutChangingTheRun) {
  GameRun run(rooms / "rmTrainstationEntrance.room");
  startTrial(run, RunTrial::Score);
  ASSERT_TRUE(run.results());
  const auto& preview = run.results()->summary;
  EXPECT_EQ(preview.kills.defeated, 2);
  EXPECT_EQ(preview.kills.points, 800);
  EXPECT_EQ(preview.boldness, 2'180);
  EXPECT_EQ(preview.combos, 1'100);
  EXPECT_EQ(preview.timeBonus(), 8'400);
  EXPECT_EQ(preview.flexibility, 1'000);
  EXPECT_EQ(preview.mobility, 328);
  EXPECT_EQ(preview.special, 0);
  EXPECT_EQ(preview.total(), 13'808);
  EXPECT_EQ(preview.grade(), "C-");
  run.retry();
  EXPECT_FALSE(run.results());
  EXPECT_EQ(run.player().score().summary(0).kills.defeated, 0);
}

TEST_F(GameTest, RecordingPreviewReproducesTheScoreAndDetailsFromTheReference) {
  const auto scanlines = loadGmxScanlines(rooms);
  EXPECT_EQ(scanlines.gui.width, 480);
  EXPECT_EQ(scanlines.gui.height, 270);
  EXPECT_EQ(scanlines.tile.source.width, 32);
  EXPECT_EQ(scanlines.tile.source.height, 32);
  EXPECT_EQ(scanlines.tile.texture.filename(), "sprScanlines_0");

  GameRun run(rooms / "rmTrainstationEntrance.room");
  startTrial(run, RunTrial::Recording);
  ASSERT_TRUE(run.results());
  const auto& results = *run.results();
  EXPECT_TRUE(results.preview());
  EXPECT_EQ(run.fade(), 1);
  EXPECT_EQ(results.summary.categories(), (std::array{3400, 3180, 4300, 6655, 1500, 4382, 0}));
  EXPECT_EQ(results.summary.total(), 23'417);
  EXPECT_EQ(results.summary.grade(), "B+");
  EXPECT_EQ(results.summary.playStyle(), PlayStyle::ComboTrainee);
  EXPECT_EQ(results.pointsToNextWeapon(), 76'583);
  for (i32 tick = 0; tick < 900 && !results.canContinue(); ++tick) run.step({});
  ASSERT_TRUE(results.canContinue());
  const auto scoreScene = results.scene();
  EXPECT_TRUE(scoreScene.vignette);
  for (const auto name : {"sprHouse_", "sprPalmTrees_", "fntDate"}) {
    EXPECT_TRUE(std::ranges::any_of(scoreScene.draws, [&](const SpriteDraw& draw) {
      return draw.texture.filename().string().starts_with(name);
    }));
  }
  run.step({.attackPressed = true});
  for (i32 tick = 0; tick < 36; ++tick) run.step({});
  EXPECT_EQ(results.page(), ResultsPage::Details);
  EXPECT_EQ(run.progress().totalScore, 0);
}

TEST(ResultsTest, PlayStyleFollowsTheFeats) {
  using Kind = Feat::Kind;
  const auto style = [](std::vector<Feat> feats) {
    feats.push_back({Kind::SevereExposure});
    return MissionResults{.feats = std::move(feats)}.playStyle();
  };
  EXPECT_EQ(MissionResults{}.playStyle(), PlayStyle::InvisibleMan);
  EXPECT_EQ(style({}), PlayStyle::Generic);
  EXPECT_EQ(style(std::vector<Feat>(6, {Kind::Exposure})), PlayStyle::Exhibitionist);
  EXPECT_EQ(style(std::vector<Feat>(6, {Kind::Combo, 2})), PlayStyle::ComboBreaker);
  EXPECT_EQ(style(std::vector<Feat>(5, {Kind::DoorSlam})), PlayStyle::DoorMan);
  EXPECT_EQ(style(std::vector<Feat>(2, {Kind::MercyKill})), PlayStyle::Generic);
  EXPECT_EQ(style(std::vector<Feat>(3, {Kind::MercyKill})), PlayStyle::Chiropractor);
  EXPECT_EQ(style({{Kind::SneakyShot}}), PlayStyle::Generic);
  EXPECT_EQ(style({{Kind::SneakyShot}, {Kind::SneakyShot}}), PlayStyle::Coward);
  EXPECT_EQ(style(std::vector<Feat>(2, {Kind::SharpShooter})), PlayStyle::Generic);
  EXPECT_EQ(style(std::vector<Feat>(3, {Kind::SharpShooter})), PlayStyle::Marksman);
  EXPECT_EQ(style(std::vector<Feat>(6, {Kind::SharpShooter})), PlayStyle::Marksman);
  EXPECT_EQ(style(std::vector<Feat>(7, {Kind::SharpShooter})), PlayStyle::Coward) << "He never comes near";
  EXPECT_EQ(style(std::vector<Feat>(5, {Kind::Execution})), PlayStyle::Executioner);
  EXPECT_EQ(style(std::vector<Feat>(11, {Kind::Execution})), PlayStyle::Sadist);
  EXPECT_EQ(style({{Kind::Combo, 4}}), PlayStyle::ComboTrainee);
  EXPECT_EQ(style({{Kind::Combo, 7}, {Kind::Combo, 8}}), PlayStyle::ComboSpecialist);
  EXPECT_EQ(style({{Kind::Combo, 15}}), PlayStyle::ComboMaster);
  EXPECT_EQ(style({{Kind::Combo, 16}}), PlayStyle::ComboMaster) << "GMX finds 6x in 16x";
  EXPECT_EQ(style({{Kind::Combo, 24}}), PlayStyle::ComboMaster);

  // Several styles fit, and the order of the original decides.
  auto mixed = std::vector<Feat>(3, {Kind::SharpShooter});
  mixed.insert(mixed.end(), 2, {Kind::SneakyShot});
  EXPECT_EQ(style(mixed), PlayStyle::Coward);
  mixed.insert(mixed.end(), 3, {Kind::MercyKill});
  EXPECT_EQ(style(mixed), PlayStyle::Chiropractor);
  mixed.push_back({Kind::Combo, 4});
  EXPECT_EQ(style(mixed), PlayStyle::ComboTrainee);
  mixed.insert(mixed.end(), 11, {Kind::Execution});
  EXPECT_EQ(style(mixed), PlayStyle::Sadist);
  mixed.insert(mixed.end(), 4, {Kind::SharpShooter});
  EXPECT_EQ(style(mixed), PlayStyle::Coward);
}

TEST(ResultsTest, CountsRowsBeforeTheTotalAndAllowsHeldFastForward) {
  MissionResults summary{.kills = {1, 450}, .elapsedSteps = 18'000, .boldness = 351, .special = 23};
  EXPECT_FALSE(ResultsScreen(summary).step(false, true)) << "An early click must not open details";
  ResultsScreen results(summary);
  EXPECT_EQ(results.shownScores()[0], 0);
  for (i32 tick = 0; tick < 45; ++tick) results.step(false, false);
  EXPECT_EQ(results.shownScores()[0], 0);
  results.step(false, false);
  EXPECT_EQ(results.shownScores()[0], 100);
  for (i32 tick = 0; tick < 3; ++tick) results.step(false, false);
  EXPECT_EQ(results.shownScores()[0], 310);
  EXPECT_EQ(results.shownScores()[1], 0);

  for (i32 tick = 0; tick < 160 && !results.canContinue(); ++tick) EXPECT_FALSE(results.step(true, false));
  ASSERT_TRUE(results.canContinue());
  EXPECT_EQ(results.shownScores(), summary.categories());
  EXPECT_EQ(results.page(), ResultsPage::Score);
  EXPECT_TRUE(results.step(false, true));
  results.nextPage();
  EXPECT_EQ(results.page(), ResultsPage::Details);
  EXPECT_FALSE(results.step(false, true)) << "The grade must arrive before continuing";
}

TEST(ResultsTest, UnlocksUseGradeAndStrictCareerThresholds) {
  const auto result = [](i32 score) { return MissionResults{.kills = {1, score}, .elapsedSteps = 18'000}; };
  auto found = result(13'066);
  found.foundMasks = {earlMask};
  ResultsScreen finds(found, {.masks = 1U << earlMask | 1U});
  EXPECT_TRUE(finds.newMask()) << "A mask from the mission has a page without a good result";

  auto both = result(20'000);
  both.foundMasks = {earlMask};
  ResultsScreen screen(both, {.masks = 1U << earlMask | 1U});
  while (screen.page() != ResultsPage::Mask) {
    for (i32 tick = 0; tick < 600 && !screen.canContinue(); ++tick) screen.step(true, false);
    screen.nextPage();
  }
  screen.step(false, true);
  EXPECT_TRUE(screen.progress().masks.test(rasmusMask)) << "The mask of the chapter comes first";
  for (i32 tick = 0; tick < 60; ++tick) screen.step(false, false);
  EXPECT_FALSE(screen.step(false, true)) << "The second mask follows on the same page";
  EXPECT_TRUE(screen.step(false, true));
  screen.nextPage();
  EXPECT_EQ(screen.page(), ResultsPage::Complete);
  EXPECT_FALSE(ResultsScreen(result(13'066)).newMask());
  EXPECT_TRUE(ResultsScreen(result(13'067)).newMask());
  EXPECT_FALSE(ResultsScreen(result(40'000), {.masks = 0b11}).newMask());
  EXPECT_EQ(ResultsScreen(result(13'808), {.totalScore = 36'192}).newWeapons(), 0);
  EXPECT_EQ(ResultsScreen(result(13'808), {.totalScore = 36'193}).newWeapons(), 1);
  EXPECT_EQ(ResultsScreen(result(13'808), {.totalScore = 50'000}).newWeapons(), 1);
  EXPECT_EQ(ResultsScreen(result(50'001), {.totalScore = 50'000}).newWeapons(), 2);
  EXPECT_EQ(ResultsScreen(result(13'808), {.totalScore = 95'000, .weapons = 1}).weaponIndex(), 1);
  EXPECT_EQ(ResultsScreen(result(130'000), {.totalScore = 45'000}).newWeapons(), 2);
  EXPECT_EQ(ResultsScreen(result(13'808), {.totalScore = 175'000, .weapons = 2}).newWeapons(), 1) << "The third one follows after the next mission";
  EXPECT_FALSE(ResultsScreen(result(13'808), {.totalScore = 805'000, .weapons = 16}).pointsToNextWeapon());
}

TEST(ResultsTest, EveryNewWeaponFlashesWithItsSound) {
  // objWeaponUnlock plays sndSplashFace as each weapon shines: the first one when it has grown, the next ones at the
  // click that brings them. GMX plays the second sound twice in the same moment, once in the click and once in the Draw
  // event, which only makes it louder.
  ResultsScreen screen(MissionResults{.kills = {26, 50'001}, .elapsedSteps = 18'000}, {.totalScore = 50'000});
  ASSERT_EQ(screen.newWeapons(), 2);
  while (screen.page() != ResultsPage::Weapon) {
    for (i32 tick = 0; tick < 600 && !screen.canContinue(); ++tick) screen.step(true, false);
    if (screen.page() == ResultsPage::Mask) {
      screen.step(false, true);
      for (i32 tick = 0; tick < 600 && !screen.canContinue(); ++tick) screen.step(false, false);
    }
    screen.nextPage();
  }
  usize splashes = 0;
  const auto wait = [&](i32 steps) {
    for (i32 tick = 0; tick < steps; ++tick) {
      screen.step(false, false);
      splashes += static_cast<usize>(screen.splashes());
    }
  };
  screen.step(false, true);
  wait(60);
  EXPECT_EQ(splashes, 1u) << "The first weapon shines once it has grown";
  ASSERT_TRUE(screen.canContinue());
  EXPECT_FALSE(screen.step(false, true));
  splashes += static_cast<usize>(screen.splashes());
  wait(60);
  EXPECT_EQ(splashes, 2u) << "The second weapon shines at the click";
}

TEST_F(GameTest, UnlockPreviewRevealsMaskBeforeTheWeaponWithoutSavingProgress) {
  const GameProgress saved{.totalScore = 2'000, .chapters = {{{2'000, 2}}}};
  GameRun run(rooms / "rmTrainstationEntrance.room", saved);
  startTrial(run, RunTrial::Unlock);
  ASSERT_TRUE(run.results());
  const auto& results = *run.results();
  EXPECT_TRUE(results.preview());
  EXPECT_EQ(results.newWeapons(), 1);
  EXPECT_TRUE(results.newMask());
  EXPECT_EQ(results.progress().record(Chapter::Metro).highScore, 16'200);
  EXPECT_EQ(results.summary.playStyle(), PlayStyle::Generic);
  EXPECT_EQ(results.summary.feats.size(), 4u);

  // The bars above and below the picture start as white shades, which have to be subtracted to come out black.
  const auto expectStraightDarkShades = [&] {
    for (const auto& draw : results.scene(0, 1, {560, 270}).draws) {
      if (!draw.gradient || !draw.texture.empty()) continue;
      EXPECT_TRUE(draw.subtract);
      EXPECT_EQ(draw.slant, 0);
    }
  };
  const auto settle = [&] {
    for (i32 tick = 0; tick < 300 && (!results.canContinue() || run.fade() > 0); ++tick) {
      run.step({.attackHeld = true});
    }
    expectStraightDarkShades();
  };
  const auto advance = [&](ResultsPage destination) {
    run.step({.attackPressed = true});
    for (i32 tick = 0; tick < 36; ++tick) run.step({});
    EXPECT_EQ(results.page(), destination);
  };
  settle();
  advance(ResultsPage::Details);
  EXPECT_EQ(results.shownFeats(), 0u);
  settle();
  EXPECT_EQ(results.shownFeats(), 4u);
  advance(ResultsPage::Mask);
  settle();
  // The colors of the mask page fill the whole screen, without black bars above and below them.
  const auto expectFullScreenMaskPage = [&] {
    const glm::vec2 view{560, 270};
    const auto draws = results.scene(0, 1, view).draws;
    EXPECT_TRUE(std::ranges::any_of(draws, [&](const SpriteDraw& draw) {
      return draw.texture == solidTexture && draw.gradient && draw.position == glm::vec2(0, 0) && draw.scale == view;
    }));
    EXPECT_TRUE(std::ranges::none_of(draws, [](const SpriteDraw& draw) {
      return draw.texture == solidTexture && !draw.gradient && !draw.subtract && draw.color == 0xff000000;
    }));
  };
  expectFullScreenMaskPage();
  run.step({.attackPressed = true});
  EXPECT_TRUE(results.rewardRevealed());
  EXPECT_TRUE(results.progress().masks.test(rasmusMask));
  EXPECT_FALSE(results.canContinue());
  settle();
  expectFullScreenMaskPage();
  advance(ResultsPage::Weapon);
  settle();
  run.step({.attackPressed = true});
  EXPECT_TRUE(results.rewardRevealed());
  EXPECT_EQ(results.weaponIndex(), 0);
  EXPECT_EQ(results.progress().weapons, 1);
  EXPECT_FALSE(results.canContinue());
  usize splashes = 0;
  for (i32 tick = 0; tick < 60; ++tick) {
    run.step({});
    splashes += static_cast<usize>(std::ranges::count(run.sounds(), Sound::Splash));
  }
  EXPECT_EQ(splashes, 1u) << "The weapon flashes once";
  settle();
  advance(ResultsPage::Complete);
  EXPECT_TRUE(results.progress().record(Chapter::Metro).cleared);
  EXPECT_EQ(results.progress().totalScore, 58'808);
  EXPECT_EQ(run.progress(), saved);
  run.retry();
  EXPECT_FALSE(run.results());
  EXPECT_EQ(run.progress(), saved);
}

TEST_F(GameTest, NormalAlleyCompletionCommitsTheCareerRewardOnce) {
  const GameProgress before{.totalScore = 49'950};
  GameRun run(rooms / "rmAlley.room", before);
  walkTo(run, {0, 1}, 205);
  walkTo(run, {-1, 0}, 52);
  walkTo(run, {0, 1}, 391);
  walkTo(run, {1, 0}, 420);
  walkTo(run, {0, -1}, 288);
  run.step({.attackPressed = true});
  ASSERT_TRUE(depositing(run.player()));
  for (i32 tick = 0; tick < 15; ++tick) run.step({});
  finishConversation(run);
  walkTo(run, {0, 1}, 388);
  run.setInvulnerable(true);
  walkTo(run, {-1, 0}, 54);

  for (i32 tick = 0; tick < 140 && !run.player().state().enemies.front().knockedOut; ++tick) {
    run.step({.look = cursorOver(run.player(), run.player().state().enemies.front().position), .attackHeld = true});
  }
  ASSERT_TRUE(run.player().state().enemies.front().knockedOut);
  for (i32 tick = 0; tick < 30 && !run.player().executing(); ++tick) {
    const auto offset = run.player().state().enemies.front().position - run.player().position();
    run.step({.movement = offset, .executePressed = true});
  }
  ASSERT_TRUE(run.player().executing());
  for (i32 tick = 0; tick < 65 && run.player().executing(); ++tick) run.step({.attackPressed = true});
  ASSERT_TRUE(run.player().missionDone());

  walkTo(run, {0, -1}, 214);
  walkTo(run, {1, 0}, 145);
  for (i32 tick = 0; tick < 165 && !run.results(); ++tick) run.step({.movement = {0, -1}});
  ASSERT_TRUE(run.results());
  EXPECT_FALSE(run.results()->preview());
  EXPECT_EQ(run.results()->newWeapons(), 1);
  EXPECT_FALSE(run.results()->newMask());
  const auto score = run.results()->summary.total();
  EXPECT_EQ(run.progress(), before);
  for (i32 tick = 0; tick < 450 && run.results()->page() != ResultsPage::Complete; ++tick) {
    const auto advance = run.results()->canContinue() && run.fade() == 0;
    run.step({.attackHeld = true, .executePressed = advance});
  }
  ASSERT_EQ(run.results()->page(), ResultsPage::Complete);
  const auto complete = run.progress();
  EXPECT_EQ(complete.totalScore, 49'950 + score);
  EXPECT_EQ(complete.record(Chapter::Metro).highScore, score);
  EXPECT_EQ(complete.weapons, 1);
  EXPECT_TRUE(complete.record(Chapter::Metro).cleared);
  for (i32 tick = 0; tick < 60; ++tick) run.step({});
  run.retry();
  EXPECT_EQ(run.progress(), complete);
  EXPECT_FALSE(run.results());
  EXPECT_FALSE(findScene<AlleyScene>(run.player().state().scenes)->encounter) << "A saved mission must not replay from its last checkpoint";
  EXPECT_EQ(run.player().position(), run.room().spawn);
  EXPECT_TRUE(run.player().inventory().briefcase);
}

TEST_F(GameTest, ResetOutsideTheFirstRoomKeepsResultsAsAPreview) {
  const auto finish = [](GameRun& run) {
    startTrial(run, RunTrial::AlleyDeparture);
    for (i32 tick = 0; tick < 400 && !run.results(); ++tick) run.step({.movement = {0, -1}});
  };
  GameRun alley(rooms / "rmAlley.room");
  finish(alley);
  ASSERT_TRUE(alley.results());
  EXPECT_TRUE(alley.results()->preview());

  // Skip the station with the car trial, then reset in the alley.
  GameRun run(rooms / "rmTrainstationEntrance.room");
  startTrial(run, RunTrial::Car);
  for (i32 tick = 0; tick < 400 && !findArt<AlleyArt>(run.room().scenes); ++tick) run.step({.movement = {0, 1}});
  ASSERT_TRUE(findArt<AlleyArt>(run.room().scenes));
  EXPECT_TRUE(run.trial());
  run.resetRoom();
  EXPECT_TRUE(run.trial()) << "A partial mission must not reach the saved profile";

  GameRun first(rooms / "rmTrainstationEntrance.room");
  startTrial(first, RunTrial::Train);
  EXPECT_TRUE(first.trial());
  first.resetRoom();
  EXPECT_FALSE(first.trial());
  EXPECT_FALSE(first.player().inventory().briefcase);
  EXPECT_EQ(first.player().remainingEnemies(), first.room().enemies.size());
}

TEST(ResultsTest, EveryChapterHasItsOwnRecordParAndMask) {
  const GameProgress before{.totalScore = 10'000, .chapters = {{{20'000, 12, true}}}, .masks = 0b11};
  ResultsScreen results({.kills = {6, 9'000}, .elapsedSteps = 18'000, .chapter = Chapter::NoTalk}, before);
  EXPECT_EQ(results.summary.parScore(), 8'500);
  EXPECT_EQ(results.summary.grade(), "C-");
  EXPECT_TRUE(results.newMask());
  EXPECT_EQ(results.progress().record(Chapter::NoTalk).highScore, 9'000);
  EXPECT_EQ(results.progress().record(Chapter::Metro), before.record(Chapter::Metro));
  EXPECT_EQ(results.progress().totalScore, 19'000);
  EXPECT_TRUE(before.unlocked(1));
  EXPECT_FALSE(before.unlocked(2)) << "This port has no third chapter";
  EXPECT_FALSE(GameProgress{}.unlocked(1));
}

}
}
