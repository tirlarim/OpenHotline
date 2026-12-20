#include "TestSupport.hpp"
#include "scene/Producer.hpp"

namespace oh::test {
namespace {

constexpr auto entrance = "rmHouse1Downstairs.room";
constexpr auto upstairs = "rmHouse1Upstairs.room";

class CueTest : public GameTest {
protected:
  void SetUp() override {
    GameTest::SetUp();
    if (!IsSkipped()) station = loadRoom(rooms / "rmTrainstationEntrance.room");
  }

  RoomSession holding(WeaponKind weapon, CombatTrial kind) const {
    const auto trial = makeCombatTrial(station, kind, WeaponKind::None);
    return {station, trial.position(), trial.state(), {.weapon = weapon}, trial.facing()};
  }

  Room station;
};

TEST_F(CueTest, BreaksOnTheFirstEnemyAndStaysInTheNextOne) {
  auto player = holding(WeaponKind::Cue, CombatTrial::Strike);
  EXPECT_TRUE(bodySprite(player).starts_with("sprPWalkPool_"));
  for (i32 tick = 0; tick < 12; ++tick) player.step({.attackPressed = tick == 0});
  ASSERT_TRUE(player.state().enemies.front().corpse);
  EXPECT_EQ(player.inventory().weapon, WeaponKind::BrokenCue);
  EXPECT_FALSE(player.attacking());

  auto splinter = holding(WeaponKind::BrokenCue, CombatTrial::Strike);
  for (i32 tick = 0; tick < 12; ++tick) splinter.step({.attackPressed = tick == 0});
  const auto corpse = splinter.state().enemies.front().corpse;
  ASSERT_TRUE(corpse);
  EXPECT_TRUE(corpse == EnemySprite::BackImpaled || corpse == EnemySprite::FrontImpaled);
  EXPECT_TRUE(splinter.inventory().unarmed());
}

TEST_F(CueTest, HasTwoExecutions) {
  const auto execute = [&](WeaponKind weapon) {
    auto player = holding(weapon, CombatTrial::Execution);
    player.step({.executePressed = true});
    EXPECT_TRUE(player.executing());
    for (i32 tick = 0; tick < 200 && player.executing(); ++tick) {
      std::vector<SpriteDraw> draws;
      player.appendPlayerDraws(draws);
      player.step({});
    }
    EXPECT_FALSE(player.executing());
    return player;
  };
  const auto whole = execute(WeaponKind::Cue);
  EXPECT_EQ(whole.state().enemies.front().corpse, EnemySprite::DeadPierced);
  EXPECT_EQ(whole.inventory().weapon, WeaponKind::BrokenCue);
  const auto splinter = execute(WeaponKind::BrokenCue);
  EXPECT_EQ(splinter.state().enemies.front().corpse, EnemySprite::GroundImpaled);
  EXPECT_TRUE(splinter.inventory().unarmed());
  EXPECT_GT(splinter.score().points(), whole.score().points());
}

class VillaTest : public GameTest {
protected:
  void SetUp() override {
    GameTest::SetUp();
    if (!IsSkipped()) room = loadRoom(rooms / entrance);
  }

  // The player is back from upstairs and has listened to the producer.
  RoomSession fight(glm::vec2 place, PlayerInventory inventory = {}) const {
    auto state = RoomSession(room, place).state();
    for (auto& enemy : state.enemies) enemy.active = false;
    state.weapons.clear();
    RoomSession player(room, place, std::move(state), inventory);
    player.finishMission();
    player.arrive();
    for (i32 tick = 0; tick < 60 && !player.talking(); ++tick) player.step({});
    EXPECT_TRUE(player.talking());
    for (i32 tick = 0; tick < 60 && player.talking(); ++tick) player.step({.attackPressed = true});
    return player;
  }

  static const ProducerState& producer(const RoomSession& player) { return *findScene<ProducerScene>(player.state().scenes)->producer; }

