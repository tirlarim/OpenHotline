#include "MissionBot.hpp"
#include "scene/Angles.hpp"
#include "scene/Biker.hpp"
#include "scene/Telephone.hpp"

namespace oh::test {
namespace {

class BruteTest : public GameTest {
protected:
  void SetUp() override {
    GameTest::SetUp();
    if (!IsSkipped()) station = loadRoom(rooms / "rmTrainstationEntrance.room");
  }

  RoomSession meet(EnemyKind kind, f32 distance, PlayerInventory inventory = {}) const {
    constexpr glm::vec2 place{160, 230};
    auto state = RoomSession(station, place).state();
    for (auto& enemy : state.enemies) enemy.active = false;
    state.weapons.clear();
    auto& enemy = state.enemies.front();
    enemy = spawnEnemy({kind, place + glm::vec2(distance, 0), 180}, state.random);
    enemy.checkDelay = 0;
    return {station, place, std::move(state), inventory};
  }

  static const EnemyState& other(const RoomSession& player) { return player.state().enemies.front(); }

  static constexpr glm::vec2 ahead{60, 0};
  Room station;
};

TEST_F(BruteTest, HisFistsKill) {
  auto player = meet(EnemyKind::Brute, 90);
  bool swung = false;
  for (i32 tick = 0; tick < 200 && !player.dead(); ++tick) {
    player.step({});
    swung |= other(player).sprite() == EnemySprite::BruteAttack;
  }
  EXPECT_TRUE(player.dead());
  EXPECT_TRUE(swung);
}

TEST_F(BruteTest, OnlyBulletsStopHim) {
  auto fighter = meet(EnemyKind::Brute, 24, {.weapon = WeaponKind::Bat});
  fighter.setInvulnerable(true);
  for (i32 tick = 0; tick < 60; ++tick) fighter.step({.look = ahead, .attackPressed = tick % 25 == 0, .executePressed = tick % 10 == 0});
  EXPECT_FALSE(other(fighter).corpse);
  EXPECT_FALSE(other(fighter).knockedOut);
  EXPECT_FALSE(fighter.executing());

  auto thrower = meet(EnemyKind::Brute, 60, {.weapon = WeaponKind::Bat});
  thrower.setInvulnerable(true);
  thrower.step({.look = ahead, .secondaryPressed = true, .secondaryHeld = true});
  thrower.step({.look = ahead, .secondaryReleased = true});
  for (i32 tick = 0; tick < 20; ++tick) thrower.step({.look = ahead});
  EXPECT_FALSE(other(thrower).knockedOut);

  const auto shoot = [&](i32 bullets) {
    auto shooter = meet(EnemyKind::Brute, 90, {.weapon = WeaponKind::Rifle, .ammo = bullets});
    shooter.setInvulnerable(true);
    i32 steps = 0;
    for (; steps < 800 && !other(shooter).corpse; ++steps) shooter.step({.look = ahead, .attackHeld = true, .attackPressed = steps == 0});
    EXPECT_TRUE(other(shooter).corpse) << bullets << " bullets";
    EXPECT_EQ(shooter.score().summary(0).boldness, 150) << "He hunts the player, but he does not count himself";
    EXPECT_TRUE(shooter.score().summary(0).feats.empty());
    EXPECT_GT(shooter.state().effects.flash, 0);
    for (i32 tick = 0; tick < 100; ++tick) shooter.step({});
    EXPECT_EQ(other(shooter).corpse, EnemySprite::BruteDead);
    EXPECT_EQ(shooter.score().summary(0).kills.defeated, 1);
    return steps;
  };
  EXPECT_GT(shoot(1), 300) << "One bullet lets him bleed to death";
  EXPECT_LT(shoot(12), 80);
}

TEST_F(BruteTest, DogsTrustTed) {
  auto player = meet(EnemyKind::Dog, 80);
  player.wearMask(tedMask);
  for (i32 tick = 0; tick < 300; ++tick) player.step({});
  EXPECT_FALSE(player.dead());
  EXPECT_EQ(other(player).mode, EnemyMode::Patrol);

  auto stranger = meet(EnemyKind::Dog, 80);
  for (i32 tick = 0; tick < 300 && !stranger.dead(); ++tick) stranger.step({});
  EXPECT_TRUE(stranger.dead());
}

class BikerTest : public GameTest {
protected:
  void SetUp() override {
    GameTest::SetUp();
    if (!IsSkipped()) office = loadRoom(rooms / "rmPhoneHomUpstairs.room");
  }

  static bool waits(const GameRun& run) { return biker(run).phase == BikerPhase::Computer; }
  static const BikerState& biker(const GameRun& run) { return findScene<BikerScene>(run.player().state().scenes)->biker; }

  // Comes through the door and listens to the biker.
  static void enter(GameRun& run) {
    run.setTrial(RoomSession(run.room(), {320, 100}, run.player().state(), {}, 0, run.player().score()));
    for (i32 tick = 0; tick < 300 && !run.player().talking(); ++tick) run.step({});
    ASSERT_TRUE(run.player().talking());
    finishConversation(run);
    run.step({});
    ASSERT_EQ(biker(run).phase, BikerPhase::Fight);
  }

