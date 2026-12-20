#include "MissionBot.hpp"

#include "scene/Angles.hpp"
#include "scene/Home.hpp"
#include "scene/Mask.hpp"
#include "scene/Shop.hpp"
#include "scene/Van.hpp"

namespace oh::test {
namespace {

class OfficeTest : public MetroTest {
protected:
  // Leaves nobody alive on this floor.
  static WalkRoomState emptied(const WalkRoom& room) {
    auto state = WalkSession(room, room.spawn).state();
    for (auto& enemy : state.enemies) enemy.active = false;
    return state;
  }

  // Steps into the elevator at the lower end of the floor and waits there.
  static void ride(WalkRun& run, RoomId next) {
    for (i32 tick = 0; tick < 300 && run.room().id != next; ++tick) run.step({.movement = {0, tick < 40 ? 1.0F : 0.0F}});
    ASSERT_EQ(run.room().id, next);
  }

  // The van stands in the entrance, and its driver is alive.
  static const std::optional<VanState>& attack(const WalkSession& player) { return findScene<VanScene>(player.state().scenes)->attack; }
  static bool besieged(const WalkSession& player) { return attack(player) && !attack(player)->over; }

  // Fights until the driver is dead or until he does something else. Returns the number of his men.
  static i32 fightVan(WalkRun& run, VanPhase last = VanPhase::Burning) {
    MissionBot bot(run);
    bot.carry({.weapon = WeaponKind::Rifle, .ammo = 1'000'000});
    for (i32 tick = 0; tick < 20'000 && besieged(run.player()); ++tick) {
      if (last != VanPhase::Burning && attack(run.player())->phase == last) break;
      run.setInvulnerable(true);
      const auto& van = *attack(run.player());
      if (van.fights() && run.player().remainingEnemies() > 0) {
        bot.clearFloor();
        continue;
      }
      WalkInput input;
      if (run.player().talking()) input.attackPressed = tick % 15 == 0;
      else if (van.phase == VanPhase::Kneel) input.movement = bot.toward(van.driver - glm::vec2(0, 4));
      else if (van.fights() && glm::distance(run.player().position(), field) > 5) input.movement = bot.toward(field);
      run.step(input);
    }
    EXPECT_EQ(attack(run.player())->phase, last);
    return static_cast<i32>(attack(run.player())->landed);
  }

