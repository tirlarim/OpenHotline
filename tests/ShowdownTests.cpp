#include "MansionBot.hpp"
#include "scene/Angles.hpp"
#include "scene/FrontEnd.hpp"
#include "scene/Gunfire.hpp"
#include "scene/Mansion.hpp"

namespace oh::test {
namespace {

class ShowdownTest : public GameTest {
protected:
  std::filesystem::path hall() const { return rooms / "rmMansionMainHall.room"; }
  std::filesystem::path balcony() const { return rooms / "rmMansionBalcony.room"; }

  // The hall with a changed state and the player at a place.
  template <std::invocable<RoomState&> Change>
  static void place(GameRun& run, glm::vec2 position, PlayerInventory inventory, Change change, f32 facing = 90) {
    auto state = run.player().state();
    change(state);
    run.room().updateGeometry(state);
    run.setTrial(RoomSession(run.room(), position, std::move(state), inventory, facing));
  }

  static void barDoors(GameRun& run, RoomState& state) {
    for (usize door = 0; door < state.doors.size(); ++door) state.doors[door].barred = run.room().doors[door].horizontal;
  }

  static usize lying(const GameRun& run, WeaponKind kind) {
    return static_cast<usize>(std::ranges::count(run.player().state().weapons, kind, &WeaponDrop::kind));
  }