  // Plays the fight: takes the club, waits for the cleaver to stick and strikes then.
  static void fight(GameRun& run) {
    const auto bag = findArt<BikerArt>(run.room().scenes)->bag.frames.front().position;
    for (i32 tick = 0; tick < 20'000 && biker(run).phase != BikerPhase::Dead; ++tick) {
      run.setInvulnerable(true);
      const auto& player = run.player();
      const auto& boss = biker(run);
      PlayerInput input;
      if (!findScene<BikerScene>(player.state().scenes)->clubTaken) {
        input.movement = bag - player.position();
        input.secondaryPressed = input.secondaryHeld = tick % 10 == 0;
        input.secondaryReleased = tick % 10 == 1;
      } else if (boss.phase == BikerPhase::Pry || boss.phase == BikerPhase::Crawl) {
        const auto target = boss.phase == BikerPhase::Pry ? boss.cleaver->position : boss.position;
        input.look = cursorOver(player, target);
        if (glm::distance(target, player.position()) > (boss.phase == BikerPhase::Pry ? 22 : 4)) input.movement = target - player.position();
        input.attackPressed = boss.phase == BikerPhase::Pry && tick % 20 == 0;
      }
      if (player.talking()) input = {.attackPressed = tick % 10 == 0};
      run.step(input);
    }
  }

