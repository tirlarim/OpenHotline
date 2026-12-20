#include "TestSupport.hpp"
#include "scene/Angles.hpp"
#include "scene/Mask.hpp"

namespace oh::test {
namespace {

std::vector<SpriteDraw> playerDraws(const WalkSession& player) {
  std::vector<SpriteDraw> draws;
  player.appendPlayerDraws(draws);
  return draws;
}

// The point of the room where the center of a sprite is drawn.
glm::vec2 centerOf(const SpriteDraw& draw, glm::vec2 center) {
  const auto offset = (center - draw.origin) * draw.scale;
  return draw.position + directionVector(draw.rotation) * offset.x + directionVector(draw.rotation - 90) * offset.y;
}

TEST_F(MetroTest, MaskCoversTheHeadInEveryPose) {
  const auto room = loadWalkRoom(rooms / "rmTrainstationEntrance.room");
  const auto check = [](const WalkSession& player) {
    const auto draws = playerDraws(player);
    ASSERT_GE(draws.size(), 4u);
    const auto& mask = draws.back();
    const auto& shadow = draws[draws.size() - 2];
    EXPECT_EQ(mask.texture.filename(), "sprMasks_0") << "The player wears the mask of Richard";
    EXPECT_EQ(mask.color, 0xffffffff);
    EXPECT_EQ(shadow.color, 0x40000000u);
    EXPECT_EQ(mask.rotation, player.facing());
    EXPECT_EQ(mask.depth, draws[draws.size() - 3].depth);
  };
  check(WalkSession(room, room.spawn));
  check(WalkSession(room, room.spawn, std::nullopt, {.briefcase = true}));
  for (const auto weapon : {WeaponKind::None, WeaponKind::Club, WeaponKind::Pipe, WeaponKind::Bat, WeaponKind::Knife}) {
    SCOPED_TRACE(static_cast<i32>(weapon));
    auto strike = makeCombatTrial(room, CombatTrial::Strike, weapon);
    for (i32 tick = 0; tick < 12; ++tick) {
      strike.step({.look = glm::vec2(60, 0), .attackPressed = tick == 0});
      check(strike);
    }
    auto finish = makeCombatTrial(room, CombatTrial::Execution, weapon);
    finish.step({.executePressed = true});
    for (i32 tick = 0; tick < 200 && finish.executing(); ++tick) {
      check(finish);
      finish.step({.attackPressed = true});
    }
    EXPECT_FALSE(finish.executing());
  }
}

TEST_F(MetroTest, MaskTurnsAndMirrorsWithTheBody) {
  const auto room = loadWalkRoom(rooms / "rmTrainstationEntrance.room");
  constexpr glm::vec2 center{9, 8};
  auto player = makeCombatTrial(room, CombatTrial::Execution, WeaponKind::None);
  player.step({.executePressed = true});
  ASSERT_TRUE(player.executing());
  // The fist execution waits in frame 3, which holds the head ten pixels ahead of the body.
  const auto draws = playerDraws(player);
  const auto head = centerOf(draws.back(), center);
  const auto expected = player.position() + directionVector(player.facing()) * 10.0F;
  EXPECT_NEAR(head.x, expected.x, 0.01F);
  EXPECT_NEAR(head.y, expected.y, 0.01F);

  EXPECT_EQ(maskOffset(MaskPose::Swing, 0), glm::vec2(0, 2));
  EXPECT_EQ(maskOffset(MaskPose::KnifeExecution, 0), glm::vec2(8, 1));
  EXPECT_EQ(maskOffset(MaskPose::Punch, 50), glm::vec2(0, 0)) << "Frames past the table keep its last position";
}

TEST_F(MetroTest, MaskFliesOffOnDeathAndReturnsOnRetry) {
  WalkRun run(rooms / "rmTrainstationEntrance.room");
  run.setTrial(makeAiTrial(run.room(), AiTrial::MeleeAttack));
  for (i32 tick = 0; tick < 200 && !run.player().dead(); ++tick) run.step({});
  ASSERT_TRUE(run.player().dead());
  EXPECT_TRUE(playerDraws(run.player()).empty());

  const auto masks = [&] {
    std::vector<Effect> result;
    for (const auto& stain : run.player().state().effects.stains) {
      if (stain.sprite == EffectSprite::MaskFront || stain.sprite == EffectSprite::MaskBack) result.push_back(stain);
    }
    return result;
  };
  ASSERT_EQ(masks().size(), 1u);
  const auto thrown = masks().front();
  EXPECT_NEAR(glm::distance(thrown.position, run.player().position()), 24, 0.01F);
  for (i32 tick = 0; tick < 60; ++tick) run.step({});
  ASSERT_EQ(masks().size(), 1u) << "The mask stays on the floor";
  EXPECT_EQ(masks().front().speed, 0);
  EXPECT_GT(glm::distance(masks().front().position, thrown.position), 8);

  run.retry();
  EXPECT_TRUE(masks().empty());
  EXPECT_FALSE(playerDraws(run.player()).empty());
}

constexpr WalkInput confirm{.executePressed = true};
constexpr WalkInput nextMask{.movement = {0, 1}};

// Opens the menu, waits for it and returns to a neutral input.
void settle(WalkRun& run, i32 steps = 60) {
  for (i32 tick = 0; tick < steps; ++tick) run.step({});
}

TEST_F(MetroTest, MissionStartsWithTheMaskMenu) {
  WalkRun run(rooms / "rmTrainstationEntrance.room");
  run.startWithMaskMenu();
  ASSERT_TRUE(run.player().choosingMask());
  EXPECT_FALSE(run.player().masked());
  EXPECT_TRUE(run.player().hud().title().empty()) << "The title waits for the menu";
  const auto start = run.player().position();
  for (i32 tick = 0; tick < 60; ++tick) run.step({.movement = {1, 0}});
  EXPECT_EQ(run.player().position(), start) << "The player must not walk behind the menu";
  EXPECT_EQ(run.player().maskMenu()->name(), maskInfo(richardMask).name);

  run.step(confirm);
  EXPECT_FALSE(run.player().maskMenu()->choosing());
  i32 closing = 0;
  while (run.player().choosingMask() && closing < 300) {
    run.step({});
    ++closing;
  }
  EXPECT_LT(closing, 90);
  EXPECT_TRUE(run.player().masked());
  EXPECT_EQ(run.player().mask(), richardMask);
  EXPECT_EQ(run.player().hud().title(), chapterText(Chapter::Metro).street);
  for (i32 tick = 0; tick < 10; ++tick) run.step({.movement = {1, 0}});
  EXPECT_GT(run.player().position().x, start.x);
  run.retry();
  EXPECT_FALSE(run.player().choosingMask()) << "A retry keeps the mask";
  EXPECT_TRUE(run.player().masked());
}

TEST_F(MetroTest, MenuMovesOneMaskPerPressAndWraps) {
  WalkRun alley(rooms / "rmAlley.room");
  alley.startWithMaskMenu();
  EXPECT_FALSE(alley.player().choosingMask()) << "Only the station asks for a mask";

  MaskMenu menu({}, richardMask);
  for (i32 tick = 0; tick < 30; ++tick) EXPECT_FALSE(menu.step(0, false));
  // Holding a direction moves by one mask. The list wraps around.
  menu.step(-1, false);
  menu.step(-1, false);
  EXPECT_EQ(menu.selected(), maskCount - 1);
  menu.step(0, false);
  menu.step(1, false);
  EXPECT_EQ(menu.selected(), richardMask);
}

TEST_F(MetroTest, LockedMasksCannotBeChosenAndRasmusOpensWithProgress) {
  WalkRun locked(rooms / "rmTrainstationEntrance.room");
  locked.startWithMaskMenu();
  settle(locked);
  locked.step(nextMask);
  EXPECT_EQ(locked.player().maskMenu()->name(), texts().unavailable_mask);
  locked.step(confirm);
  EXPECT_TRUE(locked.player().maskMenu()->choosing());

  WalkRun run(rooms / "rmTrainstationEntrance.room", {.masks = 0b11});
  run.startWithMaskMenu();
  settle(run);
  run.step(nextMask);
  EXPECT_EQ(run.player().maskMenu()->name(), maskInfo(rasmusMask).name);
  run.step(confirm);
  settle(run, 120);
  ASSERT_FALSE(run.player().choosingMask());
  EXPECT_EQ(run.player().mask(), rasmusMask);
  EXPECT_EQ(run.progress().mask, rasmusMask) << "The choice is saved for the next start";
  EXPECT_EQ(playerDraws(run.player()).back().texture.filename(), "sprMasks_1");

  // The mask stays on between rooms and is the first choice of the next mission.
  startTrial(run, RunTrial::Car);
  bool alley = false;
  for (i32 tick = 0; tick < 400 && !alley; ++tick) alley = run.step({.movement = {0, 1}});
  ASSERT_TRUE(alley);
  EXPECT_EQ(run.player().mask(), rasmusMask);
  WalkRun again(rooms / "rmTrainstationEntrance.room", run.progress());
  again.startWithMaskMenu();
  EXPECT_EQ(again.player().maskMenu()->selected(), rasmusMask);
}

TEST_F(MetroTest, RasmusSeesTheHiddenLetter) {
  const auto room = loadWalkRoom(rooms / "rmTrainstationEntrance.room");
  ASSERT_TRUE(room.token);
  const auto frames = [&](i32 mask) {
    WalkSession player(room, room.spawn);
    player.wearMask(mask);
    std::set<std::string> seen;
    for (i32 tick = 0; tick < 30; ++tick) {
      player.step({});
      std::vector<SpriteDraw> draws;
      player.appendRoomDraws(draws, false);
      for (const auto& draw : draws) {
        const auto name = draw.texture.filename().string();
        if (name.starts_with("sprToken_")) seen.insert(name);
      }
    }
    return seen.size();
  };
  EXPECT_EQ(frames(richardMask), 1u);
  EXPECT_EQ(frames(rasmusMask), room.token->frames.size());
}

TEST_F(MetroTest, LetterIsTakenUpCloseAndStaysInTheProfile) {
  const auto path = rooms / "rmTrainstationEntrance.room";
  constexpr WalkInput press{.secondaryPressed = true, .secondaryHeld = true};
  constexpr WalkInput release{.secondaryReleased = true};
  const auto room = loadWalkRoom(path);
  ASSERT_TRUE(room.token);
  EXPECT_EQ(letterMessage(room.token->letter), "\"U\"");
  const auto letter = room.token->frames.front().position;
  EXPECT_FALSE(overlaps(room, letter)) << "The player must be able to reach it";
  for (const i32 mask : {richardMask, rasmusMask}) {
    auto far = movementSession(room, letter + glm::vec2(20, 0));
    far.wearMask(mask);
    far.step(press);
    far.step(release);
    EXPECT_FALSE(far.state().letterTaken) << "Rasmus sees the letter from afar but does not reach it";
    auto near = movementSession(room, letter + glm::vec2(6, 0));
    near.wearMask(mask);
    near.step(press);
    near.step(release);
    EXPECT_TRUE(near.state().letterTaken);
    EXPECT_EQ(std::ranges::count(near.state().sounds, Sound::Letter), 1);
    EXPECT_EQ(near.hud().bannerText(), "\"U\"");
    std::vector<SpriteDraw> draws;
    near.appendRoomDraws(draws, false);
    EXPECT_TRUE(std::ranges::none_of(draws, [](const SpriteDraw& draw) { return draw.texture.filename().string().starts_with("sprToken_"); }));
  }

  // A player with a weapon keeps it.
  WalkSession armed(room, letter, movementSession(room, letter).state(), {.weapon = WeaponKind::Bat});
  armed.step(press);
  armed.step(release);
  EXPECT_TRUE(armed.state().letterTaken);
  EXPECT_EQ(armed.inventory().weapon, WeaponKind::Bat);

  WalkRun trial(path);
  trial.setTrial(movementSession(trial.room(), letter));
  trial.step(press);
  trial.step(release);
  EXPECT_TRUE(trial.player().state().letterTaken);
  EXPECT_TRUE(trial.progress().letters.none()) << "Trials leave the profile alone";
  trial.retry();
  EXPECT_FALSE(trial.player().state().letterTaken);

  GameProgress found;
  found.letters.set(room.token->letter);
  WalkRun again(path, found);
  EXPECT_TRUE(again.player().state().letterTaken);
  again.restartMission();
  EXPECT_TRUE(again.player().state().letterTaken);
}

TEST_F(MetroTest, WalkToTheLetterAndKeepItAfterARetry) {
  WalkRun run(rooms / "rmTrainstationEntrance.room");
  run.setInvulnerable(true);
  const auto letter = run.room().token->frames.front().position;
  // Up the steps, through the hall to the left and down the platform.
  walkTo(run, {-1, 0}, 296);
  walkTo(run, {0, -1}, 340);
  walkTo(run, {-1, 0}, 227);
  walkTo(run, {0, -1}, 250);
  walkTo(run, {-1, 0}, 173);
  walkTo(run, {0, 1}, letter.y);
  ASSERT_LT(glm::distance(run.player().position(), letter), 8) << run.player().position().x << ' ' << run.player().position().y;
  run.step({.secondaryPressed = true, .secondaryHeld = true});
  run.step({.secondaryReleased = true});
  EXPECT_TRUE(run.progress().letters.test(13));
  run.retry();
  EXPECT_TRUE(run.player().state().letterTaken);
  EXPECT_TRUE(run.progress().letters.test(13));
}

TEST_F(MetroTest, TonyKillsWithOneBlow) {
  const auto room = loadWalkRoom(rooms / "rmTrainstationEntrance.room");
  const auto punch = [&](i32 mask, bool briefcase = false) {
    const auto trial = makeCombatTrial(room, CombatTrial::Strike, WeaponKind::None);
    WalkSession player(room, trial.position(), trial.state(), {.briefcase = briefcase}, trial.facing());
    player.wearMask(mask);
    for (i32 tick = 0; tick < 10; ++tick) player.step({.attackPressed = tick == 0});
    return player.state().enemies.front();
  };
  EXPECT_TRUE(punch(richardMask).knockedOut);
  EXPECT_TRUE(punch(tonyMask, true).knockedOut) << "The briefcase is not a fist";
  const auto killed = punch(tonyMask);
  EXPECT_TRUE(killed.corpse == EnemySprite::BackBlunt || killed.corpse == EnemySprite::FrontBlunt);

  for (const auto weapon : {WeaponKind::None, WeaponKind::Bat}) {
    SCOPED_TRACE(static_cast<i32>(weapon));
    auto finish = makeCombatTrial(room, CombatTrial::Execution, weapon);
    finish.wearMask(tonyMask);
    finish.step({.executePressed = true});
    i32 clicks = 0;
    for (i32 tick = 0; tick < 200 && finish.executing(); ++tick) {
      // One click only, after the pose is ready.
      finish.step({.attackPressed = tick == 20});
      clicks += tick == 20;
    }
    EXPECT_FALSE(finish.executing());
    EXPECT_EQ(clicks, 1);
    EXPECT_TRUE(finish.state().enemies.front().corpse);
  }
}

TEST_F(MetroTest, GrahamAndBrandonWalkFaster) {
  const auto room = loadWalkRoom(rooms / "rmTrainstationEntrance.room");
  const auto walked = [&](i32 mask) {
    auto player = movementSession(room, room.spawn);
    player.wearMask(mask);
    // The first steps only reach the full speed.
    walk(player, {-1, 0}, 10);
    const auto start = player.position().x;
    walk(player, {-1, 0}, 10);
    return start - player.position().x;
  };
  EXPECT_FLOAT_EQ(walked(richardMask), 30);
  EXPECT_FLOAT_EQ(walked(grahamMask), 35);
  EXPECT_FLOAT_EQ(walked(brandonMask), 40);
  for (const auto mask : {rickMask, brandonMask, charlieMask}) EXPECT_FALSE(room.maskSlipCovers[static_cast<usize>(mask)].empty());
}

// One bullet in four leaves an armed enemy standing, but not with the mask of Rick.
TEST_F(MetroTest, NobodySurvivesABulletOfRick) {
  const auto room = loadWalkRoom(rooms / "rmApartment2Upstairs.room");
  const auto survivors = [&](i32 mask) {
    i32 count = 0;
    for (u32 seed = 0; seed < 60; ++seed) {
      auto state = WalkSession(room, room.spawn).state();
      for (auto& enemy : state.enemies) enemy.active = false;
      const auto place = room.enemies.front().position;
      state.enemies.front() = spawnEnemy({EnemyKind::Stationary, place, 0}, state.random);
      state.random.seed(seed);
      state.bullets.push_back({place - glm::vec2(2, 0), place - glm::vec2(2, 0), place, 0, 2});
      WalkSession player(room, room.spawn, std::move(state));
      player.wearMask(mask);
      for (i32 tick = 0; tick < 3; ++tick) player.step({});
      count += !player.state().enemies.front().corpse.has_value();
    }
    return count;
  };
  EXPECT_GT(survivors(richardMask), 0);
  EXPECT_EQ(survivors(rickMask), 0);
}

// Somebody who stands sees Louie only from near. Whoever has seen him once looks as far as ever.
TEST_F(MetroTest, NobodySpotsLouieFromAfar) {
  const auto room = loadWalkRoom(rooms / "rmApartment2Upstairs.room");
  const auto noticed = [&](i32 mask, f32 distance, EnemyKind kind) {
    for (const auto side : {glm::vec2(1, 0), glm::vec2(-1, 0), glm::vec2(0, 1), glm::vec2(0, -1)}) {
      for (const auto& spawn : room.enemies) {
        auto state = WalkSession(room, room.spawn).state();
        for (auto& enemy : state.enemies) enemy.active = false;
        state.enemies.front() = spawnEnemy({kind, spawn.position, 0}, state.random);
        const auto place = spawn.position + distance * side;
        if (overlaps(room, place)) continue;
        WalkSession player(room, place, std::move(state));
        player.setInvulnerable(true);
        player.wearMask(mask);
        for (i32 tick = 0; tick < 60; ++tick) player.step({});
        if (player.state().enemies.front().alerted()) return true;
      }
    }
    return false;
  };
  EXPECT_TRUE(noticed(richardMask, 130, EnemyKind::Stationary));
  EXPECT_FALSE(noticed(louieMask, 130, EnemyKind::Stationary));
  EXPECT_TRUE(noticed(louieMask, 80, EnemyKind::Stationary));
}

TEST_F(MetroTest, NigelWalksToTheOtherSide) {
  const auto room = loadWalkRoom(rooms / "rmTrainstationEntrance.room");
  auto player = movementSession(room, room.spawn);
  player.wearMask(nigelMask);
  walk(player, {1, 0}, 10);
  EXPECT_LT(player.position().x, room.spawn.x);
  for (const auto mask : {louieMask, philMask, nigelMask}) EXPECT_FALSE(room.maskSlipCovers[static_cast<usize>(mask)].empty());

  // The stairs still take him the right way.
  const auto floor = loadWalkRoom(rooms / "rmApartment2Entrance.room");
  const auto& stairs = floor.stairs.front();
  auto climber = movementSession(floor, stairs.arrival);
  climber.wearMask(nigelMask);
  climber.takeStairs(0);
  for (i32 tick = 0; tick < 5; ++tick) climber.stepStairs();
  EXPECT_GT(glm::dot(climber.position() - stairs.arrival, stairs.direction), 5);
}

TEST_F(MetroTest, PhilHearsFrench) {
  for (const auto mask : {richardMask, philMask}) {
    WalkRun run(rooms / "rmMansionBalcony.room", {.masks = ~UnlockedMasks{}, .mask = mask});
    for (i32 tick = 0; tick < 600 && !run.player().talking(); ++tick) run.step({.movement = {0, -1}});
    ASSERT_TRUE(run.player().conversation());
    const auto& expected = mask == philMask ? texts().french->old_man : texts().speeches->old_man;
    EXPECT_EQ(run.player().conversation()->words().front(), expected.front());
  }
}

TEST_F(MetroTest, CharlieFindsNoGuns) {
  const auto room = loadWalkRoom(rooms / "rmApartment2Upstairs.room");
  for (u32 visit = 0; visit < 20; ++visit) {
    auto state = WalkSession(room, room.spawn).state();
    for (auto& weapon : state.weapons) {
      if (weapon.untouched) weapon.kind = static_cast<WeaponKind>(visit % 7);
    }
    state.random.seed(visit);
    WalkSession player(room, room.spawn, std::move(state));
    player.wearMask(charlieMask);
    EXPECT_TRUE(std::ranges::none_of(player.state().weapons, [](const WeaponDrop& weapon) { return weapon.untouched && isGun(weapon.kind); }));
  }
}

TEST_F(MetroTest, DennisStartsWithAKnife) {
  const auto start = [&](i32 mask) {
    WalkRun run(rooms / "rmApartment1Entrance.room", {.masks = 0b1111111, .mask = mask});
    run.startWithMaskMenu();
    for (i32 tick = 0; tick < 400 && run.player().choosingMask(); ++tick) run.step({.executePressed = tick > 60});
    EXPECT_EQ(run.player().mask(), mask);
    EXPECT_EQ(run.player().inventory().weapon, mask == dennisMask ? WeaponKind::Knife : WeaponKind::None);
    run.retry();
    EXPECT_EQ(run.player().inventory().weapon, mask == dennisMask ? WeaponKind::Knife : WeaponKind::None) << "He keeps it after a death";
  };
  start(richardMask);
  start(dennisMask);
}

TEST_F(MetroTest, JonesShowsMoreGoreButChangesNothingElse) {
  const auto room = loadWalkRoom(rooms / "rmTrainstationEntrance.room");
  const auto kill = [&](WeaponKind weapon, i32 mask) {
    auto player = makeCombatTrial(room, CombatTrial::Strike, weapon);
    player.wearMask(mask);
    for (i32 tick = 0; tick < 200; ++tick) player.step({.attackPressed = tick == 0});
    return player;
  };
  const auto stains = [](const WalkSession& player) {
    return std::ranges::count(player.state().effects.stains, EffectSprite::GoreDrop, &Effect::sprite);
  };
  for (const auto weapon : {WeaponKind::Bat, WeaponKind::Knife}) {
    const auto plain = kill(weapon, richardMask);
    const auto gory = kill(weapon, jonesMask);
    EXPECT_EQ(stains(plain), 0);
    EXPECT_GE(stains(gory), 18);
    EXPECT_TRUE(std::ranges::none_of(gory.state().effects.particles, [](const auto& effect) { return effect.sprite == EffectSprite::GoreDrop; }));
    EXPECT_EQ(gory.state().enemies.front().corpse, plain.state().enemies.front().corpse);
    EXPECT_EQ(gory.state().enemies.front().position, plain.state().enemies.front().position);
    EXPECT_EQ(gory.score().points(), plain.score().points());
  }
}

TEST_F(MetroTest, EveryPieceComesToRest) {
  const auto room = loadWalkRoom(rooms / "rmTrainstationEntrance.room");
  EffectState effects;
  effects.gore = true;
  for (const auto sprite : {EnemySprite::BackBlunt, EnemySprite::FrontBlunt, EnemySprite::BackCut, EnemySprite::BackShotgun,
                            EnemySprite::FrontShotgun, EnemySprite::BackRifle, EnemySprite::BackHeadshot}) {
    for (i32 frame = 0; frame < 15; ++frame) spillGore(effects, sprite, frame, {200, 200}, static_cast<f32>(frame) * 20);
  }
  for (i32 tick = 0; tick < 200; ++tick) stepEffects(effects, room.effectArt);
  EXPECT_TRUE(effects.particles.empty());
  for (const auto sprite : {EffectSprite::Skin, EffectSprite::Brains, EffectSprite::BrainChunk, EffectSprite::Guts}) {
    EXPECT_GT(std::ranges::count(effects.stains, sprite, &Effect::sprite), 0);
  }
  std::vector<SpriteDraw> draws;
  appendEffectDraws(effects, room.effectArt, draws);
  EXPECT_GT(draws.size(), effects.stains.size());
}

}
}
