#include "TestSupport.hpp"
#include "errors/RuntimeError.hpp"
#include "gmx/RoomFile.hpp"
#include "scene/Alley.hpp"
#include "scene/Angles.hpp"
#include "scene/EnemyRules.hpp"
#include "scene/Gunfire.hpp"
#include "scene/Producer.hpp"
#include "scene/Ritual.hpp"
#include "scene/Subway.hpp"
#include "scene/Van.hpp"

namespace oh::test {
namespace {

TEST_F(GameTest, WeaponsOnTablesAreAboveTheTables) {
  i32 found = 0;
  for (const auto id : storyRooms) {
    const auto room = loadRoom(roomPath(rooms, id));
    SCOPED_TRACE(roomName(id));
    // Only these two kinds of places are laid out on furniture by the room.
    std::vector<std::pair<glm::vec2, i32>> places;
    for (const auto& weapon : room.weapons) places.emplace_back(weapon.position, weapon.depth);
    for (const auto& weapon : room.randomWeapons) {
      if (!weapon.kinds.empty()) places.emplace_back(weapon.position, weapon.depth);
    }
    for (const auto& [position, depth] : places) {
      ++found;
      EXPECT_LT(depth, 0) << position.x << ", " << position.y;
    }
  }
  EXPECT_GT(found, 10);

  // A weapon that somebody drops lies on the floor.
  std::mt19937 random;
  EXPECT_EQ(spawnWeaponDrop(WeaponKind::Bat, {0, 0}, 0, 0, 0, random).depth, 1);
}

TEST_F(GameTest, ShelvesOfTheVideoStoreStandBackToBack) {
  for (const auto id : {RoomId::VideoStore, RoomId::SecondVideoStore, RoomId::ThirdVideoStore}) {
    SCOPED_TRACE(roomName(id));
    const auto shelves = furnitureDraws(loadRoom(roomPath(rooms, id)), "sprVHSRackH_");
    i32 pairs = 0;
    for (const auto& upper : shelves) {
      for (const auto& lower : shelves) {
        const auto gap = lower.position.y - upper.position.y;
        if (upper.position.x != lower.position.x || gap <= 0 || gap > 20) continue;
        ++pairs;
        EXPECT_EQ(upper.scale.y, -1) << upper.position.x << ", " << upper.position.y;
        EXPECT_EQ(lower.scale.y, 1) << lower.position.x << ", " << lower.position.y;
      }
    }
    EXPECT_EQ(pairs, 6);
  }
}

// Nobody gets into the car through its bonnet.
TEST_F(GameTest, EveryCarIsEnteredOnlyAtItsDoor) {
  for (const auto id : storyRooms) {
    const auto room = loadRoom(roomPath(rooms, id));
    if (!room.car) continue;
    SCOPED_TRACE(roomName(id));
    const auto& car = *room.car;
    const auto direction = car.boardingDirection;
    const glm::vec2 side{std::abs(direction.y), std::abs(direction.x)};
    const auto door = glm::vec2(car.doorway.left + car.doorway.right, car.doorway.top + car.doorway.bottom) * 0.5F;
    const auto boards = [&](glm::vec2 place, bool ready) {
      auto state = RoomSession(room, room.spawn).state();
      for (auto& enemy : state.enemies) enemy.active = false;
      state.missionDone = ready;
      if (const auto subway = findScene<SubwayScene>(state.scenes); ready && subway && subway->train) subway->train->cleared = true;
      // The van would come first.
      if (const auto van = findScene<VanScene>(state.scenes); ready && van) van->attack = VanState{.phase = VanPhase::Burning, .over = true};
      // The two men at the pentagram would speak first.
      if (const auto scene = findScene<RitualScene>(state.scenes); ready && scene) scene->ritual.phase = RitualPhase::Over;
      PlayerInventory inventory;
      inventory.order = ready;
      RoomSession player(room, place, std::move(state), inventory);
      for (i32 tick = 0; tick < 40; ++tick) player.step({.movement = direction});
      return player.car().phase != CarPhase::Parked;
    };
    const auto front = door - 45.0F * direction;
    // The villa needs the girl, and the first two rooms have an encounter of their own.
    if (findArt<ProducerArt>(room.scenes) || findArt<AlleyArt>(room.scenes) || room.id == RoomId::StationEntrance) continue;
    // The player has come home from the murder in the bar and does not drive again that night.
    if (room.id == RoomId::HomecomingHall) {
      EXPECT_FALSE(boards(front, true));
      continue;
    }
    EXPECT_TRUE(boards(front, true));
    EXPECT_FALSE(boards(front - 28.0F * side, true));
    EXPECT_FALSE(boards(front + 28.0F * side, true));
    if (!inShop(id)) EXPECT_FALSE(boards(front, false));
  }
}

TEST_F(GameTest, EveryCarStopsBulletsAndThrownWeapons) {
  for (const auto id : storyRooms) {
    const auto room = loadRoom(roomPath(rooms, id));
    if (!room.car) continue;
    SCOPED_TRACE(roomName(id));
    const auto& car = *room.car;
    const auto forward = car.boardingDirection;
    const glm::vec2 side{std::abs(forward.y), std::abs(forward.x)};
    const auto middle = car.doorway.center();
    auto state = RoomSession(room, room.spawn).state();
    for (auto& enemy : state.enemies) enemy.active = false;
    const auto passes = [&](glm::vec2 place) { return glm::dot(place - middle, forward) > 0; };
    i32 lanes = 0;
    // The trunk, the door and the bonnet.
    for (const f32 lane : {-36.0F, 0.0F, 36.0F}) {
      const auto start = middle + lane * side - 56.0F * forward;
      if (stopsBullet(room, state, collisionShape(room.enemyAssets.weaponMask, start))) continue;
      ++lanes;
      state.bullets = {{.position = start, .previous = start, .origin = start, .direction = directionOf(forward), .speed = 16}};
      MissionScore score;
      for (i32 tick = 0; tick < 20 && !state.bullets.empty(); ++tick) {
        stepBullets(room, std::nullopt, state, score);
        for (const auto& bullet : state.bullets) ASSERT_FALSE(passes(bullet.position)) << lane;
      }
      EXPECT_TRUE(state.bullets.empty()) << lane;

      state.weapons = {{WeaponKind::Bat, start, directionOf(forward), 12, 0, 1, 1, 0}};
      for (i32 tick = 0; tick < 120; ++tick) {
        stepWeapons({room, room.geometry(state), state.doors}, state, score);
        ASSERT_FALSE(passes(state.weapons.front().position)) << lane;
      }
      EXPECT_EQ(state.weapons.front().speed, 0);
    }
    EXPECT_GT(lanes, 0);
  }
}

// The two cars in front of the mansion stand at an angle, and the box around each of them has empty corners.
TEST_F(GameTest, ShotsPassTheCornersAroundATurnedCar) {
  const auto room = loadRoom(roomPath(rooms, RoomId::MansionEntrance));
  i32 turned = 0;
  for (const auto& [bounds, shape] : room.carBodies) {
    const auto stops = [&](glm::vec2 place) { return room.obstructs(bounds, collisionShape(room.enemyAssets.bulletMask, place)); };
    EXPECT_TRUE(stops(shape.center));
    if (std::abs(shape.axes[0].x * shape.axes[0].y) < 0.1F) continue;
    ++turned;
    EXPECT_TRUE(std::ranges::contains(room.obstacles, bounds)) << "Nobody walks through it";
    constexpr f32 inset = 8;
    for (const f32 x : {bounds.left + inset, bounds.right - inset}) {
      for (const f32 y : {bounds.top + inset, bounds.bottom - inset}) EXPECT_FALSE(stops({x, y})) << x << ' ' << y;
    }
  }
  EXPECT_EQ(turned, 2);
}

TEST_F(GameTest, EveryRoomIsPacked) {
  for (const auto id : {RoomId::Startup, RoomId::Score, RoomId::ScoreDetails, RoomId::MaskUnlock, RoomId::WeaponUnlock}) {
    const gmx::RoomFile file(roomPath(rooms, id));
    EXPECT_GT(file.data().camera()->width(), 0);
    EXPECT_GT(file.data().camera()->height(), 0);
  }
  for (const auto id : storyRooms) {
    const auto path = roomPath(rooms, id);
    SCOPED_TRACE(path.filename().string());
    EXPECT_EQ(roomIdOf(path), id);
    const auto room = loadRoom(path);
    for (const auto& stairs : room.stairs) EXPECT_NE(roomIdOf(stairs.destination), RoomId::Other);
    // Only the menu follows a bonus chapter.
    if (room.car && !chapterInfo(chapterOf(id)).bonus) EXPECT_NE(roomIdOf(room.car->destination), RoomId::Other);
  }
}

TEST(RoomChoiceTest, AcceptsNumbersNamesAndLevels) {
  for (usize index = 0; index < storyRooms.size(); ++index) {
    const auto room = storyRooms[index];
    SCOPED_TRACE(std::string(roomName(room)));
    EXPECT_FALSE(roomName(room).empty());
    EXPECT_EQ(findRoom(std::to_string(index + 1)), room);
    EXPECT_EQ(findRoom(roomName(room)), room);
  }
  for (usize index = 0; index < playableChapters; ++index) {
    const auto& chapter = chapterInfo(static_cast<Chapter>(index));
    EXPECT_EQ(findRoom(chapter.name), chapter.mission) << chapter.name;
  }
  EXPECT_EQ(findRoom("Station Downstairs"), RoomId::StationDownstairs);
  EXPECT_EQ(findRoom("the metro"), RoomId::StationEntrance);
  EXPECT_EQ(findRoom("No_Talk"), RoomId::BuildingEntrance);
}

TEST(RoomChoiceTest, RejectsEverythingElse) {
  for (const auto* choice : {"", "0", "-1", "999", "2x", "rooms/rmAlley.room", "score"}) EXPECT_FALSE(findRoom(choice)) << choice;
}

// The picture of a rail ends with a red post.
TEST_F(GameTest, RailsOfTheStairsEndWithTheirPosts) {
  const auto home = loadRoom(rooms / "rmSequence5.room");
  auto player = movementSession(home, {556, 93});
  walk(player, {-1, 0}, 30);
  EXPECT_GE(player.position().x, 544) << "His body stays beside the post";
  EXPECT_LT(player.position().x, 548);
  walk(player, {0, -1}, 14);
  for (i32 tick = 0; tick < 30 && !player.stairsContact(); ++tick) player.step({.movement = {-1, 0}});
  EXPECT_TRUE(player.stairsContact()) << "The way to the stairs is open";
}

TEST_F(GameTest, PlayerWalksAroundWallsToReachStairs) {
  const auto room = loadRoom(rooms / "rmTrainstationEntrance.room");
  EXPECT_EQ(room.view.width, 480);
      EXPECT_EQ(room.view.height, 270);
      EXPECT_FALSE(overlaps(room, room.spawn))
      << "Entrance spawn intersects a solid";
  auto player = movementSession(room, room.spawn);
  walk(player, {-1, 0}, 5);
  walk(player, {0, -1}, 110);
  EXPECT_NEAR(player.position().y, 208, 0.01F) << "The player crossed the station wall or missed the door";
  EXPECT_FALSE(overlaps(room, player.position())) << "The player intersects the station wall";
  const auto before = player.position().x;
  walk(player, {1, -1}, 41);
  EXPECT_GT(player.position().x, before + 55) << "The player did not slide along the wall";
  EXPECT_LT(player.position().y, 198) << "The player could not round the corner to the stairs";
  ASSERT_FALSE(room.stairs.empty());
  EXPECT_EQ(room.stairs.front().destination.filename(), "rmTrainstationDownstairs.room");
  walk(player, {0, -1}, 10);
  EXPECT_TRUE(player.stairsContact());
}

TEST_F(GameTest, MetroRoomLinksAndArrivals) {
  const auto entrancePath = rooms / "rmTrainstationEntrance.room";
  const auto entrance = loadRoom(entrancePath);
  ASSERT_TRUE(entrance.car);
  EXPECT_EQ(entrance.car->frames.front().position, glm::vec2(312, 512));
  EXPECT_EQ(entrance.car->destination.filename(), "rmAlley.room");
  RoomSession player(entrance, entrance.spawn);
  walk(player, {0, 1}, 30);
  EXPECT_FALSE(player.carReady());
  EXPECT_EQ(player.car().phase, CarPhase::Parked);
  EXPECT_EQ(player.car().frame(), 0u);

  const auto downstairs = loadRoom(rooms / "rmTrainstationDownstairs.room");
  const auto landing = downstairs.arrivalFrom(entrancePath);
  EXPECT_FALSE(overlaps(downstairs, landing)) << "The lower-floor landing intersects a solid";
  const RoomSession lowerPlayer(downstairs, landing);
  ASSERT_FALSE(downstairs.stairs.empty());
  EXPECT_EQ(downstairs.stairs.front().destination.filename(), entrancePath.filename());
  EXPECT_FALSE(lowerPlayer.stairsContact());

  const auto alleyPath = rooms / "rmAlley.room";
  const auto alley = loadRoom(alleyPath);
  EXPECT_FALSE(overlaps(alley, alley.arrivalFrom(entrancePath))) << "Alley arrival intersects a solid";
  EXPECT_EQ(alley.spawn, glm::vec2(152, 16));
  EXPECT_TRUE(alley.spawnInventory.briefcase);
  ASSERT_TRUE(alley.car);
  EXPECT_EQ(alley.car->destination.filename(), "rmScore.room");
  EXPECT_EQ(alley.car->frames.front().position, glm::vec2(152, -28));
  EXPECT_EQ(alley.car->frames.front().rotation, 180);
  EXPECT_EQ(alley.car->boardingDirection, glm::vec2(0, -1));
}

TEST_F(GameTest, StairGateCountsIdleAndKnockedOutEnemiesAndVisibleTrain) {
  const auto room = loadRoom(rooms / "rmTrainstationEntrance.room");
  ASSERT_FALSE(room.stairs.empty());
  ASSERT_TRUE(findArt<SubwayArt>(room.scenes));
  const auto spawn = room.arrivalFrom(room.stairs.front().destination);
  const auto gateY = room.stairs.front().trigger.bottom - room.playerMask.top;
  const auto walkToGate = [&](RoomSession& player) {
    walk(player, {0, -1}, 15);
    EXPECT_FALSE(player.stairsOpen());
    EXPECT_FALSE(player.stairsContact());
    EXPECT_FLOAT_EQ(player.position().y, gateY);
  };

  RoomSession idle(room, spawn);
  idle.setInvulnerable(true);
  EXPECT_EQ(idle.remainingEnemies(), 2u);
  walkToGate(idle);

  auto state = RoomSession(room, spawn).state();
  state.enemies.front().corpse = EnemySprite::BackBlunt;
  state.enemies.back().knockedOut = true;
  state.enemies.back().recovery = 200;
  RoomSession stunned(room, spawn, state);
  EXPECT_EQ(stunned.remainingEnemies(), 1u);
  walkToGate(stunned);

  state.enemies.back().knockedOut = false;
  state.enemies.back().corpse = EnemySprite::BackCut;
  findScene<SubwayScene>(state.scenes)->train.emplace();
  RoomSession train(room, spawn, state);
  EXPECT_EQ(train.remainingEnemies(), 0u);
  walkToGate(train);

  findScene<SubwayScene>(state.scenes)->train.reset();
  RoomSession cleared(room, spawn, state);
  EXPECT_TRUE(cleared.stairsOpen());
  EXPECT_FALSE(cleared.stairsContact());
  walk(cleared, {0, -1}, 8);
  EXPECT_TRUE(cleared.stairsContact());
}

TEST_F(GameTest, LowerFloorStairsRequireTheBriefcaseOfItsCarrier) {
  const auto room = loadRoom(rooms / "rmTrainstationDownstairs.room");
  ASSERT_FALSE(room.stairs.empty());
  const auto spawn = room.arrivalFrom(room.stairs.front().destination);
  const auto entrance = RoomSession(room, spawn);
  auto state = entrance.state();
  for (auto& enemy : state.enemies) {
    if (enemy.kind != EnemyKind::Briefcase) enemy.corpse = EnemySprite::BackBlunt;
  }
  auto carrier = std::ranges::find(state.enemies, EnemyKind::Briefcase, &EnemyState::kind);
  ASSERT_NE(carrier, state.enemies.end());
  carrier->position = spawn + glm::vec2(18, 0);
  RoomSession player(room, spawn, state);
  EXPECT_EQ(player.remainingEnemies(), 1u);
  EXPECT_FALSE(player.stairsOpen());
  player.step({.movement = {1, 0}, .attackPressed = true});
  EXPECT_EQ(player.remainingEnemies(), 0u);
  EXPECT_FALSE(player.stairsOpen()) << "Upstairs nothing happens without the case";
  walk(player, {0, 0}, 30);
  ASSERT_TRUE(player.state().briefcase);
  RoomSession taking(room, player.state().briefcase->position, player.state());
  taking.step({.secondaryPressed = true});
  ASSERT_TRUE(taking.inventory().briefcase);
  EXPECT_TRUE(taking.stairsOpen());
}

TEST_F(GameTest, AutomaticStairRoundTripPreservesCorpsesAndWeapons) {
  GameRun run(rooms / "rmTrainstationEntrance.room");
  startTrial(run, RunTrial::Stairs);
  ASSERT_FALSE(run.room().stairs.empty());
  constexpr PlayerInput up{.movement = {0, -1}};
  constexpr PlayerInput down{.movement = {0, 1}};
  EXPECT_FALSE(run.player().stairsOpen());
  EXPECT_EQ(run.player().remainingEnemies(), 1u);

  for (i32 tick = 0; tick < 30; ++tick) EXPECT_FALSE(run.step(up));
  EXPECT_FALSE(run.leaving());
  EXPECT_FLOAT_EQ(run.player().position().y, run.room().stairs.front().trigger.bottom - run.room().playerMask.top);
  std::vector<SpriteDraw> draws;
  const auto stairArrow = [](const SpriteDraw& draw) { return draw.texture.filename() == "sprGoArrow_1"; };
  run.player().appendRoomDraws(draws, false);
  EXPECT_TRUE(std::ranges::none_of(draws, stairArrow));

  EXPECT_FALSE(run.step({.movement = {1, 0}, .attackPressed = true}));
  EXPECT_TRUE(run.player().stairsOpen());
  draws.clear();
  run.player().appendRoomDraws(draws, false);
  EXPECT_TRUE(std::ranges::any_of(draws, stairArrow));

  for (i32 tick = 0; tick < 60; ++tick) EXPECT_FALSE(run.step({}));
  const auto before = run.player().state();
  ASSERT_TRUE(before.enemies.front().corpse);
  ASSERT_EQ(before.weapons.size(), 1u);
  ASSERT_EQ(before.weapons.front().speed, 0);

  for (i32 tick = 0; tick < 20 && !run.leaving(); ++tick) EXPECT_FALSE(run.step(up));
  ASSERT_TRUE(run.leaving());
  EXPECT_FALSE(run.step(up));
  EXPECT_GT(run.fade(), 0);
  for (i32 tick = 1; tick < 17; ++tick) EXPECT_FALSE(run.step(up));
  EXPECT_TRUE(run.step(up));
  EXPECT_EQ(run.fade(), 1);
  ASSERT_FALSE(run.room().stairs.empty());
  EXPECT_EQ(run.room().stairs.front().direction.y, 1);
  EXPECT_FALSE(run.player().stairsContact());
  EXPECT_EQ(run.player().inventory().weapon, WeaponKind::Bat);
  EXPECT_EQ(run.player().inventory().ammo, 12);

  for (i32 tick = 0; tick < 36; ++tick) EXPECT_FALSE(run.step({}));
  EXPECT_EQ(run.fade(), 0);
  bool returned = false;
  for (i32 tick = 0; tick < 45 && !returned; ++tick) returned = run.step(down);
  ASSERT_TRUE(returned);
  ASSERT_FALSE(run.room().stairs.empty());
  EXPECT_EQ(run.room().stairs.front().direction.y, -1);
  EXPECT_FALSE(findScene<SubwayScene>(run.player().state().scenes)->train);
  EXPECT_FALSE(run.player().stairsContact());
  EXPECT_TRUE(run.player().stairsOpen());
  EXPECT_EQ(run.player().state().enemies.front().corpse, before.enemies.front().corpse);
  EXPECT_EQ(run.player().state().enemies.front().position, before.enemies.front().position);
  ASSERT_EQ(run.player().state().weapons.size(), 1u);
  const auto& weapon = run.player().state().weapons.front();
  EXPECT_EQ(weapon.kind, before.weapons.front().kind);
  EXPECT_EQ(weapon.position, before.weapons.front().position);
  EXPECT_EQ(weapon.ammo, 7);
  EXPECT_EQ(run.player().inventory().weapon, WeaponKind::Bat);
  EXPECT_EQ(run.player().inventory().ammo, 12);
}

TEST_F(GameTest, CameraFollowsAndShiftExtendsLookAhead) {
  const auto room = loadRoom(rooms / "rmTrainstationEntrance.room");
  auto player = movementSession(room, room.spawn);
  for (i32 i = 0; i < 100; ++i) player.step({{0, 0}, glm::vec2(80, 0)});
  const auto target = player.position() + glm::vec2(24, 0);
  EXPECT_LT(glm::distance(player.camera().center, target), 2.0F)
      << "The camera did not settle near its look-ahead target";
  const auto follow = player.camera().center;
  for (i32 i = 0; i < 100; ++i) player.step({{0, 0}, glm::vec2(80, 0), true});
  EXPECT_GT(player.camera().center.x, follow.x + 45) << "Shift did not extend the camera look-ahead";
}

}
}