  Room office;
};

TEST_F(BikerTest, ThreatensAndLocksTheDoor) {
  GameRun run(rooms / "rmPhoneHomUpstairs.room");
  ASSERT_TRUE(findScene<BikerScene>(run.player().state().scenes));
  EXPECT_TRUE(waits(run));
  EXPECT_EQ(run.music(), Music::Static);
  for (i32 tick = 0; tick < 200; ++tick) run.step({});
  EXPECT_TRUE(waits(run)) << "He does not see through the wall";
  EXPECT_LT(run.player().musicVolume(), 0.7F);
  enter(run);
  EXPECT_EQ(run.music(), Music::Release);
  EXPECT_TRUE(std::ranges::all_of(run.player().doors(), &DoorState::barred));
  EXPECT_FALSE(run.player().missionDone());
  run.retry();
  EXPECT_FALSE(waits(run)) << "A retry starts in front of him";
  EXPECT_NE(biker(run).phase, BikerPhase::Dead);
}

TEST_F(BikerTest, ThreatensOnlyOnceIfThePlayerWants) {
  GameRun run(rooms / "rmPhoneHomUpstairs.room");
  rewindOpenings(run);
  enter(run);
  run.retry();
  expectRewind(run);
  EXPECT_EQ(biker(run).phase, BikerPhase::Fight);
  EXPECT_TRUE(std::ranges::all_of(run.player().doors(), &DoorState::barred));
}

TEST_F(BikerTest, HisCleaverKills) {
  GameRun run(rooms / "rmPhoneHomUpstairs.room");
  enter(run);
  i32 steps = 0;
  for (; steps < 1'500 && !run.player().dead(); ++steps) run.step({});
  EXPECT_TRUE(run.player().dead());
  EXPECT_GT(steps, 20);
  for (i32 tick = 0; tick < 200; ++tick) run.step({});
}

TEST_F(BikerTest, DiesOfTwoHitsAndOneLastBlow) {
  GameRun run(rooms / "rmPhoneHomUpstairs.room");
  enter(run);
  fight(run);
  ASSERT_EQ(biker(run).phase, BikerPhase::Dead);
  EXPECT_EQ(biker(run).energy, 0);
  EXPECT_TRUE(run.player().missionDone());
  EXPECT_FALSE(run.player().dead());
  EXPECT_EQ(run.player().inventory().weapon, WeaponKind::Club);
  EXPECT_TRUE(std::ranges::none_of(run.player().doors(), &DoorState::barred));
  EXPECT_EQ(run.music(), Music::Static);
  EXPECT_FALSE(roomDraws(run.player(), "sprBoss2Clubbed_").empty());
}

TEST_F(BikerTest, BagHasAnotherClubForAPlayerWhoLostHis) {
  auto state = RoomSession(office, office.spawn).state();
  findScene<BikerScene>(state.scenes)->clubTaken = true;
  findScene<BikerScene>(state.scenes)->biker.phase = BikerPhase::Fight;
  const auto bag = findArt<BikerArt>(office.scenes)->bag.frames.front().position;
  const auto take = [&](WeaponKind weapon) {
    RoomSession player(office, bag, state, {.weapon = weapon});
    player.step({.secondaryPressed = true, .secondaryHeld = true});
    player.step({.secondaryReleased = true});
    return player;
  };
  EXPECT_EQ(take(WeaponKind::None).inventory().weapon, WeaponKind::Club);
  EXPECT_EQ(take(WeaponKind::Club).inventory().weapon, WeaponKind::None) << "He throws the one that he has";
}

TEST_F(BikerTest, NeighborsLeadsOverFourFloorsToTheOfficeAndTheBar) {
  GameRun run(rooms / "rmBuildingFloor1.room", {.totalScore = 100'000, .masks = 0b11111111, .mask = tonyMask});
  EXPECT_EQ(run.music(), Music::Hydrogen);
  MissionBot bot(run);
  walkTo(run, {1, 0}, 140);
  bot.carry({.weapon = WeaponKind::Rifle, .ammo = 1'000'000});
  const auto take = [&](RoomId next) {
    const auto stairs = *std::ranges::find(run.room().stairs, next, [](const auto& stairway) { return roomIdOf(stairway.destination); });
    bot.go(stairs.arrival);
    bot.leave(stairs.direction, next);
  };
  i32 kills = 0;
  for (const auto floor : {RoomId::CondoFloor1, RoomId::CondoFloor2, RoomId::CondoFloor3, RoomId::CondoFloor4}) {
    SCOPED_TRACE(roomName(floor));
    ASSERT_EQ(run.room().id, floor);
    kills += static_cast<i32>(run.room().enemies.size());
    EXPECT_EQ(std::ranges::count(run.room().enemies, EnemyKind::Brute, &EnemySpawn::kind), 1);
    bot.clearFloor();
    run.step({});
    EXPECT_FALSE(run.player().missionDone());
    if (floor == RoomId::CondoFloor3) {
      // Nobody has to go back, and the dead stay dead.
      take(RoomId::CondoFloor2);
      EXPECT_EQ(run.player().remainingEnemies(), 0u);
      EXPECT_FALSE(run.player().missionDone());
      take(RoomId::CondoFloor3);
    }
    if (floor != RoomId::CondoFloor4) take(static_cast<RoomId>(static_cast<i32>(floor) + 1));
  }

  // The telephone rings after a while.
  bool rings = false;
  for (i32 tick = 0; tick < 400; ++tick) {
    run.step({});
    rings |= std::ranges::contains(run.player().state().sounds, Sound::PhoneRing);
  }
  EXPECT_TRUE(rings);
  const auto phone = findArt<TelephoneArt>(run.room().scenes)->frames.front().position;
  bot.go({304, 84});
  for (i32 tick = 0; tick < 10; ++tick) run.step({.movement = {0, -1}});
  run.step({.look = cursorOver(run.player(), phone)});
  run.step({.look = cursorOver(run.player(), phone), .attackPressed = true});
  ASSERT_TRUE(run.player().talking());
  EXPECT_TRUE(bodySprite(run.player()).starts_with("sprPTakePhone_"));
  EXPECT_TRUE(run.player().missionDone());
  finishConversation(run);
  for (const auto floor : {RoomId::CondoFloor3, RoomId::CondoFloor2, RoomId::CondoFloor1}) {
    take(floor);
    EXPECT_TRUE(run.player().missionDone());
    EXPECT_EQ(run.player().remainingEnemies(), 0u);
  }
  bot.go({80, 270});
  for (i32 tick = 0; tick < 900 && run.room().id == RoomId::CondoFloor1; ++tick) run.step({.movement = {-1, 0}});
  ASSERT_EQ(run.room().id, RoomId::PhoneCompanyEntrance);
  EXPECT_FALSE(run.player().missionDone());
  EXPECT_EQ(run.music(), Music::Static);

  const auto ride = [&](RoomId next) {
    const auto& elevator = run.room().elevators.front();
    const auto out = directionVector(elevator.floor.rotation + 90);
    const auto front = elevator.floor.position + 64.0F * out;
    for (i32 tick = 0; tick < 1'500 && glm::distance(run.player().position(), front) > 8; ++tick) {
      const auto way = front - run.player().position();
      run.step({.movement = std::abs(way.y) > 4 && std::abs(way.x) < 130 ? glm::vec2(0, way.y) : way});
    }
    for (i32 tick = 0; tick < 300 && run.room().id != next; ++tick) run.step({.movement = tick < 40 ? -out : glm::vec2(0)});
    ASSERT_EQ(run.room().id, next);
    for (i32 tick = 0; tick < 110; ++tick) run.step({});
  };
  ride(RoomId::PhoneCompanyOffice);
  EXPECT_FALSE(run.player().ride()) << "The elevator does not go back before the fight";
  enter(run);
  fight(run);
  ASSERT_TRUE(run.player().missionDone());
  auto state = run.player().state();
  run.setTrial(RoomSession(run.room(), run.room().elevators.front().floor.position + 64.0F * directionVector(run.room().elevators.front().floor.rotation + 90),
                           std::move(state), {}, 0, run.player().score()));
  ride(RoomId::PhoneCompanyEntrance);
  EXPECT_TRUE(run.player().missionDone());
  run.setTrial(RoomSession(run.room(), run.room().spawn, run.player().state(), {}, 0, run.player().score()));
  bot.finish({0, 1}, Chapter::Neighbors, kills, RoomId::SecondBar);
}

}
}