  // Faces him and fires until a load knocks him down.
  static bool knockDown(RoomSession& player) {
    for (i32 tick = 0; tick < 900 && producer(player).phase != ProducerPhase::Down; ++tick) {
      const bool ready = producer(player).standing() && glm::distance(producer(player).position, player.position()) < 100;
      player.step({.look = cursorOver(player, producer(player).position), .attackHeld = ready, .attackPressed = ready});
    }
    return producer(player).phase == ProducerPhase::Down;
  }

  Room room;
};

TEST_F(VillaTest, BothFloorsHaveTheirGuardsAndWeapons) {
  const auto upper = loadRoom(rooms / upstairs);
  ASSERT_EQ(room.id, RoomId::VillaEntrance);
  ASSERT_EQ(upper.id, RoomId::VillaFloor);
  EXPECT_EQ(chapterOf(upper.id), Chapter::Decadence);
  EXPECT_EQ(room.enemies.size(), 9u);
  EXPECT_EQ(upper.enemies.size(), 10u);
  ASSERT_TRUE(upper.token);
  EXPECT_EQ(upper.token->letter, chapterInfo(Chapter::Decadence).letter);
  EXPECT_TRUE(std::ranges::contains(upper.weapons, WeaponKind::Cue, &WeaponDrop::kind));
  // One weapon is a different blade or club in every session.
  ASSERT_EQ(upper.randomWeapons.size(), 1u);
  const RoomSession visit(upper, upper.spawn);
  const auto blade = std::ranges::find(visit.state().weapons, upper.randomWeapons.front().position, &WeaponDrop::position);
  ASSERT_NE(blade, visit.state().weapons.end());
  EXPECT_TRUE(blade->kind >= WeaponKind::Club && blade->kind <= WeaponKind::Knife);
  EXPECT_FALSE(blade->untouched) << "Aubrey changes only the weapons that can be anything";
}

TEST_F(VillaTest, TheFrontDoorOpensOnlyInside) {
  auto state = RoomSession(room, {20, 496}).state();
  for (auto& enemy : state.enemies) enemy.active = false;
  RoomSession player(room, {20, 496}, std::move(state));
  walk(player, {1, 0}, 40);
  EXPECT_GT(player.position().x, 60);
  walk(player, {-1, 0}, 80);
  EXPECT_GT(player.position().x, 32);
}

TEST_F(VillaTest, ProducerWaitsBehindTheGateUntilTheMissionIsDone) {
  ASSERT_TRUE(findArt<ProducerArt>(room.scenes));
  const RoomSession player(room, room.spawn);
  EXPECT_FALSE(findScene<ProducerScene>(player.state().scenes)->producer);
  EXPECT_TRUE(std::ranges::contains(player.state().opened ? player.state().opened->obstacles : room.obstacles, findArt<ProducerArt>(room.scenes)->gateBounds));

  const auto back = fight({288, 240});
  EXPECT_FALSE(std::ranges::contains(room.geometry(back.state()).obstacles, findArt<ProducerArt>(room.scenes)->gateBounds));
  EXPECT_EQ(std::ranges::count_if(back.doors(), &DoorState::barred), 1);
  EXPECT_FALSE(back.stairsOpen());
  EXPECT_FALSE(back.carReady());
}

TEST_F(VillaTest, ProducerSpeaksOnlyOnceIfThePlayerWants) {
  auto state = RoomSession(room, {288, 240}).state();
  for (auto& enemy : state.enemies) enemy.active = false;
  GameRun run(rooms / entrance);
  rewindOpenings(run);
  run.setTrial(RoomSession(run.room(), {288, 240}, std::move(state)));
  const auto meet = [&] {
    RoomSession back = run.player();
    back.finishMission();
    back.arrive();
    run.setTrial(std::move(back));
  };
  const auto before = run.player();
  meet();
  for (i32 tick = 0; tick < 60 && !run.player().talking(); ++tick) run.step({});
  ASSERT_TRUE(run.player().conversation());
  finishConversation(run);
  run.setTrial(before);
  meet();
  expectRewind(run);
  EXPECT_EQ(producer(run.player()).phase, ProducerPhase::Fight);
}

TEST_F(VillaTest, ProducerRunsToThePlayerAndKillsHimWithHisFists) {
  auto player = fight({288, 300});
  i32 ticks = 0;
  for (; ticks < 600 && !player.dead(); ++ticks) player.step({});
  EXPECT_TRUE(player.dead()) << producer(player).position.x << ' ' << producer(player).position.y;
  EXPECT_GT(ticks, 30);
}

TEST_F(VillaTest, ProducerTakesAWeaponOutOfTheHands) {
  auto player = fight({288, 240}, {.weapon = WeaponKind::Bat});
  player.setInvulnerable(true);
  bool parried = false;
  for (i32 tick = 0; tick < 600 && !parried; ++tick) {
    player.step({.look = cursorOver(player, producer(player).position), .attackHeld = true, .attackPressed = true});
    parried = std::ranges::contains(player.state().sounds, Sound::Parry);
  }
  ASSERT_TRUE(parried);
  EXPECT_TRUE(player.inventory().unarmed());
  EXPECT_EQ(player.state().weapons.size(), 1u);
  EXPECT_EQ(producer(player).phase, ProducerPhase::Taunt);
}

TEST_F(VillaTest, OneBulletOnlyMakesHimLaugh) {
  auto player = fight({288, 240}, {.weapon = WeaponKind::Rifle, .ammo = 24});
  player.setInvulnerable(true);
  for (i32 tick = 0; tick < 300 && producer(player).phase != ProducerPhase::Taunt; ++tick) {
    player.step({.look = cursorOver(player, producer(player).position), .attackHeld = true});
  }
  EXPECT_EQ(producer(player).phase, ProducerPhase::Taunt);
  EXPECT_EQ(producer(player).strength, 2);
}

TEST_F(VillaTest, ThreeLoadsOfShotBringHimDownForGood) {
  auto player = fight({288, 240}, {.weapon = WeaponKind::Shotgun, .ammo = 60});
  player.setInvulnerable(true);
  for (i32 load = 0; load < 3; ++load) {
    SCOPED_TRACE(load);
    ASSERT_TRUE(knockDown(player));
    EXPECT_EQ(producer(player).weak, load > 0);
    EXPECT_EQ(producer(player).beaten, load == 2);
    // The player keeps his distance, so the producer gets up again.
    const auto away = player.position() - producer(player).position;
    for (i32 tick = 0; tick < 300 && producer(player).phase == ProducerPhase::Down; ++tick) player.step({.movement = tick < 4 ? away : glm::vec2(0)});
  }
  EXPECT_EQ(producer(player).phase, ProducerPhase::Beg);
  EXPECT_TRUE(player.talking());
}

TEST_F(VillaTest, TheGirlLeavesInTheArmsOfThePlayer) {
  auto player = fight({288, 240}, {.weapon = WeaponKind::Shotgun, .ammo = 60});
  player.setInvulnerable(true);
  for (i32 tick = 0; tick < 4'000 && producer(player).phase != ProducerPhase::Dead; ++tick) {
    const bool down = producer(player).phase == ProducerPhase::Down || producer(player).phase == ProducerPhase::Beg;
    const bool ready = producer(player).standing() && glm::distance(producer(player).position, player.position()) < 100 && tick % 2 == 0;
    player.step({.movement = down && producer(player).weak ? producer(player).position - player.position() : glm::vec2(0),
                 .look = cursorOver(player, producer(player).position), .attackHeld = ready, .attackPressed = ready || player.talking()});
    if (producer(player).phase != ProducerPhase::Finish) continue;
    EXPECT_TRUE(bodySprite(player).starts_with("sprBoss1Finish_"));
    auto drawn = player;
    drawn.aimAt({0, 60});
    EXPECT_EQ(drawn.facing(), producer(player).direction) << "The picture does not follow the mouse";
  }
  ASSERT_EQ(producer(player).phase, ProducerPhase::Dead);
  EXPECT_TRUE(player.inventory().unarmed());
  EXPECT_FALSE(player.carReady());

  const auto girl = findArt<ProducerArt>(room.scenes)->girl.front().position;
  const auto go = [&](glm::vec2 target, f32 near) {
    for (i32 tick = 0; tick < 1'500 && glm::distance(player.position(), target) > near; ++tick) {
      const auto path = room.geometry(player.state()).navigation.path(player.position(), target);
      player.step({.movement = (path.empty() ? target : path.front()) - player.position(), .look = cursorOver(player, target)});
    }
  };
  go(girl + glm::vec2(40, 20), 4);
  for (i32 tick = 0; tick < 400 && !player.talking(); ++tick) player.step({});
  ASSERT_TRUE(player.talking());
  for (i32 tick = 0; tick < 100 && player.talking(); ++tick) player.step({.attackPressed = true});
  for (i32 tick = 0; tick < 40; ++tick) player.step({});
  for (i32 tick = 0; tick < 200 && !(producer(player).girl == GirlPhase::Carried); ++tick) {
    player.step({.movement = girl - player.position(), .look = cursorOver(player, girl), .secondaryPressed = tick % 10 == 0});
  }
  ASSERT_TRUE((producer(player).girl == GirlPhase::Carried));
  EXPECT_TRUE(bodySprite(player).starts_with("sprPWalkGirlfriend_"));
  EXPECT_TRUE(player.carReady());
  EXPECT_TRUE(std::ranges::none_of(player.doors(), &DoorState::barred));
  const auto before = player.position();
  walk(player, {1, 0}, 20);
  EXPECT_LT(player.position().x - before.x, 32) << "She is heavy";
}

TEST_F(VillaTest, WholeMissionLeadsToTheBar) {
  const GameProgress before{.totalScore = 60'000, .chapters = {{{20'000, 10, true}, {20'000, 10, true}, {20'000, 10, true}}}, .masks = 0b1111, .mask = tonyMask};
  GameRun run(rooms / entrance, before);
  EXPECT_EQ(run.music(), Music::Hydrogen);
  // Finds the way around the walls and goes straight ahead where there is none.
  const auto toward = [&](glm::vec2 target) {
    const auto& player = run.player();
    const auto path = run.room().geometry(player.state()).navigation.path(player.position(), target);
    return (path.empty() ? target : path.front()) - player.position();
  };
  const auto clearFloor = [&] {
    for (i32 tick = 0; tick < 30'000 && run.player().remainingEnemies() > 0; ++tick) {
      run.setInvulnerable(true);
      const auto& player = run.player();
      const EnemyState* target = nullptr;
      f32 nearest = 0;
      for (const auto& enemy : player.state().enemies) {
        if (!enemy.active || (enemy.corpse && *enemy.corpse != EnemySprite::Crawl)) continue;
        const auto path = run.room().geometry(player.state()).navigation.path(player.position(), enemy.position);
        const auto distance = static_cast<f32>(path.size()) * 1'000 + glm::distance(enemy.position, player.position());
        if (target && distance >= nearest) continue;
        target = &enemy;
        nearest = distance;
      }
      if (!target) break;
      run.step({.movement = toward(target->position), .look = cursorOver(player, target->position), .attackHeld = true,
                .attackPressed = tick % 20 == 0, .executePressed = target->knockedOut && tick % 10 == 0});
    }
    EXPECT_EQ(run.player().remainingEnemies(), 0u);
  };
  const auto go = [&](glm::vec2 target, i32 steps) {
    for (i32 tick = 0; tick < steps && glm::distance(run.player().position(), target) > 6; ++tick) run.step({.movement = toward(target)});
  };
  walkTo(run, {1, 0}, 80);
  clearFloor();
  go({546, 320}, 2'000);
  for (i32 tick = 0; tick < 300 && run.room().id == RoomId::VillaEntrance; ++tick) run.step({.movement = {0, -1}});
  ASSERT_EQ(run.room().id, RoomId::VillaFloor);
  clearFloor();
  for (i32 tick = 0; tick < 300 && !run.player().missionDone(); ++tick) run.step({});
  ASSERT_TRUE(run.player().missionDone());
  go({546, 240}, 2'000);
  for (i32 tick = 0; tick < 300 && run.room().id == RoomId::VillaFloor; ++tick) run.step({.movement = {0, 1}});
  ASSERT_EQ(run.room().id, RoomId::VillaEntrance);

  EXPECT_EQ(run.music(), Music::Static);
  for (i32 tick = 0; tick < 100 && !run.player().talking(); ++tick) run.step({});
  ASSERT_TRUE(run.player().talking());
  EXPECT_EQ(run.music(), Music::Release);
  // A player who dies in this fight does not repeat the mission.
  run.retry();
  ASSERT_TRUE(findScene<ProducerScene>(run.player().state().scenes)->producer);
  EXPECT_EQ(findScene<ProducerScene>(run.player().state().scenes)->producer->phase, ProducerPhase::Arrival);
  EXPECT_EQ(run.player().remainingEnemies(), 0u);

  const auto& producer = [&]() -> const ProducerState& { return *findScene<ProducerScene>(run.player().state().scenes)->producer; };
  auto state = run.player().state();
  run.setTrial(RoomSession(run.room(), run.player().position(), std::move(state), {.weapon = WeaponKind::Shotgun, .ammo = 60}, 0, run.player().score()));
  for (i32 tick = 0; tick < 8'000 && producer().phase != ProducerPhase::Dead; ++tick) {
    run.setInvulnerable(true);
    const bool down = producer().weak && (producer().phase == ProducerPhase::Down || producer().phase == ProducerPhase::Beg);
    const bool fire = producer().standing() && glm::distance(producer().position, run.player().position()) < 90 && tick % 2 == 0;
    run.step({.movement = down ? producer().position - run.player().position() : glm::vec2(0), .look = cursorOver(run.player(), producer().position),
              .attackHeld = fire, .attackPressed = fire || run.player().talking()});
  }
  ASSERT_EQ(producer().phase, ProducerPhase::Dead);
  const auto girl = findArt<ProducerArt>(run.room().scenes)->girl.front().position;
  go(girl + glm::vec2(44, 24), 3'000);
  for (i32 tick = 0; tick < 400 && !run.player().talking(); ++tick) run.step({});
  finishConversation(run);
  for (i32 tick = 0; tick < 300 && !(producer().girl == GirlPhase::Carried); ++tick) {
    run.step({.movement = girl - run.player().position(), .look = cursorOver(run.player(), girl), .secondaryPressed = tick % 10 == 0});
  }
  ASSERT_TRUE((producer().girl == GirlPhase::Carried));
  go({80, 496}, 4'000);
  for (i32 tick = 0; tick < 900 && !run.results(); ++tick) run.step({.movement = {-1, 0}});
  ASSERT_TRUE(run.results());
  EXPECT_EQ(run.results()->summary.chapter, Chapter::Decadence);
  EXPECT_EQ(run.results()->summary.kills.defeated, 19);
  for (i32 tick = 0; tick < 6'000 && run.results(); ++tick) run.step({.attackPressed = tick % 2 == 0});
  EXPECT_EQ(run.room().id, RoomId::Bar);
}

TEST_F(GameTest, DonJuanKillsWithDoors) {
  const auto station = loadRoom(rooms / "rmTrainstationEntrance.room");
  for (const auto mask : {richardMask, donJuanMask}) {
    SCOPED_TRACE(mask);
    const auto trial = makeDoorTrial(station, doorAt(station, {256, 197}), DoorTrial::PlayerSlam);
    RoomSession player(station, trial.position(), trial.state());
    player.wearMask(mask);
    const auto victim = std::ranges::find(trial.state().enemies, true, &EnemyState::active) - trial.state().enemies.begin();
    for (i32 tick = 0; tick < 40; ++tick) player.step({.movement = {0, -1}});
    const auto& enemy = player.state().enemies[static_cast<usize>(victim)];
    EXPECT_EQ(enemy.corpse.has_value(), mask == donJuanMask);
    EXPECT_EQ(enemy.knockedOut, mask != donJuanMask);
  }
}

}
}
