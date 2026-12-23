#include "TestSupport.hpp"
#include "scene/Angles.hpp"
#include "scene/Mask.hpp"

namespace oh::test {
namespace {

std::vector<SpriteDraw> playerDraws(const RoomSession& player) {
  std::vector<SpriteDraw> draws;
  player.appendPlayerDraws(draws);
  return draws;
}

// The point of the room where the center of a sprite is drawn.
glm::vec2 centerOf(const SpriteDraw& draw, glm::vec2 center) {
  const auto offset = (center - draw.origin) * draw.scale;
  return draw.position + directionVector(draw.rotation) * offset.x + directionVector(draw.rotation - 90) * offset.y;
}

TEST_F(GameTest, MaskCoversTheHeadInEveryPose) {
  const auto room = loadRoom(rooms / "rmTrainstationEntrance.room");
  const auto check = [](const RoomSession& player) {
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
  check(RoomSession(room, room.spawn));
  check(RoomSession(room, room.spawn, std::nullopt, {.briefcase = true}));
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

TEST_F(GameTest, MaskTurnsAndMirrorsWithTheBody) {
  const auto room = loadRoom(rooms / "rmTrainstationEntrance.room");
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

TEST_F(GameTest, MaskFliesOffOnDeathAndReturnsOnRetry) {
  GameRun run(rooms / "rmTrainstationEntrance.room");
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

constexpr PlayerInput confirm{.executePressed = true};
constexpr PlayerInput nextMask{.movement = {0, 1}};

// Opens the menu, waits for it and returns to a neutral input.
void settle(GameRun& run, i32 steps = 60) {
  for (i32 tick = 0; tick < steps; ++tick) run.step({});
}

TEST_F(GameTest, MissionStartsWithTheMaskMenu) {
  GameRun run(rooms / "rmTrainstationEntrance.room");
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

TEST_F(GameTest, MenuMovesOneMaskPerPressAndWraps) {
  GameRun alley(rooms / "rmAlley.room");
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

// A finger on the column of masks. It tells every step how far it has slid, and the column is open and at rest before.
class MaskColumnTest : public testing::Test {
protected:
  MaskMenu menu{UnlockedMasks{}.set(), richardMask};
  static constexpr glm::vec2 view{480, 270};

  void SetUp() override { wait(120); }
  void wait(i32 steps) {
    for (i32 step = 0; step < steps; ++step) menu.step(0, false);
  }
  void drag(f32 y) { menu.step(0, false, {}, view, glm::vec2(0, y)); }
  std::optional<i32> click(glm::vec2 place) { return menu.step(0, false, place - view * 0.5F, view); }
};

TEST_F(MaskColumnTest, ColumnFollowsTheFinger) {
  ASSERT_NEAR(menu.scroll(), 0, 0.01F);
  drag(0);
  drag(-30);
  EXPECT_NEAR(menu.scroll(), -30, 0.01F) << "A finger that drags up pulls the next masks up by as much";
  EXPECT_EQ(menu.selected(), richardMask);
  drag(-50);
  EXPECT_EQ(menu.selected(), 1) << "The mask that is nearer to the middle is the chosen one";
  drag(-410);
  EXPECT_NEAR(menu.scroll(), -410, 0.01F);
  EXPECT_EQ(menu.selected(), 5);
  drag(-330);
  EXPECT_EQ(menu.selected(), 4) << "And back";
  for (i32 step = 0; step < 10; ++step) drag(-330);
  wait(120);
  EXPECT_EQ(menu.selected(), 4) << "A finger that rests and leaves keeps the mask";
  EXPECT_NEAR(menu.scroll(), -320, 0.01F) << "The column comes to rest with it in the middle";
  EXPECT_TRUE(menu.choosing()) << "A drag puts no mask on";
}

TEST_F(MaskColumnTest, QuickFingerThrowsTheColumnOn) {
  for (const f32 y : {0.0F, -20.0F, -40.0F, -60.0F, -80.0F}) drag(y);
  ASSERT_EQ(menu.selected(), 1);
  menu.step(0, false);
  // The mean speed is a little below 20 pixels a step, and the column comes ten times as far.
  EXPECT_EQ(menu.selected(), 3) << "The column glides on as far as its speed carries it";
  const auto first = menu.scroll() + 80;
  EXPECT_LT(first, -12) << "It goes on about as fast as the finger was, without a jerk";
  EXPECT_GT(first, -24);
  auto last = menu.scroll();
  for (i32 step = 0; step < 120; ++step) {
    menu.step(0, false);
    EXPECT_LE(menu.scroll(), last) << "It never turns around";
    last = menu.scroll();
  }
  EXPECT_NEAR(menu.scroll(), -240, 0.01F);

  // The next finger catches the column where it is.
  for (const f32 y : {0.0F, 30.0F, 60.0F, 90.0F}) drag(y);
  menu.step(0, false);
  const auto caught = menu.scroll();
  ASSERT_GT(caught, -150);
  drag(0);
  EXPECT_EQ(menu.scroll(), caught) << "It stops under the finger without a jump";
  drag(-10);
  EXPECT_NEAR(menu.scroll(), caught - 10, 0.01F);
}

TEST_F(MaskColumnTest, ColumnGivesWayBeyondItsEnds) {
  drag(0);
  drag(90);
  EXPECT_NEAR(menu.scroll(), 30, 0.01F) << "Above the first mask the column follows by a third";
  EXPECT_EQ(menu.selected(), richardMask);
  drag(-60);
  EXPECT_NEAR(menu.scroll(), -60, 0.01F) << "A finger that comes back finds the column where it left it";
  drag(90);
  wait(120);
  EXPECT_NEAR(menu.scroll(), 0, 0.01F) << "It comes back to the first mask";

  const auto end = -80.0F * (maskCount - 1);
  for (f32 y = 0; y >= end - 300; y -= 60) drag(y);
  drag(end - 300);
  EXPECT_EQ(menu.selected(), maskCount - 1);
  EXPECT_NEAR(menu.scroll(), end - 100, 0.01F);
  wait(120);
  EXPECT_EQ(menu.selected(), maskCount - 1) << "A throw ends at the last mask";
  EXPECT_NEAR(menu.scroll(), end, 0.01F);
}

TEST_F(MaskColumnTest, TapChoosesAndConfirms) {
  // The chosen mask stands 20 pixels below the middle of the view, and the next one 100 pixels further down.
  EXPECT_FALSE(click({80, 255}));
  EXPECT_EQ(menu.selected(), 1) << "A tap on another mask chooses it";
  wait(120);
  for (f32 y = 0; y >= -100; y -= 5) drag(y);
  for (i32 step = 0; step < 10; ++step) drag(-100);
  wait(120);
  ASSERT_EQ(menu.selected(), 2);
  EXPECT_FALSE(click({300, 155})) << "A tap beside the column does nothing";
  EXPECT_EQ(click({80, 155}), 2) << "A tap on the chosen mask puts it on";
}

TEST_F(MaskColumnTest, FingerWaitsForTheColumnToComeUp) {
  MaskMenu fresh{UnlockedMasks{}.set(), 3};
  const auto pull = [&](f32 y) { fresh.step(0, false, {}, view, glm::vec2(0, y)); };
  // The column is on its way from below the view, and a finger slides up already.
  for (i32 step = 0; step <= 8; ++step) pull(static_cast<f32>(step) * -20);
  EXPECT_EQ(fresh.selected(), 3) << "It does not drag the column yet";
  EXPECT_GT(fresh.scroll(), 0);
  // The finger rests, and the column comes up under it.
  for (i32 step = 0; step < 120; ++step) pull(-160);
  EXPECT_EQ(fresh.selected(), 3);
  const auto caught = fresh.scroll();
  EXPECT_NEAR(caught, -240, 40) << "The finger has caught the column as it came";
  pull(-240);
  EXPECT_NEAR(fresh.scroll(), caught - 80, 0.01F) << "From here on it follows, without a jump";
  EXPECT_EQ(fresh.selected(), 4);
}

TEST_F(GameTest, MasksChangeWithoutAJumpUnderAFinger) {
  GameRun run(rooms / "rmTrainstationEntrance.room", {.masks = 0b1111});
  run.startWithMaskMenu();
  settle(run, 120);
  const auto& art = run.room().hudArt;
  // The masks themselves, without their shadows, by their numbers.
  const auto masks = [&](f32 amount = 1) {
    std::vector<SpriteDraw> draws;
    run.player().maskMenu()->append(draws, art, {480, 270}, amount);
    std::array<SpriteDraw, 4> found;
    for (usize mask = 0; mask < found.size(); ++mask) {
      const auto draw = std::ranges::find_if(draws, [&](const SpriteDraw& each) { return each.texture == art.masks[mask].texture && each.color != 0x80000000; });
      EXPECT_NE(draw, draws.end());
      if (draw != draws.end()) found[mask] = *draw;
    }
    return found;
  };
  const auto rest = masks();
  EXPECT_NEAR(rest[0].position.y, 155, 0.01F);
  EXPECT_EQ(rest[0].scale, glm::vec2(1.5F));
  EXPECT_EQ(rest[0].color, 0xffffffff);
  EXPECT_NEAR(rest[1].position.y, 255, 0.01F) << "The chosen mask takes more room";
  EXPECT_EQ(rest[1].scale, glm::vec2(1));
  EXPECT_EQ(rest[1].color, 0xffc0c0c0);

  // The finger drags two masks up, 4 pixels in each step. No mask moves much faster than the finger or changes its size at once.
  auto before = rest;
  for (f32 y = 0; y >= -160; y -= 4) {
    run.step({.drag = glm::vec2(0, y)});
    const auto now = masks();
    for (usize mask = 0; mask < now.size(); ++mask) {
      EXPECT_LE(std::abs(now[mask].position.y - before[mask].position.y), 5.01F) << "mask " << mask << " at " << y;
      EXPECT_LE(std::abs(now[mask].scale.x - before[mask].scale.x), 0.03F) << "mask " << mask << " at " << y;
    }
    if (y == -40) {
      EXPECT_NEAR(now[0].scale.x, 1.25F, 0.01F) << "Half way both masks share the middle";
      EXPECT_NEAR(now[1].scale.x, 1.25F, 0.01F);
      const auto between = masks(0.5F);
      EXPECT_NEAR(between[0].position.y, (now[0].position.y + before[0].position.y) / 2, 0.01F) << "The frames between two steps move with the finger";
    }
    before = now;
  }
  EXPECT_EQ(run.player().maskMenu()->selected(), 2);
  EXPECT_NEAR(before[2].position.y, 155, 0.01F) << "The third mask stands where the first one stood";
  EXPECT_NEAR(before[2].scale.x, 1.5F, 0.001F);
  EXPECT_NEAR(before[0].position.y, 135 - 160, 0.01F);
  EXPECT_TRUE(run.player().choosingMask());

  // The keys change the masks at once, as in GMX.
  run.step({});
  run.step(nextMask);
  const auto pressed = masks();
  EXPECT_EQ(pressed[3].scale, glm::vec2(1.5F));
  EXPECT_EQ(pressed[2].scale, glm::vec2(1));
}

TEST_F(GameTest, LockedMasksCannotBeChosenAndRasmusOpensWithProgress) {
  GameRun locked(rooms / "rmTrainstationEntrance.room");
  locked.startWithMaskMenu();
  settle(locked);
  locked.step(nextMask);
  EXPECT_EQ(locked.player().maskMenu()->name(), texts().unavailable_mask);
  locked.step(confirm);
  EXPECT_TRUE(locked.player().maskMenu()->choosing());

  GameRun run(rooms / "rmTrainstationEntrance.room", {.masks = 0b11});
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
  GameRun again(rooms / "rmTrainstationEntrance.room", run.progress());
  again.startWithMaskMenu();
  EXPECT_EQ(again.player().maskMenu()->selected(), rasmusMask);
}

TEST_F(GameTest, RasmusSeesTheHiddenLetter) {
  const auto room = loadRoom(rooms / "rmTrainstationEntrance.room");
  ASSERT_TRUE(room.token);
  const auto frames = [&](i32 mask) {
    RoomSession player(room, room.spawn);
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

TEST_F(GameTest, LetterIsTakenUpCloseAndStaysInTheProfile) {
  const auto path = rooms / "rmTrainstationEntrance.room";
  constexpr PlayerInput press{.secondaryPressed = true, .secondaryHeld = true};
  constexpr PlayerInput release{.secondaryReleased = true};
  const auto room = loadRoom(path);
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
  RoomSession armed(room, letter, movementSession(room, letter).state(), {.weapon = WeaponKind::Bat});
  armed.step(press);
  armed.step(release);
  EXPECT_TRUE(armed.state().letterTaken);
  EXPECT_EQ(armed.inventory().weapon, WeaponKind::Bat);

  GameRun trial(path);
  trial.setTrial(movementSession(trial.room(), letter));
  trial.step(press);
  trial.step(release);
  EXPECT_TRUE(trial.player().state().letterTaken);
  EXPECT_TRUE(trial.progress().letters.none()) << "Trials leave the profile alone";
  trial.retry();
  EXPECT_FALSE(trial.player().state().letterTaken);

  GameProgress found;
  found.letters.set(room.token->letter);
  GameRun again(path, found);
  EXPECT_TRUE(again.player().state().letterTaken);
  again.restartMission();
  EXPECT_TRUE(again.player().state().letterTaken);
}

TEST_F(GameTest, WalkToTheLetterAndKeepItAfterARetry) {
  GameRun run(rooms / "rmTrainstationEntrance.room");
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

TEST_F(GameTest, TonyKillsWithOneBlow) {
  const auto room = loadRoom(rooms / "rmTrainstationEntrance.room");
  const auto punch = [&](i32 mask, bool briefcase = false) {
    const auto trial = makeCombatTrial(room, CombatTrial::Strike, WeaponKind::None);
    RoomSession player(room, trial.position(), trial.state(), {.briefcase = briefcase}, trial.facing());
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

TEST_F(GameTest, GrahamAndBrandonWalkFaster) {
  const auto room = loadRoom(rooms / "rmTrainstationEntrance.room");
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

// One bullet in four leaves an armed enemy standing, but not with the mask of Rick, and nobody who has not noticed anything.
TEST_F(GameTest, NobodySurvivesABulletOfRickOrIdles) {
  const auto room = loadRoom(rooms / "rmApartment2Upstairs.room");
  const auto survivors = [&](i32 mask, EnemyKind kind = EnemyKind::Stationary) {
    i32 count = 0;
    for (u32 seed = 0; seed < 60; ++seed) {
      auto state = RoomSession(room, room.spawn).state();
      for (auto& enemy : state.enemies) enemy.active = false;
      const auto place = room.enemies.front().position;
      state.enemies.front() = spawnEnemy({kind, place, 0}, state.random);
      state.enemies.front().checkDelay = 600;
      state.random.seed(seed);
      state.bullets.push_back({place - glm::vec2(2, 0), place - glm::vec2(2, 0), place, 0, 2});
      RoomSession player(room, room.spawn, std::move(state));
      player.wearMask(mask);
      for (i32 tick = 0; tick < 3; ++tick) player.step({});
      count += !player.state().enemies.front().corpse.has_value();
    }
    return count;
  };
  EXPECT_GT(survivors(richardMask), 0);
  EXPECT_EQ(survivors(rickMask), 0);
  for (const auto kind : {EnemyKind::Pee, EnemyKind::Smoke, EnemyKind::Sitting, EnemyKind::Drinking, EnemyKind::Phoning, EnemyKind::Doorman}) {
    EXPECT_EQ(survivors(richardMask, kind), 0) << static_cast<i32>(kind);
  }
}

// The part of the players who live after some bullets. A gap lets them arrive one after another.
f32 survivalRate(const Room& room, std::optional<i32> mask, i32 bullets, f32 gap = 48) {
  constexpr u32 players = 1'000;
  const auto quiet = movementSession(room, room.spawn).state();
  u32 alive = 0;
  for (u32 seed = 0; seed < players; ++seed) {
    auto state = quiet;
    state.random.seed(seed);
    for (i32 index = 0; index < bullets; ++index) {
      const auto origin = room.spawn + glm::vec2(8.0F + static_cast<f32>(index) * gap, 0);
      state.bullets.push_back({origin, origin, origin, 180, 16, true});
    }
    RoomSession player(room, room.spawn, std::move(state));
    if (mask) player.wearMask(*mask);
    for (i32 tick = 0; tick < 4 * bullets; ++tick) player.step({});
    if (player.dead()) continue;
    EXPECT_EQ(player.wounds(), bullets) << "Every bullet hits him";
    ++alive;
  }
  return static_cast<f32>(alive) / static_cast<f32>(players);
}

TEST_F(GameTest, PlayerSurvivesOneBulletInFour) {
  const auto room = loadRoom(rooms / "rmTrainstationEntrance.room");
  EXPECT_NEAR(survivalRate(room, richardMask, 1), 0.25F, 0.06F);
  EXPECT_EQ(survivalRate(room, richardMask, 2), 0) << "The next bullet always kills";
}

TEST_F(GameTest, BikerSurvivesEveryOtherBullet) {
  const auto room = loadRoom(rooms / "rmPhoneHomEntranceBiker.room");
  ASSERT_TRUE(room.rider);
  EXPECT_NEAR(survivalRate(room, std::nullopt, 1), 0.5F, 0.06F);
  EXPECT_EQ(survivalRate(room, std::nullopt, 2), 0) << "The next bullet always kills";
}

TEST_F(GameTest, RufusAndEarlNeedNoLuck) {
  const auto room = loadRoom(rooms / "rmTrainstationEntrance.room");
  EXPECT_EQ(survivalRate(room, rufusMask, 1), 1);
  EXPECT_EQ(survivalRate(room, rufusMask, 2), 0);
  EXPECT_EQ(survivalRate(room, earlMask, 2), 1);
  EXPECT_EQ(survivalRate(room, earlMask, 3), 0);
}

TEST_F(GameTest, NobodySurvivesTwoPelletsAtOnce) {
  const auto room = loadRoom(rooms / "rmTrainstationEntrance.room");
  for (const auto mask : {richardMask, rufusMask, earlMask}) EXPECT_EQ(survivalRate(room, mask, 2, 0), 0) << mask;
  EXPECT_EQ(survivalRate(loadRoom(rooms / "rmPhoneHomEntranceBiker.room"), std::nullopt, 2, 0), 0);
}

// Somebody who stands sees Louie only from near. Whoever has seen him once looks as far as ever.
TEST_F(GameTest, NobodySpotsLouieFromAfar) {
  const auto room = loadRoom(rooms / "rmApartment2Upstairs.room");
  const auto noticed = [&](i32 mask, f32 distance, EnemyKind kind) {
    for (const auto side : {glm::vec2(1, 0), glm::vec2(-1, 0), glm::vec2(0, 1), glm::vec2(0, -1)}) {
      for (const auto& spawn : room.enemies) {
        auto state = RoomSession(room, room.spawn).state();
        for (auto& enemy : state.enemies) enemy.active = false;
        state.enemies.front() = spawnEnemy({kind, spawn.position, 0}, state.random);
        const auto place = spawn.position + distance * side;
        if (overlaps(room, place)) continue;
        RoomSession player(room, place, std::move(state));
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

TEST_F(GameTest, NigelWalksToTheOtherSide) {
  const auto room = loadRoom(rooms / "rmTrainstationEntrance.room");
  auto player = movementSession(room, room.spawn);
  player.wearMask(nigelMask);
  walk(player, {1, 0}, 10);
  EXPECT_LT(player.position().x, room.spawn.x);
  for (const auto mask : {louieMask, philMask, nigelMask}) EXPECT_FALSE(room.maskSlipCovers[static_cast<usize>(mask)].empty());

  // The stairs still take him the right way.
  const auto floor = loadRoom(rooms / "rmApartment2Entrance.room");
  const auto& stairs = floor.stairs.front();
  auto climber = movementSession(floor, stairs.arrival);
  climber.wearMask(nigelMask);
  climber.takeStairs(0);
  for (i32 tick = 0; tick < 5; ++tick) climber.stepStairs();
  EXPECT_GT(glm::dot(climber.position() - stairs.arrival, stairs.direction), 5);
}

TEST_F(GameTest, PhilHearsFrench) {
  for (const auto mask : {richardMask, philMask}) {
    GameRun run(rooms / "rmMansionBalcony.room", {.masks = ~UnlockedMasks{}, .mask = mask});
    for (i32 tick = 0; tick < 600 && !run.player().talking(); ++tick) run.step({.movement = {0, -1}});
    ASSERT_TRUE(run.player().conversation());
    const auto& expected = mask == philMask ? texts().french->old_man : texts().speeches->old_man;
    EXPECT_EQ(run.player().conversation()->words().front(), expected.front());
  }
}

TEST_F(GameTest, CharlieFindsNoGuns) {
  const auto room = loadRoom(rooms / "rmApartment2Upstairs.room");
  for (u32 visit = 0; visit < 20; ++visit) {
    auto state = RoomSession(room, room.spawn).state();
    for (auto& weapon : state.weapons) {
      if (weapon.untouched) weapon.kind = static_cast<WeaponKind>(visit % 7);
    }
    state.random.seed(visit);
    RoomSession player(room, room.spawn, std::move(state));
    player.wearMask(charlieMask);
    EXPECT_TRUE(std::ranges::none_of(player.state().weapons, [](const WeaponDrop& weapon) { return weapon.untouched && isGun(weapon.kind); }));
  }
}

TEST_F(GameTest, DennisStartsWithAKnife) {
  const auto start = [&](i32 mask) {
    GameRun run(rooms / "rmApartment1Entrance.room", {.masks = 0b1111111, .mask = mask});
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

TEST_F(GameTest, JonesShowsMoreGoreButChangesNothingElse) {
  const auto room = loadRoom(rooms / "rmTrainstationEntrance.room");
  const auto kill = [&](WeaponKind weapon, i32 mask) {
    auto player = makeCombatTrial(room, CombatTrial::Strike, weapon);
    player.wearMask(mask);
    for (i32 tick = 0; tick < 200; ++tick) player.step({.attackPressed = tick == 0});
    return player;
  };
  const auto stains = [](const RoomSession& player) {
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

TEST_F(GameTest, EveryPieceComesToRest) {
  const auto room = loadRoom(rooms / "rmTrainstationEntrance.room");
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