  static bool hears(const GameRun& run, Sound sound) { return std::ranges::contains(run.sounds(), sound); }
};

// He stands in the corner of a couch that goes around him. Its square mask held him there.
TEST_F(GameTest, BruteOfTheMansionLeavesTheCornerOfTheCouch) {
  const auto room = loadRoom(rooms / "rmMansionEntrance.room");
  auto state = RoomSession(room, room.spawn).state();
  const auto brute = static_cast<usize>(std::ranges::find(state.enemies, glm::vec2(52, 340), &EnemyState::position) - state.enemies.begin());
  ASSERT_LT(brute, state.enemies.size());
  ASSERT_EQ(state.enemies[brute].kind, EnemyKind::Brute);
  for (usize index = 0; index < state.enemies.size(); ++index) state.enemies[index].active = index == brute;
  RoomSession player(room, {100, 350}, std::move(state));
  player.setInvulnerable(true);
  bool strikes = false;
  for (i32 tick = 0; tick < 300 && !strikes; ++tick) {
    player.step({});
    strikes = player.state().enemies[brute].attacking;
  }
  EXPECT_TRUE(strikes);
}

TEST_F(ShowdownTest, LastChapterPlaysFromItsTitleToTheCredits) {
  GameRun run(rooms / "rmTrainstationEntrance.room");
  run.startWithMaskMenu();
  run.startChapter(Chapter::Showdown);
  ASSERT_TRUE(run.chapterTitle());
  EXPECT_EQ(run.music(), Music::TurfMain);
  for (i32 tick = 0; tick < 2'000 && run.chapterTitle(); ++tick) run.step({});
  ASSERT_EQ(run.room().id, RoomId::MansionEntrance);
  ASSERT_TRUE(run.player().choosingMask());
  for (i32 tick = 0; tick < 200 && run.player().choosingMask(); ++tick) run.step({.attackPressed = tick % 30 == 29});
  for (i32 tick = 0; tick < 120; ++tick) run.step({});
  EXPECT_TRUE(run.player().masked());
  EXPECT_EQ(run.music(), Music::TurfMain);
  EXPECT_FALSE(run.player().carReady()) << "Nobody drives this wreck";

  MissionBot bot(run);
  bot.carry({WeaponKind::Rifle, 10'000});
  bot.clearFloor();
  EXPECT_FALSE(run.player().hud().bannerText().empty());
  EXPECT_FALSE(run.player().missionDone());
  ASSERT_EQ(run.room().stairs.size(), 1u);
  const auto stairs = run.room().stairs.front().arrival;
  bot.go(stairs);
  const auto lane = run.player().position().x;
  bot.leave({0, -1}, RoomId::MansionHall);
  EXPECT_NEAR(run.player().position().x, lane, 1);
  EXPECT_GT(run.player().position().y, 490);

  MansionBot player(run);
  i32 clears = 0;
  ASSERT_TRUE(player.playTo(HallPhase::Suicide));
  EXPECT_EQ(run.music(), Music::TurfMain);
  for (i32 tick = 0; tick < 9'000 && run.room().id == RoomId::MansionHall; ++tick) {
    player.step();
    clears += hears(run, Sound::MissionClear) ? 1 : 0;
  }
  EXPECT_EQ(clears, 1);
  ASSERT_EQ(run.room().id, RoomId::MansionBalcony);
  EXPECT_TRUE(run.player().inventory().lastGun);
  EXPECT_FALSE(run.player().missionDone());
  EXPECT_EQ(run.music(), Music::Static);

  run.setInvulnerable(false);
  for (i32 tick = 0; tick < 600 && findScene<BalconyScene>(run.player().state().scenes)->balcony.phase == BalconyPhase::Entry; ++tick) run.step({.movement = {0, -1}});
  std::set<Sound> heard;
  for (i32 tick = 0; tick < 6'000 && !run.credits(); ++tick) {
    run.step({.attackPressed = tick % 12 == 0});
    for (const auto sound : run.sounds()) heard.insert(sound);
  }
  ASSERT_TRUE(run.credits());
  EXPECT_TRUE(heard.contains(Sound::Magnum));
  EXPECT_TRUE(heard.contains(Sound::Lighter));
  EXPECT_FALSE(heard.contains(Sound::MissionClear));
  EXPECT_EQ(run.music(), Music::ElectricDreams);
  EXPECT_EQ(run.musicVolume(), 1);
  EXPECT_FALSE(run.finished());
  run.retry();
  EXPECT_TRUE(run.credits()) << "Nothing starts again here";
  run.leaveCredits();
  for (i32 tick = 0; tick < 60 && !run.partTitle(); ++tick) run.step({});
  EXPECT_TRUE(run.partTitle()) << "The story of the biker follows";
}

// Only a game that began with the chapter saves it.
TEST_F(ShowdownTest, ChapterIsClearedWithoutPoints) {
  GameRun run(balcony());
  run.startMission(balcony());
  for (i32 tick = 0; tick < 8'000 && !run.credits(); ++tick) run.step({.movement = {0, -1}, .attackPressed = tick % 12 == 0});
  ASSERT_TRUE(run.credits());
  const auto& record = run.progress().record(Chapter::Showdown);
  EXPECT_TRUE(record.cleared);
  EXPECT_EQ(record.highScore, 0);
  EXPECT_EQ(run.progress().totalScore, 0);

  GameRun trial(rooms / "rmMansionEntrance.room");
  EXPECT_TRUE(startTrial(trial, RunTrial::OldMan));
  for (i32 tick = 0; tick < 8'000 && !trial.credits(); ++tick) trial.step({.movement = {0, -1}, .attackPressed = tick % 12 == 0});
  ASSERT_TRUE(trial.credits());
  EXPECT_FALSE(trial.progress().record(Chapter::Showdown).cleared);
}

TEST_F(ShowdownTest, LetterLiesInTheLeftRoomOfTheEntrance) {
  GameRun run(rooms / "rmMansionEntrance.room");
  auto state = run.player().state();
  for (auto& enemy : state.enemies) enemy.active = false;
  run.setTrial(RoomSession(run.room(), run.room().spawn, std::move(state)));
  ASSERT_TRUE(run.room().token);
  EXPECT_EQ(run.room().token->letter, chapterInfo(Chapter::Showdown).letter);
  const auto& bounds = run.room().token->bounds;
  MissionBot(run).go({40, bounds.center().y});
  for (i32 tick = 0; tick < 30; ++tick) run.step({.movement = {-1, 0}});
  run.step({.secondaryHeld = true});
  run.step({.secondaryReleased = true});
  EXPECT_TRUE(run.player().state().letterTaken);
}

TEST_F(ShowdownTest, BossTakesTheWeaponAndShutsTheDoor) {
  GameRun run(hall());
  place(run, {224, 500}, {WeaponKind::Shotgun, 6}, [](auto&) {});
  for (i32 tick = 0; tick < 30; ++tick) run.step({.movement = {0, -1}});
  const auto& state = run.player().state();
  EXPECT_EQ(findScene<HallScene>(state.scenes)->hall.phase, HallPhase::Walk);
  EXPECT_TRUE(run.player().inventory().unarmed());
  ASSERT_EQ(lying(run, WeaponKind::Shotgun), 1u);
  for (i32 tick = 0; tick < 200 && !run.player().talking(); ++tick) run.step({.movement = {1, 1}, .attackPressed = true});
  ASSERT_TRUE(run.player().talking());
  EXPECT_NEAR(run.player().position().x, 224, 1);
  EXPECT_NEAR(run.player().position().y, 240, 2);
  const auto gun = *std::ranges::find(state.weapons, WeaponKind::Shotgun, &WeaponDrop::kind);
  EXPECT_GT(gun.position.y, 480);
  finishConversation(run);
  run.setInvulnerable(true);
  for (i32 tick = 0; tick < 200; ++tick) run.step({.movement = {0, 1}});
  EXPECT_LT(run.player().position().y, 480) << "The doors stay shut";
}

// In GMX the checkpoint comes before his words.
TEST_F(ShowdownTest, BossRepeatsHisWordsOnlyIfThePlayerWants) {
  const auto phase = [](const GameRun& run) { return findScene<HallScene>(run.player().state().scenes)->hall.phase; };
  const auto walkUp = [&](GameRun& run) {
    for (i32 tick = 0; tick < 600 && !run.player().talking(); ++tick) run.step({.movement = {0, -1}});
    ASSERT_EQ(phase(run), HallPhase::Greeting);
  };
  for (const bool rewinds : {false, true}) {
    SCOPED_TRACE(rewinds);
    GameRun run(hall());
    rewindOpenings(run, rewinds);
    walkUp(run);
    EXPECT_TRUE(run.player().conversation()) << "The first time he always speaks";
    finishConversation(run);
    for (const bool restarts : {false, true}) {
      if (restarts) run.restartMission();
      else run.retry();
      walkUp(run);
      EXPECT_EQ(run.player().conversation().has_value(), !rewinds);
      if (rewinds) {
        expectRewind(run);
        EXPECT_NEAR(run.player().camera().center.x, run.player().position().x, 30) << "The view makes no room for a face that does not appear";
      } else {
        finishConversation(run);
      }
      run.step({});
      EXPECT_EQ(phase(run), HallPhase::Panthers);
    }
  }
}

// The words between the fights let the player breathe, so nothing rewinds them.
TEST_F(ShowdownTest, WordsBetweenTheFightsAlwaysStay) {
  GameRun run(hall());
  rewindOpenings(run);
  for (const bool again : {false, true}) {
    SCOPED_TRACE(again);
    std::set<HallPhase> spoken;
    std::set<HallPhase> rewound;
    MansionBot bot(run);
    for (i32 tick = 0; tick < 12'000 && bot.hall().phase != HallPhase::Ringing; ++tick) {
      bot.step();
      if (run.player().rewinding()) rewound.insert(bot.hall().phase);
      else if (run.player().talking()) spoken.insert(bot.hall().phase);
    }
    ASSERT_EQ(bot.hall().phase, HallPhase::Ringing);
    for (const auto phase : {HallPhase::Challenge, HallPhase::Impressed, HallPhase::Despair}) EXPECT_TRUE(spoken.contains(phase));
    EXPECT_EQ(spoken.contains(HallPhase::Greeting), !again);
    EXPECT_EQ(rewound, again ? std::set{HallPhase::Greeting} : std::set<HallPhase>{});
    run.retry();
    ASSERT_EQ(bot.hall().phase, HallPhase::Entry);
  }
}

TEST_F(ShowdownTest, PanthersAttackOneAfterTheOther) {
  GameRun run(hall());
  const auto begin = [&](auto change) {
    place(run, {224, 330}, {WeaponKind::Trophy, 0}, [&](RoomState& state) {
      barDoors(run, state);
      findScene<HallScene>(state.scenes)->hall.phase = HallPhase::Panthers;
      change(findScene<HallScene>(state.scenes)->hall);
    });
  };
  begin([](HallState&) {});
  for (i32 tick = 0; tick < 100; ++tick) run.step({});
  // A new trial replaces the scene, so nothing may keep it.
  const auto cats = [&]() -> const std::vector<Panther>& { return findScene<HallScene>(run.player().state().scenes)->hall.panthers; };
  ASSERT_EQ(cats().size(), 2u);
  EXPECT_EQ(cats()[0].pose, PantherPose::Walk);
  EXPECT_FALSE(cats()[1].awake);
  for (i32 tick = 0; tick < 400 && !run.player().dead(); ++tick) run.step({});
  ASSERT_TRUE(run.player().dead());
  EXPECT_FALSE(cats()[1].awake);
  EXPECT_EQ(cats()[0].pose, PantherPose::Bite);
  EXPECT_EQ(lying(run, WeaponKind::Trophy), 2u) << "His own one and the one in the cabinet";
  bool eats = false;
  for (i32 tick = 0; tick < 200; ++tick) {
    run.step({});
    eats |= hears(run, Sound::Bones);
  }
  EXPECT_TRUE(eats);
  EXPECT_EQ(cats()[0].pose, PantherPose::Sit);
  i32 moves = 0;
  for (i32 tick = 0; tick < 1'000; ++tick) {
    run.step({});
    moves += cats()[0].frame > 0 ? 1 : 0;
  }
  EXPECT_GT(moves, 100);
  EXPECT_EQ(cats()[0].position, cats()[0].previous);
  run.retry();
  EXPECT_FALSE(run.player().dead());
  EXPECT_FALSE(findScene<HallScene>(run.player().state().scenes)->hall.panthers[0].awake);

  // The first blow only makes it angry, and it strikes back.
  begin([](HallState& state) {
    state.panthers[0].position = state.panthers[0].previous = {224, 306};
    state.panthers[0].awake = true;
    state.panthers[0].wait = 0;
  });
  run.step({.look = glm::vec2(0, -20), .attackPressed = true});
  EXPECT_EQ(cats()[0].pose, PantherPose::StrikeBack);
  for (i32 tick = 0; tick < 60 && !run.player().dead(); ++tick) run.step({.look = glm::vec2(0, -20)});
  EXPECT_TRUE(run.player().dead()) << "Nobody stands still in front of its claws";

  // Other weapons do nothing to it.
  place(run, {224, 330}, {WeaponKind::Bat, 0}, [&](RoomState& state) {
    findScene<HallScene>(state.scenes)->hall.phase = HallPhase::Panthers;
    findScene<HallScene>(state.scenes)->hall.panthers[0] = {.position = {224, 306}, .previous = {224, 306}, .awake = true};
  });
  run.setInvulnerable(true);
  for (i32 tick = 0; tick < 100; ++tick) run.step({.look = glm::vec2(0, -20), .attackHeld = true});
  EXPECT_FALSE(cats()[0].wounded);
}

// The panthers, the bodyguard and the boss are no ordinary enemies, but the lock works on all of them.
TEST_F(ShowdownTest, LockKeepsTheAimInTheHall) {
  GameRun run(hall());
  place(run, {300, 330}, {}, [&](RoomState& state) {
    barDoors(run, state);
    findScene<HallScene>(state.scenes)->hall.phase = HallPhase::Panthers;
    findScene<HallScene>(state.scenes)->hall.wait = 10'000;
    findScene<HallScene>(state.scenes)->hall.guard.wait = 10'000;
  });
  const auto& player = run.player();
  // A new trial replaces the scene, so nothing may keep it.
  const auto state = [&]() -> const HallState& { return findScene<HallScene>(player.state().scenes)->hall; };
  const auto lock = [&](glm::vec2 target) {
    run.step({.look = cursorOver(player, target), .lockPressed = true});
    for (i32 tick = 0; tick < 5; ++tick) run.step({.movement = {-1, 0}, .look = glm::vec2(0, 60)});
    return std::abs(std::remainder(player.facing() - directionOf(target - player.position()), 360.0F)) < 1;
  };
  for (const auto target : {state().panthers[0].position, state().guard.position, state().boss}) {
    EXPECT_TRUE(lock(target)) << target.x;
    run.step({.look = glm::vec2(0, 60), .lockPressed = true});
    EXPECT_FALSE(player.lockedEnemy());
  }

  // It ends with its target.
  place(run, {224, 330}, {WeaponKind::Trophy, 0}, [](RoomState& next) {
    findScene<HallScene>(next.scenes)->hall.panthers[0] = {.position = {224, 290}, .previous = {224, 290}, .awake = true, .wounded = true};
  });
  run.step({.look = cursorOver(player, {224, 290}), .lockPressed = true});
  ASSERT_EQ(player.lockedEnemy(), 0u);
  i32 released = 0;
  for (i32 tick = 0; tick < 60; ++tick) {
    run.step({.look = glm::vec2(0, 60), .attackHeld = true});
    released += hears(run, Sound::Release) ? 1 : 0;
  }
  EXPECT_EQ(state().panthers[0].pose, PantherPose::Dead) << "The locked blows hit although the mouse points away";
  EXPECT_FALSE(player.lockedEnemy());
  EXPECT_EQ(released, 1);
}

// Somebody who knows what to do needs no help and no luck.
TEST_F(ShowdownTest, MortalPlayerWinsAllFights) {
  for (u32 seed = 1; seed <= 6; ++seed) {
    GameRun run(hall(), {}, seed);
    EXPECT_TRUE(MansionBot(run, true).playTo(HallPhase::Armed)) << "seed " << seed;
  }
}

TEST_F(ShowdownTest, BodyguardKillsWhoComesTooNear) {
  GameRun run(hall());
  place(run, {330, 205}, {}, [&](RoomState& state) {
    barDoors(run, state);
    findScene<HallScene>(state.scenes)->hall.phase = HallPhase::Panthers;
  });
  for (i32 tick = 0; tick < 60 && !run.player().dead(); ++tick) run.step({.movement = {0, -1}});
  ASSERT_TRUE(run.player().dead());
  std::vector<SpriteDraw> draws;
  run.player().appendEnemyDraws(draws);
  EXPECT_TRUE(std::ranges::any_of(draws, [](const auto& draw) { return draw.texture == "sprPBackNinjaKnife_0"; }));
}

TEST_F(ShowdownTest, OnlyAThrownWeaponStopsTheBodyguard) {
  GameRun run(hall());
  const auto begin = [&](PlayerInventory inventory) {
    place(run, {300, 330}, inventory, [&](RoomState& state) {
      barDoors(run, state);
      for (auto& cat : findScene<HallScene>(state.scenes)->hall.panthers) cat.pose = PantherPose::Dead;
      findScene<HallScene>(state.scenes)->hall.phase = HallPhase::Bodyguard;
      findScene<HallScene>(state.scenes)->hall.guard = {.position = {300, 176}, .previous = {300, 176}, .wait = 0};
    });
  };
  const auto& guard = [&]() -> const Bodyguard& { return findScene<HallScene>(run.player().state().scenes)->hall.guard; };
  begin({WeaponKind::Trophy, 0});
  for (i32 tick = 0; tick < 100 && !run.player().dead(); ++tick) run.step({.look = glm::vec2(0, -20), .attackHeld = true});
  EXPECT_TRUE(run.player().dead()) << "Her sword is longer than the trophy";
  EXPECT_EQ(guard().pose, GuardPose::Strike);

  begin({WeaponKind::Trophy, 0});
  for (i32 tick = 0; tick < 12; ++tick) run.step({.look = glm::vec2(0, -20)});
  run.step({.look = glm::vec2(0, -20), .secondaryHeld = true});
  run.step({.look = glm::vec2(0, -20), .secondaryReleased = true});
  for (i32 tick = 0; tick < 60; ++tick) run.step({});
  ASSERT_FALSE(run.player().dead());
  EXPECT_EQ(guard().pose, GuardPose::Down);
  EXPECT_LT(guard().position.y, 330);
}

// The player gets to her wherever she falls, and leaves every place again.
TEST_F(ShowdownTest, FallenBodyguardIsAlwaysInReach) {
  const auto room = loadRoom(hall());
  for (const auto place : {glm::vec2(20, 90), glm::vec2(432, 90), glm::vec2(140, 462), glm::vec2(205, 128), glm::vec2(410, 400), glm::vec2(60, 336)}) {
    for (f32 direction = 0; direction < 360; direction += 45) {
      auto state = RoomSession(room, {224, 260}).state();
      for (usize door = 0; door < state.doors.size(); ++door) state.doors[door].barred = room.doors[door].horizontal;
      for (auto& cat : findScene<HallScene>(state.scenes)->hall.panthers) cat.pose = PantherPose::Dead;
      findScene<HallScene>(state.scenes)->hall.phase = HallPhase::Bodyguard;
      findScene<HallScene>(state.scenes)->hall.guard = {.position = place, .previous = place, .pose = GuardPose::Down, .direction = direction, .speed = 1.5F, .wait = 0};
      room.updateGeometry(state);
      RoomSession player(room, {224, 260}, std::move(state));
      const auto& hall = findScene<HallScene>(player.state().scenes)->hall;
      const auto phase = [&](HallPhase next) {
        for (i32 tick = 0; tick < 1'500 && hall.phase != next; ++tick) {
          const auto path = room.geometry(player.state()).navigation.path(player.position(), hall.guard.position);
          player.step({.movement = (path.empty() ? hall.guard.position : path.front()) - player.position(), .attackPressed = tick % 20 == 0});
        }
        return hall.phase == next;
      };
      EXPECT_TRUE(phase(HallPhase::Choke)) << place.x << ' ' << place.y << ' ' << direction;
      EXPECT_TRUE(phase(HallPhase::Crawl)) << place.x << ' ' << place.y << ' ' << direction;
      EXPECT_FALSE(overlaps(room, player.position()));
      EXPECT_TRUE(phase(HallPhase::Bash)) << place.x << ' ' << place.y << ' ' << direction;
      EXPECT_TRUE(phase(HallPhase::Impressed)) << place.x << ' ' << place.y << ' ' << direction;
      EXPECT_FALSE(overlaps(room, player.position()));
      EXPECT_EQ(std::ranges::count(player.state().weapons, WeaponKind::ThrowingKnife, &WeaponDrop::kind), 3);
    }
  }
}

TEST_F(ShowdownTest, LostWeaponsComeBack) {
  const auto room = loadRoom(hall());
  for (const auto kind : {WeaponKind::Trophy, WeaponKind::ThrowingKnife}) {
    for (const auto place : {glm::vec2(66, 412), glm::vec2(20, 460), glm::vec2(224, 540), glm::vec2(-10, 200)}) {
      auto state = RoomSession(room, {224, 260}).state();
      for (usize door = 0; door < state.doors.size(); ++door) state.doors[door].barred = room.doors[door].horizontal;
      findScene<HallScene>(state.scenes)->hall.phase = HallPhase::Panthers;
      findScene<HallScene>(state.scenes)->hall.wait = 10'000;
      state.weapons = {{kind, place, 0, 0, 0, 1, 1, 0}};
      room.updateGeometry(state);
      RoomSession player(room, {224, 260}, std::move(state));
      for (i32 tick = 0; tick < 400; ++tick) player.step({});
      const auto target = player.state().weapons.front().position;
      for (i32 tick = 0; tick < 600 && player.inventory().weapon != kind; ++tick) {
        const auto path = room.geometry(player.state()).navigation.path(player.position(), target);
        player.step({.movement = (path.empty() ? target : path.front()) - player.position(), .secondaryHeld = tick % 10 < 2, .secondaryReleased = tick % 10 == 2});
      }
      EXPECT_EQ(player.inventory().weapon, kind) << place.x << ' ' << place.y;
    }
  }
}

TEST_F(ShowdownTest, KnivesDisarmTheBoss) {
  GameRun run(rooms / "rmMansionEntrance.room");
  EXPECT_TRUE(startTrial(run, RunTrial::LastBoss));
  ASSERT_EQ(run.room().id, RoomId::MansionHall);
  const auto& state = run.player().state();
  for (i32 tick = 0; tick < 200 && findScene<HallScene>(state.scenes)->hall.phase == HallPhase::Impressed; ++tick) run.step({.attackPressed = tick % 12 == 0});
  ASSERT_EQ(findScene<HallScene>(state.scenes)->hall.phase, HallPhase::Boss);
  ASSERT_EQ(lying(run, WeaponKind::ThrowingKnife), 3u);
  // Sixty shots, and then he needs new magazines.
  run.setInvulnerable(true);
  i32 shots = 0;
  for (i32 tick = 0; tick < 600 && findScene<HallScene>(state.scenes)->hall.pose != BossPose::Reload; ++tick) {
    run.step({});
    shots += hears(run, Sound::SubmachineGun) ? 1 : 0;
  }
  EXPECT_EQ(shots, 60);
  EXPECT_LT(findScene<HallScene>(state.scenes)->hall.boss.y, 152) << "He has pushed himself back from the desk";
  const auto hit = [&](BossPose pose) {
    place(run, {224, 230}, {WeaponKind::ThrowingKnife, 0}, [](auto&) {});
    run.setInvulnerable(true);
    run.step({.look = glm::vec2(0, -60), .attackPressed = true});
    EXPECT_TRUE(run.player().inventory().unarmed());
    EXPECT_EQ(bodySprite(run.player()), "sprPAttackThrow_1");
    for (i32 tick = 0; tick < 12 && findScene<HallScene>(state.scenes)->hall.pose != pose; ++tick) run.step({.look = glm::vec2(0, -60)});
    EXPECT_EQ(findScene<HallScene>(state.scenes)->hall.pose, pose);
  };
  hit(BossPose::Hit);
  EXPECT_EQ(lying(run, WeaponKind::ThrowingKnife), 3u) << "The fourth one is gone";
  ASSERT_EQ(lying(run, WeaponKind::SubmachineGun), 1u);
  EXPECT_EQ(std::ranges::find(state.weapons, WeaponKind::SubmachineGun, &WeaponDrop::kind)->ammo, 0);
  for (i32 tick = 0; tick < 100 && findScene<HallScene>(state.scenes)->hall.pose != BossPose::ShootOne; ++tick) run.step({});
  ASSERT_EQ(findScene<HallScene>(state.scenes)->hall.pose, BossPose::ShootOne);
  hit(BossPose::HitAgain);
  for (i32 tick = 0; tick < 100 && !run.player().talking(); ++tick) run.step({});
  ASSERT_TRUE(run.player().talking());
  EXPECT_EQ(findScene<HallScene>(state.scenes)->hall.phase, HallPhase::Despair);
}

TEST_F(ShowdownTest, BossKillsAPlayerInTheOpen) {
  GameRun run(hall());
  startTrial(run, RunTrial::LastBoss);
  for (i32 tick = 0; tick < 900 && !run.player().dead(); ++tick) run.step({.attackPressed = tick % 12 == 0});
  EXPECT_TRUE(run.player().dead());
  const auto pose = roomDraws(run.player(), "sprBoss4Idle");
  EXPECT_FALSE(pose.empty()) << "He sits down again";
}

// The fountains are objSolid, so they are the cover of this fight. The pool is solid too, but bullets fly over it.
TEST_F(ShowdownTest, FountainsShelterFromTheBoss) {
  for (const bool oneGun : {false, true}) {
    for (const auto& [position, safe] : {std::pair{glm::vec2(40, 310), true}, {glm::vec2(412, 310), true}, {glm::vec2(224, 310), false}}) {
      SCOPED_TRACE(testing::Message() << position.x << (oneGun ? " one gun" : " two guns"));
      GameRun run(hall());
      startTrial(run, RunTrial::LastBoss);
      for (i32 tick = 0; tick < 200 && findScene<HallScene>(run.player().state().scenes)->hall.phase != HallPhase::Boss; ++tick) run.step({.attackPressed = tick % 12 == 0});
      ASSERT_EQ(findScene<HallScene>(run.player().state().scenes)->hall.phase, HallPhase::Boss);
      EXPECT_FALSE(stopsBullet(run.room(), run.player().state(), collisionShape(run.room().enemyAssets.bulletMask, {68, 412}))) << "Over the pool";
      place(run, position, {}, [&](RoomState& state) {
        if (!oneGun) return;
        findScene<HallScene>(state.scenes)->hall.pose = BossPose::ShootOne;
        findScene<HallScene>(state.scenes)->hall.ammo = 20;
      });
      i32 shots = 0;
      for (i32 tick = 0; tick < 900 && !run.player().dead(); ++tick) {
        run.step({});
        shots += hears(run, Sound::SubmachineGun) ? 1 : 0;
      }
      EXPECT_EQ(run.player().dead(), !safe);
      if (safe) EXPECT_GT(shots, 60);
    }
  }
}

// The last bullet flies along the line of the player and does nothing.
TEST_F(ShowdownTest, SuicideHurtsNobodyElse) {
  GameRun run(hall());
  place(run, {300, 148}, {}, [&](RoomState& state) {
    barDoors(run, state);
    for (auto& cat : findScene<HallScene>(state.scenes)->hall.panthers) cat.pose = PantherPose::Dead;
    findScene<HallScene>(state.scenes)->hall.guard.position = {100, 300};
    findScene<HallScene>(state.scenes)->hall.phase = HallPhase::Suicide;
    findScene<HallScene>(state.scenes)->hall.pose = BossPose::Die;
  });
  i32 banners = 0;
  for (i32 tick = 0; tick < 200; ++tick) {
    run.step({});
    banners += hears(run, Sound::MissionClear) ? 1 : 0;
  }
  EXPECT_FALSE(run.player().dead());
  EXPECT_EQ(banners, 1);
  EXPECT_EQ(findScene<HallScene>(run.player().state().scenes)->hall.phase, HallPhase::Silence);
  EXPECT_EQ(run.music(), Music::Static);
}

TEST_F(ShowdownTest, ElevatorWaitsForTheRevolver) {
  GameRun run(hall());
  place(run, {160, 130}, {}, [&](RoomState& state) {
    barDoors(run, state);
    for (auto& cat : findScene<HallScene>(state.scenes)->hall.panthers) cat.pose = PantherPose::Dead;
    findScene<HallScene>(state.scenes)->hall.guard.position = {100, 300};
    findScene<HallScene>(state.scenes)->hall.phase = HallPhase::Suicide;
    findScene<HallScene>(state.scenes)->hall.pose = BossPose::Die;
    findScene<HallScene>(state.scenes)->hall.boss = {224, 148};
  });
  MansionBot bot(run, true);
  ASSERT_TRUE(bot.playTo(HallPhase::Ringing));
  const auto before = run.player().position();
  i32 rings = 0;
  for (i32 tick = 0; tick < 140; ++tick) {
    run.step({.movement = {0, 1}, .attackPressed = true});
    rings += hears(run, Sound::PhoneRing) ? 1 : 0;
  }
  EXPECT_EQ(run.player().position(), before) << "He listens first";
  EXPECT_EQ(rings, 1);
  for (i32 tick = 0; tick < 200; ++tick) run.step({});
  EXPECT_FALSE(run.player().state().elevators.front().open());
  ASSERT_TRUE(bot.playTo(HallPhase::Call));
  EXPECT_EQ(bodySprite(run.player()).substr(0, 14), "sprPTakePhone_");
  ASSERT_TRUE(bot.playTo(HallPhase::GunLeft));
  EXPECT_FALSE(run.player().state().elevators.front().open());
  ASSERT_TRUE(bot.playTo(HallPhase::Armed));
  EXPECT_EQ(bodySprite(run.player()).substr(0, 15), "sprPWalkBossgun");
  // He cannot shoot with it or throw it away.
  for (i32 tick = 0; tick < 40; ++tick) run.step({.attackPressed = true, .secondaryPressed = tick % 10 == 0, .secondaryHeld = tick % 10 < 5, .secondaryReleased = tick % 10 == 5});
  EXPECT_TRUE(run.player().inventory().lastGun);
  EXPECT_TRUE(run.player().state().elevators.front().open());
  for (i32 tick = 0; tick < 900 && run.room().id == RoomId::MansionHall; ++tick) bot.step();
  EXPECT_EQ(run.room().id, RoomId::MansionBalcony);
}

TEST_F(ShowdownTest, OldManWaitsAtTheBalcony) {
  GameRun run(balcony());
  EXPECT_TRUE(run.player().inventory().lastGun);
  EXPECT_FALSE(run.room().elevators.empty());
  EXPECT_TRUE(run.room().elevators.front().destination.empty());
  for (i32 tick = 0; tick < 200; ++tick) run.step({});
  EXPECT_EQ(run.room().id, RoomId::MansionBalcony) << "This elevator does not go down again";
  const auto& state = run.player().state();
  for (i32 tick = 0; tick < 400 && findScene<BalconyScene>(state.scenes)->balcony.phase == BalconyPhase::Entry; ++tick) run.step({.movement = {0, -1}});
  ASSERT_EQ(findScene<BalconyScene>(state.scenes)->balcony.phase, BalconyPhase::Approach);
  for (i32 tick = 0; tick < 200 && !run.player().talking(); ++tick) run.step({.movement = {0, 1}});
  ASSERT_TRUE(run.player().talking());
  EXPECT_EQ(run.player().position(), glm::vec2(240, 144));
  EXPECT_FALSE(findScene<BalconyScene>(state.scenes)->balcony.death);
  finishConversation(run);
  for (i32 tick = 0; tick < 300 && !findScene<BalconyScene>(state.scenes)->balcony.death; ++tick) run.step({});
  ASSERT_TRUE(findScene<BalconyScene>(state.scenes)->balcony.death);
  EXPECT_TRUE(run.player().masked());
  EXPECT_EQ(run.music(), Music::Static);
  for (i32 tick = 0; tick < 400 && run.music() == Music::Static; ++tick) run.step({});
  EXPECT_EQ(run.music(), Music::ElectricDreams);
  EXPECT_FALSE(run.player().inventory().lastGun);
  for (i32 tick = 0; tick < 600 && !findScene<BalconyScene>(state.scenes)->balcony.maskThrown; ++tick) run.step({});
  EXPECT_FALSE(run.player().masked());
  EXPECT_EQ(run.player().position(), glm::vec2(224, 28));
  for (i32 tick = 0; tick < 1'200 && !findScene<BalconyScene>(state.scenes)->balcony.photo; ++tick) run.step({});
  ASSERT_TRUE(findScene<BalconyScene>(state.scenes)->balcony.photo);
  for (i32 tick = 0; tick < 440; ++tick) run.step({});
  EXPECT_LT(glm::distance(run.player().camera().center, findScene<BalconyScene>(state.scenes)->balcony.photo->position), 20) << "The view follows the photograph";
  EXPECT_LT(findScene<BalconyScene>(state.scenes)->balcony.photo->position.y, -200);
  // It leaves the view behind while the picture fades.
  for (i32 tick = 0; tick < 80 && !run.credits(); ++tick) run.step({});
  ASSERT_FALSE(run.credits());
  const auto photo = roomDraws(run.player(), "sprPhotoFlip");
  ASSERT_EQ(photo.size(), 1u);
  EXPECT_LT(photo.front().position.y, run.player().camera().center.y - 50);
}

TEST_F(ShowdownTest, CreditsShowAllNamesAndWaitForAClick) {
  EndCredits credits(loadEndCreditsArt(rooms));
  for (i32 tick = 0; tick < 320 * 16 - 10; ++tick) credits.step(true);
  EXPECT_EQ(credits.page(), 15u);
  EXPECT_FALSE(credits.rolls());
  EXPECT_FALSE(credits.finished());
  i32 steps = 0;
  for (; steps < 20'000 && !credits.rolledOut(); ++steps) credits.step(steps % 2 == 0);
  EXPECT_TRUE(credits.rolledOut());
  EXPECT_GT(steps, 6'000);
  for (i32 tick = 0; tick < 600; ++tick) credits.step(false);
  EXPECT_FALSE(credits.finished()) << "THE END stays";
  const auto scene = credits.scene(1, {480, 270});
  ASSERT_TRUE(scene.trail);
  EXPECT_EQ(scene.trail->draws.size(), 24u);
  std::set<u32> colors;
  for (const auto& blot : scene.trail->draws) colors.insert(blot.color);
  EXPECT_GT(colors.size(), 12u) << "Each blot is between white and yellow";
  for (const auto color : colors) EXPECT_EQ(color & 0xff00ffff, 0xff00ffff);
  credits.step(true);
  for (i32 tick = 0; tick < 40; ++tick) credits.step(false);
  EXPECT_TRUE(credits.finished());
  EXPECT_EQ(credits.volume(), 0);
}

// The screen of a MacBook is taller than 16:9.
TEST_F(ShowdownTest, CreditsFillEveryWindow) {
  EndCredits credits(loadEndCreditsArt(rooms));
  const std::array sizes{glm::vec2(480, 270), glm::vec2(480, 310), glm::vec2(640, 270)};
  const auto lines = [&](glm::vec2 size) {
    std::vector<f32> heights;
    for (const auto& draw : credits.scene(1, size).draws) {
      if (draw.texture == "fntCreditList") heights.push_back(draw.position.y);
    }
    return heights;
  };
  while (!credits.rolls()) credits.step(false);
  for (const auto size : sizes) {
    const auto scene = credits.scene(1, size);
    EXPECT_EQ(scene.camera.width, size.x);
    EXPECT_EQ(scene.camera.height, size.y);
    ASSERT_TRUE(scene.trail);
    EXPECT_EQ(scene.trail->size, glm::ivec2(size) * 3) << "The blots must stay round";
    EXPECT_NEAR(static_cast<f32>(scene.trail->draws.size()), 24 * size.x * size.y / (480 * 270), 0.5F);
    for (const auto y : lines(size)) EXPECT_GE(y, size.y - 16) << "The list must come from below the picture";
  }
  while (!credits.rolledOut()) credits.step(false);
  for (const auto size : sizes) {
    const auto heights = lines(size);
    ASSERT_FALSE(heights.empty());
    EXPECT_NEAR(std::ranges::max(heights), size.y * 0.5F, 16) << "THE END stays in the middle";
  }
}

TEST_F(ShowdownTest, CreditsFitIntoTheViewAndHaveTheirLetters) {
  const auto art = loadEndCreditsArt(rooms);
  for (const auto& page : art.words.pages) {
    expectFits(art.topic, page->topic);
    for (const auto& line : nameLines(page->names)) expectFits(art.name, line);
  }
  for (const auto& line : art.words.list) expectFits(art.list, line);
}

TEST_F(ShowdownTest, ChapterOpensWithItsTitleInBothCases) {
  const auto art = loadFrontEndArt(rooms);
  GameProgress progress;
  for (auto& record : progress.chapters) record.cleared = true;
  for (const bool intro : {false, true}) {
    FrontEnd front(art, progress);
    const auto wait = [&] {
      std::optional<FrontEndChoice> choice;
      for (i32 tick = 0; tick < 100 && !choice; ++tick) choice = front.step({});
      return choice;
    };
    wait();
    front.step({.direction = {0, 1}});
    front.step({.confirm = true});
    wait();
    ASSERT_TRUE(front.chapters());
    for (usize page = 15; page < chapterCount; ++page) {
      front.step({.direction = {-1, 0}});
      front.step({});
    }
    ASSERT_EQ(front.chapters()->chapter(), 15u);
    front.step({.confirm = true});
    if (front.chapters()->intro() != intro) front.step({.direction = {1, 0}});
    front.step({});
    ASSERT_EQ(front.chapters()->intro(), intro);
    front.step({.confirm = true});
    EXPECT_EQ(wait(), FrontEndChoice::Chapter);
  }
}

TEST_F(ShowdownTest, ListOfChaptersShowsNoMaskAndNoPoints) {
  EXPECT_EQ(chapterInfo(Chapter::Showdown).mask, noMask);
  GameProgress progress;
  for (auto& record : progress.chapters) record.cleared = true;
  ChapterScreen screen(progress);
  screen.step({});
  for (usize page = 15; page < chapterCount; ++page) {
    screen.step({.direction = {-1, 0}});
    screen.step({});
  }
  ASSERT_EQ(screen.chapter(), 15u);
  EXPECT_FALSE(screen.locked());
  screen.step({});
  screen.step({.confirm = true});
  for (i32 tick = 0; tick < 20; ++tick) screen.step({});
  std::vector<SpriteDraw> draws;
  screen.append(draws, loadFrontEndArt(rooms).chapters, {480, 270}, 1);
  const auto shows = [&](std::string_view sprite) { return std::ranges::any_of(draws, [&](const auto& draw) { return draw.texture.string().starts_with(sprite); }); };
  EXPECT_TRUE(shows("sprNoMask"));
  EXPECT_FALSE(shows("sprMaskDropFront"));
}

}
}