  static constexpr glm::vec2 cabin{464, 488};
  // Away from the way of the van.
  static constexpr glm::vec2 field{296, 300};
};

// Walks straight from one point to the next one.
void walkAlong(WalkRun& run, std::initializer_list<glm::vec2> points) {
  for (const auto point : points) {
    for (i32 tick = 0; tick < 400 && glm::distance(run.player().position(), point) > 4; ++tick) {
      run.step({.movement = run.player().talking() ? glm::vec2(0) : point - run.player().position(), .attackPressed = run.player().talking() && tick % 15 == 0});
    }
    ASSERT_LE(glm::distance(run.player().position(), point), 4) << point.x << ' ' << point.y;
  }
}

TEST_F(MetroTest, TwelfthMorningHasADeadManInTheKitchen) {
  WalkRun run(rooms / "rmSequence12.room");
  EXPECT_EQ(run.music(), Music::DeepCover);
  EXPECT_TRUE(findArt<HomeArt>(run.room().scenes)->papers.empty());
  EXPECT_GT(roomDraws(run.player(), "sprGirlfriendEating_").size(), 0u);
  EXPECT_GT(roomDraws(run.player(), "sprFatCorpseEat_").size(), 0u);
  for (i32 tick = 0; tick < 300; ++tick) run.step({});
  EXPECT_FALSE(run.player().talking()) << "He does not see the player in the bedroom";
  walkAlong(run, {{472, 384}, {472, 312}});
  for (i32 tick = 0; tick < 100 && !run.player().talking(); ++tick) run.step({.movement = {0, -1}});
  ASSERT_TRUE(run.player().talking());
  const auto place = run.player().position();
  EXPECT_LT(glm::distance(place, *findArt<HomeArt>(run.room().scenes)->corpse), 80);
  finishConversation(run);
  EXPECT_FALSE(run.player().inventory().order);
  walkAlong(run, {{472, 296}, {336, 296}, {265, 296}, {262, 204}, {262, 172}});
  EXPECT_FALSE(run.player().talking()) << "He speaks only once";
  run.step({.look = glm::vec2(0, -24)});
  run.step({.look = glm::vec2(0, -24), .attackPressed = true});
  ASSERT_TRUE(run.player().talking());
  EXPECT_TRUE(run.player().inventory().order);
  finishConversation(run);
  walkAlong(run, {{262, 204}, {265, 296}, {336, 296}, {336, 230}, {352, 122}, {550, 122}, {550, 60}});

  for (i32 tick = 0; tick < 200 && run.room().id == RoomId::TwelfthHome; ++tick) run.step({.movement = {-1, 0}});
  ASSERT_EQ(run.room().id, RoomId::TwelfthHomeHall);
  EXPECT_EQ(run.music(), Music::DeepCover);
  walkAlong(run, {{380, 60}, {380, 210}, {600, 210}});
  EXPECT_TRUE(run.player().carReady());
  const auto& door = run.room().car->doorway;
  for (i32 tick = 0; tick < 400 && !run.chapterTitle(); ++tick) {
    const auto up = (door.top + door.bottom) * 0.5F - run.player().position().y;
    run.step({.movement = std::abs(up) > 4 && run.player().car().phase == CarPhase::Parked ? glm::vec2(0, up) : glm::vec2(1, 0)});
  }
  ASSERT_TRUE(run.chapterTitle());
  EXPECT_EQ(run.chapterTitle()->chapter(), Chapter::Deadline);
  EXPECT_EQ(run.music(), Music::Hydrogen);
  for (i32 tick = 0; tick < 2'000 && run.chapterTitle(); ++tick) run.step({});
  EXPECT_EQ(run.room().id, RoomId::OfficeEntrance);
  EXPECT_EQ(run.player().hud().title(), chapterText(Chapter::Deadline).street);
}

TEST_F(MetroTest, ThirdVisitToTheBarEndsTheTwelfthChapter) {
  WalkRun run(rooms / "rmBar3.room");
  EXPECT_EQ(chapterOf(run.room().id), Chapter::Deadline);
  EXPECT_EQ(run.music(), Music::Daisuke);
  const auto& table = findArt<ShopArt>(run.room().scenes)->deadTable;
  const auto pose = [&] { return roomDraws(run.player(), "sprDeadGuysTable_").back().texture; };
  walkAlong(run, {{500, 224}});
  EXPECT_FALSE(run.player().talking()) << "The dead are quiet at first";
  walkAlong(run, {{424, 200}, {424, 80}});
  run.step({.attackPressed = true});
  ASSERT_TRUE(run.player().talking());
  EXPECT_LT(glm::distance(viewOffset(run.player(), run.player().position()), glm::vec2(0)), 60);
  finishConversation(run);
  for (i32 tick = 0; tick < 60; ++tick) run.step({.secondaryPressed = tick % 10 == 0});
  EXPECT_FALSE(run.player().talking());
  EXPECT_FALSE(findScene<ShopScene>(run.player().state().scenes)->shop.giftTaken) << "There is no drink this time";
  EXPECT_EQ(pose(), table.front().texture);
  walkAlong(run, {{424, 224}});
  for (i32 tick = 0; tick < 60 && !run.player().talking(); ++tick) run.step({.movement = {1, 0}});
  ASSERT_TRUE(run.player().talking());
  for (i32 tick = 0; tick < 40; ++tick) run.step({});
  EXPECT_EQ(pose(), table[5].texture) << "The men look up";
  finishConversation(run);
  for (i32 tick = 0; tick < 40; ++tick) run.step({});
  EXPECT_EQ(pose(), table.front().texture);
  for (i32 tick = 0; tick < 400 && !run.drive(); ++tick) run.step({.movement = {1, 0}});
  ASSERT_TRUE(run.drive());
  for (i32 tick = 0; tick < 400 && run.drive(); ++tick) run.step({});
  EXPECT_FALSE(run.finished());
  ASSERT_TRUE(run.partTitle()) << "The thirteenth chapter opens the fourth part";
  EXPECT_EQ(run.partTitle()->chapter(), Chapter::Trauma);
}

TEST_F(MetroTest, ShotsOfPeterAreHeardOnlyNearby) {
  const auto room = loadWalkRoom(rooms / "rmTrainstationEntrance.room");
  ASSERT_FALSE(room.maskSlipCovers[peterMask].empty());
  constexpr glm::vec2 place{160, 230};
  const auto comes = [&](i32 mask, f32 distance) {
    auto state = WalkSession(room, place).state();
    for (auto& enemy : state.enemies) enemy.active = false;
    auto& guard = state.enemies.front();
    guard = spawnEnemy({EnemyKind::Guard, place + glm::vec2(distance, 0), 0}, state.random);
    // He does not look around before he hears the shot.
    guard.checkDelay = 600;
    WalkSession player(room, place, std::move(state), {.weapon = WeaponKind::Rifle, .ammo = 24}, 180);
    player.wearMask(mask);
    player.step({.look = glm::vec2(-60, 0), .attackPressed = true});
    return player.state().enemies.front().alerted();
  };
  EXPECT_TRUE(comes(richardMask, 130));
  EXPECT_FALSE(comes(peterMask, 130));
  EXPECT_TRUE(comes(peterMask, 80));
}

TEST_F(OfficeTest, ElevatorPastTheEdgeOfTheRoomTakesThePlayerToItsMiddle) {
  WalkRun run(rooms / "rmOfficeEntrance.room");
  run.setTrial(WalkSession(run.room(), {464, 430}, emptied(run.room())));
  ride(run, RoomId::OfficeFloor2);
  EXPECT_LT(glm::distance(run.player().position(), cabin), 3);
  EXPECT_FALSE(run.player().ride());
  // A sentry looks at the door from the other side. A shot out of the cabin hits him.
  auto state = run.player().state();
  for (auto& enemy : state.enemies) enemy.active = glm::distance(enemy.position, glm::vec2(460, 432)) < 1;
  ASSERT_EQ(remainingEnemies(state), 1u);
  run.setTrial(WalkSession(run.room(), cabin, std::move(state), {.weapon = WeaponKind::Rifle, .ammo = 24}, 90));
  for (i32 tick = 0; tick < 200 && run.player().remainingEnemies() > 0; ++tick) {
    run.setInvulnerable(true);
    run.step({.look = glm::vec2(-4, -56), .attackHeld = tick > 120});
  }
  EXPECT_EQ(run.player().remainingEnemies(), 0u);
}

TEST_F(OfficeTest, ElevatorWaitsUntilThePlayerLetsGoOfHisShield) {
  WalkRun run(rooms / "rmOfficeFloor2.room");
  auto state = emptied(run.room());
  auto& man = state.enemies.front();
  man = spawnEnemy({EnemyKind::Guard, {464, 410}, 90}, state.random);
  man.knockedOut = true;
  man.recovery = 600;
  run.setTrial(WalkSession(run.room(), {464, 410}, std::move(state), {.weapon = WeaponKind::Pistol, .ammo = 13}, 270));
  run.step({.executePressed = true});
  ASSERT_TRUE(run.player().shielded());
  for (i32 tick = 0; tick < 300; ++tick) run.step({.movement = {0, run.player().position().y < cabin.y ? 1.0F : 0.0F}});
  EXPECT_EQ(run.room().id, RoomId::OfficeFloor2) << "The man would be gone on the next floor";
  EXPECT_TRUE(run.player().shielded());
  EXPECT_TRUE(run.player().state().elevators.front().open());
  run.step({.secondaryPressed = true});
  for (i32 tick = 0; tick < 100 && run.player().shielded(); ++tick) run.step({});
  ASSERT_FALSE(run.player().shielded());
  EXPECT_TRUE(run.player().state().enemies.front().corpse);
  ride(run, RoomId::OfficeFloor3);
}

TEST_F(OfficeTest, LetterLiesInTheDarkRoomWithTheProjector) {
  const auto room = loadWalkRoom(rooms / "rmOfficeFloor2.room");
  ASSERT_TRUE(room.token);
  EXPECT_EQ(room.token->letter, chapterInfo(Chapter::Deadline).letter);
  const auto place = room.token->frames.front().position;
  ASSERT_FALSE(room.navigation.path({464, 430}, place + glm::vec2(4, 14)).empty());
  WalkSession player(room, place + glm::vec2(4, 14), emptied(room));
  const auto shade = roomDraws(player, "sprProjectorLight_");
  ASSERT_EQ(shade.size(), 1u);
  EXPECT_TRUE(shade.front().subtract);
  EXPECT_LT(shade.front().depth, room.body.front().depth) << "The player is in the dark as well";
  walk(player, {0, -1}, 8);
  player.step({.secondaryPressed = true, .secondaryHeld = true});
  player.step({.secondaryReleased = true});
  EXPECT_TRUE(player.state().letterTaken);
}

class VanTest : public OfficeTest {
protected:
  void SetUp() override {
    OfficeTest::SetUp();
    if (!IsSkipped()) run = std::make_unique<WalkRun>(rooms / "rmOfficeEntrance.room");
  }

  const WalkSession& player() const { return run->player(); }
  const VanState& van() const { return *attack(player()); }

  void put(glm::vec2 place, WalkRoomState state, PlayerInventory inventory = {}) {
    run->setTrial(WalkSession(run->room(), place, std::move(state), inventory, 90, player().score()));
  }

  // The player comes back from the other floors and walks up until the van appears.
  void comeBack(glm::vec2 place, PlayerInventory inventory = {}) {
    auto state = emptied(run->room());
    state.missionDone = true;
    put({place.x, 296}, std::move(state), inventory);
    for (i32 tick = 0; tick < 60 && !attack(player()); ++tick) run->step({.movement = {0, -1}});
    ASSERT_TRUE(attack(player()));
  }

  // Waits without dying.
  void waitFor(VanPhase phase, i32 limit = 2'000) {
    for (i32 tick = 0; tick < limit && van().phase != phase; ++tick) {
      run->setInvulnerable(true);
      run->step({});
      heard.insert(heard.end(), run->sounds().begin(), run->sounds().end());
    }
    ASSERT_EQ(van().phase, phase);
  }

  // The men leave the van and are gone at once.
  void loseAllMen() {
    for (i32 tick = 0; tick < 3'000 && van().fights(); ++tick) {
      if (player().remainingEnemies() > 0) {
        auto state = player().state();
        for (auto& enemy : state.enemies) enemy.active = false;
        put(player().position(), std::move(state), player().inventory());
      }
      run->setInvulnerable(true);
      run->step({});
    }
    ASSERT_EQ(van().phase, VanPhase::Surrender);
    run->setInvulnerable(false);
  }

  usize count(Sound sound) const { return static_cast<usize>(std::ranges::count(heard, sound)); }

  std::unique_ptr<WalkRun> run;
  std::vector<Sound> heard;
};

TEST_F(VanTest, WaitsUntilThePlayerWalksUpAfterTheMission) {
  auto state = emptied(run->room());
  put({352, 60}, state);
  for (i32 tick = 0; tick < 30; ++tick) run->step({});
  EXPECT_FALSE(attack(player())) << "The other floors are not clear yet";

  state.missionDone = true;
  put({464, 420}, state);
  for (i32 tick = 0; tick < 60; ++tick) run->step({});
  EXPECT_FALSE(attack(player()));
  EXPECT_EQ(run->music(), Music::Static);

  comeBack(field);
  EXPECT_EQ(run->music(), Music::Release);
  EXPECT_FALSE(player().missionDone());
  EXPECT_FALSE(player().carReady());
  EXPECT_TRUE(besieged(player()));
}

TEST_F(VanTest, BreaksTheDoorTheWindowsAndThePillars) {
  const auto glass = run->room().glass.size();
  comeBack(field);
  EXPECT_EQ(roomDraws(player(), "tlCorners1").size(), 3u);
  waitFor(VanPhase::Open, 100);
  EXPECT_LT(glm::distance(van().position, glm::vec2(461, 355)), 2);
  EXPECT_EQ(std::ranges::count(player().doors(), true, &DoorState::destroyed), 2);
  EXPECT_EQ(std::ranges::count(player().state().crushedGlass, true), 6);
  EXPECT_EQ(roomDraws(player(), "sprGlassPanelDestroyed").size(), 6u);
  EXPECT_LT(roomDraws(player(), "sprGlassPanelV").size() + roomDraws(player(), "sprGlassPanelH").size(), 2 * glass);
  EXPECT_TRUE(roomDraws(player(), "tlCorners1").empty());
  EXPECT_EQ(count(Sound::CarSkid), 1u);
  EXPECT_EQ(count(Sound::BreakDoor), 1u);
  EXPECT_GE(count(Sound::Glass), 6u);
  // The van is an obstacle now, and the windows are none any more.
  const auto& obstacles = run->room().geometry(player().state()).obstacles;
  EXPECT_EQ(std::ranges::count(obstacles, findScene<VanScene>(player().state().scenes)->art().parkedBounds(van())), 1);
  for (usize index = 0; index < glass; ++index) EXPECT_EQ(std::ranges::contains(obstacles, run->room().glass[index].bounds), !player().state().crushedGlass[index]);
}

TEST_F(VanTest, RunsThePlayerOver) {
  comeBack({352, 0});
  for (i32 tick = 0; tick < 70 && !player().dead(); ++tick) run->step({});
  ASSERT_TRUE(player().dead());
  std::vector<SpriteDraw> draws;
  player().appendEnemyDraws(draws);
  EXPECT_EQ(draws.back().texture, "sprPBackCar_0");
  for (i32 tick = 0; tick < 300; ++tick) run->step({});
  EXPECT_EQ(player().remainingEnemies(), 0u) << "Nobody gets out for a dead man";

  // A retry starts when the van comes, not at the elevator.
  run->retry();
  EXPECT_FALSE(player().dead());
  ASSERT_TRUE(attack(player()));
  EXPECT_EQ(van().phase, VanPhase::Drive);
  EXPECT_LT(player().position().y, 288);
  for (i32 tick = 0; tick < 70; ++tick) run->step({.movement = {-1, 0}});
  EXPECT_FALSE(player().dead());
}

TEST_F(VanTest, DriverShootsAtWhoeverRunsBackToTheElevator) {
  comeBack({464, 0});
  waitFor(VanPhase::FirstMen, 200);
  const auto state = player().state();
  // Nobody else comes to a player behind the van, so a corner without bullets would hold him there for ever.
  i32 places = 0;
  for (f32 y = 389; y < 444; y += 6) {
    for (f32 x = 432; x <= 504; x += 8) {
      const auto shape = collisionShape(run->room().playerMask, {x, y});
      if (std::ranges::any_of(run->room().geometry(state).obstacles, [&](const auto& box) { return overlaps(shape, box); })) continue;
      ++places;
      put({x, y}, state);
      for (i32 tick = 0; tick < 120 && !player().dead(); ++tick) run->step({});
      EXPECT_TRUE(player().dead()) << x << ' ' << y;
      EXPECT_EQ(attack(player())->landed, 0u);
    }
  }
  EXPECT_GT(places, 60);
  // The elevator is shut as well.
  EXPECT_FALSE(player().state().elevators.front().open());
}

TEST_F(VanTest, SendsFiveMenInTwoWaves) {
  comeBack(field);
  waitFor(VanPhase::FirstMen, 200);
  const auto before = run->room().enemies.size();
  for (i32 tick = 0; tick < 150; ++tick) {
    run->setInvulnerable(true);
    run->step({});
  }
  const auto men = [&] {
    std::vector<EnemyKind> kinds;
    for (usize index = before; index < player().state().enemies.size(); ++index) kinds.push_back(player().state().enemies[index].kind);
    return kinds;
  };
  EXPECT_EQ(men(), (std::vector{EnemyKind::Guard, EnemyKind::Brute}));
  EXPECT_EQ(player().state().enemies[before].weapon, WeaponKind::Shotgun);
  EXPECT_TRUE(player().hud().bannerText().empty());
  loseAllMen();
  EXPECT_EQ(men(), (std::vector{EnemyKind::Guard, EnemyKind::Brute, EnemyKind::Brute, EnemyKind::Guard, EnemyKind::Guard}));
  EXPECT_TRUE(player().hud().bannerText().empty()) << "There is no second banner";
}

TEST_F(VanTest, BottlesBurnThePlayerAndHisEnemiesButNoBrute) {
  comeBack(field);
  waitFor(VanPhase::FirstMen, 200);
  auto state = player().state();
  const glm::vec2 place{330, 290};
  findScene<VanScene>(state.scenes)->attack->bottles.push_back({.position = {420, 290}, .previous = {420, 290}, .direction = 180, .angle = 0, .limit = 90});
  for (const auto kind : {EnemyKind::Guard, EnemyKind::Brute}) {
    auto enemy = spawnEnemy({kind, place, 90, WeaponKind::Shotgun}, state.random);
    enemy.checkDelay = 600;
    enemy.mode = EnemyMode::Idle;
    enemy.speed = 0;
    state.enemies.push_back(std::move(enemy));
  }
  state.weapons.clear();
  // Nobody else gets out meanwhile.
  findScene<VanScene>(state.scenes)->attack->wait = 1'000;
  put(place + glm::vec2(0, 4), std::move(state));
  for (i32 tick = 0; tick < 40 && !player().dead(); ++tick) {
    run->step({});
    heard.insert(heard.end(), run->sounds().begin(), run->sounds().end());
  }
  ASSERT_TRUE(player().dead());
  EXPECT_GE(count(Sound::Molotov), 2u);
  EXPECT_EQ(van().burning.size(), 2u);
  EXPECT_EQ(player().remainingEnemies(), 1u);
  EXPECT_TRUE(std::ranges::contains(player().state().weapons, WeaponKind::Shotgun, &WeaponDrop::kind)) << "His gun flies out of the fire";
  EXPECT_FALSE(roomDraws(player(), "sprBurningWalk_").empty());
  for (i32 tick = 0; tick < 300; ++tick) run->step({});
  EXPECT_TRUE(roomDraws(player(), "sprBurningWalk_").empty());
  EXPECT_FALSE(roomDraws(player(), "sprBurningDie_").empty());
}

TEST_F(VanTest, BottlesBurstAtTheFeetOfThePlayer) {
  comeBack(field);
  waitFor(VanPhase::FirstMen, 200);
  auto state = player().state();
  findScene<VanScene>(state.scenes)->attack->wait = 10'000;
  for (const auto place : {glm::vec2(300, 300), glm::vec2(352, 260), glm::vec2(420, 220), glm::vec2(500, 230)}) {
    put(place, state);
    for (i32 tick = 0; tick < 300 && van().fires.empty(); ++tick) {
      run->setInvulnerable(true);
      run->step({});
    }
    ASSERT_FALSE(van().fires.empty());
    EXPECT_LT(glm::distance(van().fires.front().position, place), 6) << place.x << ' ' << place.y;
  }
}

TEST_F(VanTest, DriverGivesUpAndDies) {
  comeBack(field, {.weapon = WeaponKind::Rifle, .ammo = 24});
  loseAllMen();
  EXPECT_EQ(run->music(), Music::Static);
  EXPECT_TRUE(player().state().weapons.empty());
  EXPECT_TRUE(player().inventory().unarmed());
  EXPECT_TRUE(player().masked());
  EXPECT_TRUE(player().hud().prompt().empty());
  const auto place = player().position();
  for (i32 tick = 0; tick < 400 && !player().talking(); ++tick) run->step({.movement = {1, 0}, .attackPressed = true});
  ASSERT_TRUE(player().talking());
  EXPECT_LT(glm::distance(player().position(), place), 1) << "The player waits for the words of the driver";
  finishConversation(*run);
  for (i32 tick = 0; tick < 40; ++tick) run->step({.attackPressed = true});
  EXPECT_FALSE(player().attacking()) << "He only walks now";
  for (i32 tick = 0; tick < 300 && van().phase == VanPhase::Kneel; ++tick) run->step({.movement = van().driver - player().position()});
  ASSERT_EQ(van().phase, VanPhase::Beating);
  std::vector<std::string> pictures;
  for (i32 tick = 0; tick < 600 && besieged(player()); ++tick) {
    std::vector<SpriteDraw> draws;
    player().appendPlayerDraws(draws);
    EXPECT_TRUE(draws.empty()) << "The pictures of the scene show the player";
    run->step({.movement = {1, 1}});
    heard.insert(heard.end(), run->sounds().begin(), run->sounds().end());
    for (const auto& draw : roomDraws(player(), "sprBoss3")) {
      const auto name = draw.texture.string().substr(0, draw.texture.string().find('_'));
      if (!std::ranges::contains(pictures, name)) pictures.push_back(name);
    }
  }
  EXPECT_EQ(pictures, (std::vector<std::string>{"sprBoss3Bash", "sprBoss3BreakArm", "sprBoss3Dead", "sprBoss3Ash", "sprBoss3Burning"}));
  EXPECT_EQ(count(Sound::Noise), 3u);
  EXPECT_EQ(count(Sound::Neck), 1u);
  EXPECT_EQ(count(Sound::Lighter), 2u);
  EXPECT_GE(count(Sound::WallHit), 2u);
  EXPECT_FALSE(besieged(player()));
  EXPECT_TRUE(player().missionDone());
  EXPECT_TRUE(player().carReady());
  EXPECT_FALSE(player().dead());
  run->step({});
  EXPECT_EQ(player().hud().prompt(), texts().hud->go_to_car);
  EXPECT_TRUE(player().hud().bannerText().empty());
  EXPECT_EQ(run->music(), Music::Static);
  run->step({.look = glm::vec2(60, 0), .attackPressed = true});
  for (i32 tick = 0; tick < 25; ++tick) run->step({.look = glm::vec2(60, 0), .attackHeld = true});
  EXPECT_TRUE(player().attacking());
}

TEST_F(VanTest, RetryRepeatsTheFightAlsoInTheLastScene) {
  for (const auto phase : {VanPhase::OtherMen, VanPhase::Surrender, VanPhase::Beating, VanPhase::Lighter}) {
    SCOPED_TRACE(static_cast<i32>(phase));
    comeBack(field, {.weapon = WeaponKind::Rifle, .ammo = 1'000'000});
    fightVan(*run, phase);
    run->retry();
    ASSERT_TRUE(attack(player()));
    EXPECT_EQ(van().phase, VanPhase::Drive);
    EXPECT_EQ(van().landed, 0u);
    EXPECT_EQ(player().remainingEnemies(), 0u);
    EXPECT_EQ(player().inventory().weapon, WeaponKind::Rifle);
    EXPECT_EQ(std::ranges::count(player().doors(), true, &DoorState::destroyed), 0);
    EXPECT_EQ(bodySprite(player()).substr(0, 9), "sprPWalkM");
    EXPECT_EQ(fightVan(*run), 5);
    EXPECT_TRUE(player().carReady());
  }
}

TEST_F(OfficeTest, DeadlineLeadsOverThreeFloorsBackToTheCar) {
  EXPECT_EQ(loadWalkRoom(rooms / "rmSequence12Downstairs.room").car->destination.filename(), "rmOfficeEntrance.room");
  WalkRun run(rooms / "rmOfficeEntrance.room", {.totalScore = 100'000, .masks = 0b111111111111, .mask = tonyMask});
  EXPECT_EQ(run.music(), Music::Hydrogen);
  MissionBot bot(run);
  walkTo(run, {0, 1}, 60);
  bot.carry({.weapon = WeaponKind::Rifle, .ammo = 1'000'000});
  i32 kills = 0;
  for (const auto floor : {RoomId::OfficeEntrance, RoomId::OfficeFloor2, RoomId::OfficeFloor3}) {
    SCOPED_TRACE(roomName(floor));
    ASSERT_EQ(run.room().id, floor);
    kills += static_cast<i32>(run.room().enemies.size());
    bot.clearFloor();
    const bool last = floor == RoomId::OfficeFloor3;
    for (i32 tick = 0; tick < 60 && run.player().hud().bannerText().empty(); ++tick) run.step({});
    EXPECT_EQ(run.player().hud().bannerText(), last ? texts().hud->chapter_clear : texts().hud->stage_clear);
    EXPECT_EQ(run.player().missionDone(), last);
    EXPECT_EQ(run.music(), last ? Music::Static : Music::Hydrogen);
    bot.go({464, 430});
    ride(run, last ? RoomId::OfficeEntrance : static_cast<RoomId>(static_cast<i32>(floor) + 1));
  }
  EXPECT_EQ(run.player().remainingEnemies(), 0u);
  EXPECT_TRUE(run.player().missionDone());
  for (i32 tick = 0; tick < 140; ++tick) run.step({.movement = {0, tick > 100 ? -1.0F : 0.0F}});
  EXPECT_EQ(run.room().id, RoomId::OfficeEntrance) << "The elevator only lets him out";
  bot.go({464, 310});
  for (i32 tick = 0; tick < 60 && !attack(run.player()); ++tick) run.step({.movement = {0, -1}});
  ASSERT_TRUE(attack(run.player()));
  kills += fightVan(run);
  bot.go({352, 60});
  for (i32 tick = 0; tick < 100 && run.player().position().y > -12; ++tick) run.step({.movement = {0, -1}});
  for (i32 tick = 0; tick < 200 && run.player().position().x > 204; ++tick) run.step({.movement = {-1, 0}});
  bot.finish({0, -1}, Chapter::Deadline, kills, RoomId::ThirdBar);
}

}
}
