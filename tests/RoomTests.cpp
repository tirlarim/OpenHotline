#include "TestSupport.hpp"

#include "errors/RuntimeError.hpp"
#include "gmx/RoomFile.hpp"

#include <fstream>

namespace openhotline::test {
namespace {

#ifdef OPENHOTLINE_TEST_PACKED_ROOMS
TEST(RoomAssetTest, EveryRoomIsPacked) {
  const std::filesystem::path packed{OPENHOTLINE_TEST_PACKED_ROOMS};
  for (const auto id : {RoomId::Startup, RoomId::Score, RoomId::ScoreDetails, RoomId::MaskUnlock, RoomId::WeaponUnlock}) {
    const gmx::RoomFile file(roomPath(packed, id));
    EXPECT_GT(file.data().camera()->width(), 0);
    EXPECT_GT(file.data().camera()->height(), 0);
  }
  for (const auto id : walkRooms) {
    const auto path = roomPath(packed, id);
    SCOPED_TRACE(path.filename().string());
    EXPECT_EQ(path.extension(), ".room");
    EXPECT_EQ(roomIdOf(path), id);
    const auto room = loadWalkRoom(path);
    if (room.stairs) {
      EXPECT_EQ(room.stairs->destination.extension(), ".room");
      EXPECT_TRUE(std::filesystem::is_regular_file(room.stairs->destination));
    }
    if (room.car) {
      EXPECT_EQ(room.car->destination.extension(), ".room");
      EXPECT_TRUE(std::filesystem::is_regular_file(room.car->destination));
    }
  }
}

TEST_F(MetroTest, PackedRoomsKeepTheSettingsOfTheirObjects) {
  const std::filesystem::path packed{OPENHOTLINE_TEST_PACKED_ROOMS};
  for (const auto id : walkRooms) {
    SCOPED_TRACE(std::string(roomTitle(id)));
    const auto source = loadWalkRoom(roomPath(rooms, id));
    const auto room = loadWalkRoom(roomPath(packed, id));
    EXPECT_EQ(room.scenery.draws.size(), source.scenery.draws.size());
    EXPECT_EQ(room.obstacles.size(), source.obstacles.size());
    EXPECT_EQ(room.enemies.size(), source.enemies.size());
    EXPECT_EQ(room.lights.size(), source.lights.size());
    ASSERT_EQ(room.stairs.has_value(), source.stairs.has_value());
    if (room.stairs) {
      EXPECT_EQ(room.stairs->direction, source.stairs->direction);
      EXPECT_EQ(roomIdOf(room.stairs->destination), roomIdOf(source.stairs->destination));
    }
    ASSERT_EQ(room.car.has_value(), source.car.has_value());
    if (room.car) EXPECT_EQ(roomIdOf(room.car->destination), roomIdOf(source.car->destination));
  }
}
#endif

TEST(RoomChoiceTest, AcceptsNumbersNamesAndLevels) {
  for (usize index = 0; index < walkRooms.size(); ++index) {
    const auto room = walkRooms[index];
    SCOPED_TRACE(std::string(roomTitle(room)));
    EXPECT_FALSE(roomName(room).empty());
    EXPECT_EQ(findRoom(std::to_string(index + 1)), room);
    EXPECT_EQ(findRoom(roomName(room)), room);
  }
  EXPECT_EQ(findRoom("Station Downstairs"), RoomId::StationDownstairs);
  EXPECT_EQ(findRoom("the metro"), RoomId::StationEntrance);
  EXPECT_EQ(findRoom("No_Talk"), RoomId::BuildingEntrance);
}

TEST(RoomChoiceTest, RejectsEverythingElse) {
  for (const auto* choice : {"", "0", "-1", "99", "2x", "rooms/rmAlley.room", "score"}) EXPECT_FALSE(findRoom(choice)) << choice;
}

// Writes a room with one object and the given creation code.
std::filesystem::path roomWithCode(std::string_view code) {
  const auto path = std::filesystem::path(testing::TempDir()) / "rmCreationCode.room.gmx";
  std::ofstream(path) << "<room><width>640</width><height>480</height><persistent>0</persistent><showcolour>0</showcolour>"
                         "<enableViews>0</enableViews><backgrounds/><tiles/><instances>"
                         "<instance objName=\"objChair\" x=\"8\" y=\"16\" scaleX=\"1\" scaleY=\"1\" colour=\"4294967295\" rotation=\"0\" code=\""
                      << code << "\"/></instances></room>";
  return path;
}

TEST(RoomImportTest, KeepsKnownSettings) {
  const gmx::RoomFile file(roomWithCode("image_angle=170+random(20)&#10;image_index=2&#10;depth=-3"));
  const auto& chair = *file.data().objects()->Get(0);
  EXPECT_FLOAT_EQ(chair.rotation(), 180);
  EXPECT_FALSE(chair.angle_override().has_value());
  EXPECT_FLOAT_EQ(chair.frame().value(), 2);
  EXPECT_EQ(chair.depth().value(), -3);
}

TEST(RoomImportTest, RejectsSettingsThatTheRoomFileWouldLose) {
  EXPECT_THROW(gmx::importGmxRoom(roomWithCode("wobble=3")), RuntimeError);
  EXPECT_THROW(gmx::importGmxRoom(roomWithCode("image_index=frames")), RuntimeError);
  EXPECT_THROW(gmx::importGmxRoom(roomWithCode("color1=c_lime")), RuntimeError);
  EXPECT_THROW(gmx::importGmxRoom(roomWithCode("depth=2&#10;if global.done instance_destroy()")), RuntimeError);
}

TEST_F(MetroTest, PlayerWalksAroundWallsToReachStairs) {
  const auto room = loadWalkRoom(rooms / "rmTrainstationEntrance.room.gmx");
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
  ASSERT_TRUE(room.stairs);
  EXPECT_EQ(room.stairs->destination.filename(), "rmTrainstationDownstairs.room.gmx");
  walk(player, {0, -1}, 10);
  EXPECT_TRUE(player.stairsContact());
}

TEST_F(MetroTest, MetroRoomLinksAndArrivals) {
  const auto entrancePath = rooms / "rmTrainstationEntrance.room.gmx";
  const auto entrance = loadWalkRoom(entrancePath);
  ASSERT_TRUE(entrance.car);
  EXPECT_EQ(entrance.car->frames.front().position, glm::vec2(312, 512));
  EXPECT_EQ(entrance.car->destination.filename(), "rmAlley.room.gmx");
  WalkSession player(entrance, entrance.spawn);
  walk(player, {0, 1}, 30);
  EXPECT_FALSE(player.carReady());
  EXPECT_EQ(player.car().phase, CarPhase::Parked);
  EXPECT_EQ(player.car().frame(), 0u);

  const auto downstairs = loadWalkRoom(rooms / "rmTrainstationDownstairs.room.gmx");
  const auto landing = downstairs.arrivalFrom(entrancePath);
  EXPECT_FALSE(overlaps(downstairs, landing)) << "The lower-floor landing intersects a solid";
  const WalkSession lowerPlayer(downstairs, landing);
  ASSERT_TRUE(downstairs.stairs);
  EXPECT_EQ(downstairs.stairs->destination.filename(), entrancePath.filename());
  EXPECT_FALSE(lowerPlayer.stairsContact());

  const auto alleyPath = rooms / "rmAlley.room.gmx";
  const auto alley = loadWalkRoom(alleyPath);
  EXPECT_FALSE(overlaps(alley, alley.arrivalFrom(entrancePath))) << "Alley arrival intersects a solid";
  EXPECT_EQ(alley.spawn, glm::vec2(152, 16));
  EXPECT_TRUE(alley.spawnInventory.briefcase);
  ASSERT_TRUE(alley.car);
  EXPECT_EQ(alley.car->destination.filename(), "rmScore.room.gmx");
  EXPECT_EQ(alley.car->frames.front().position, glm::vec2(152, -28));
  EXPECT_EQ(alley.car->frames.front().rotation, 180);
  EXPECT_EQ(alley.car->boardingDirection, glm::vec2(0, -1));
}

TEST_F(MetroTest, StairGateCountsIdleAndKnockedOutEnemiesAndVisibleTrain) {
  const auto room = loadWalkRoom(rooms / "rmTrainstationEntrance.room.gmx");
  ASSERT_TRUE(room.stairs);
  ASSERT_TRUE(room.train);
  const auto spawn = room.arrivalFrom(room.stairs->destination);
  const auto gateY = room.stairs->trigger.bottom - room.playerMask.top;
  const auto walkToGate = [&](WalkSession& player) {
    walk(player, {0, -1}, 15);
    EXPECT_FALSE(player.stairsOpen());
    EXPECT_FALSE(player.stairsContact());
    EXPECT_FLOAT_EQ(player.position().y, gateY);
  };

  WalkSession idle(room, spawn);
  idle.setInvulnerable(true);
  EXPECT_EQ(idle.remainingEnemies(), 2u);
  walkToGate(idle);

  auto state = WalkSession(room, spawn).state();
  state.enemies.front().corpse = EnemySprite::BackBlunt;
  state.enemies.back().knockedOut = true;
  state.enemies.back().recovery = 200;
  WalkSession stunned(room, spawn, state);
  EXPECT_EQ(stunned.remainingEnemies(), 1u);
  walkToGate(stunned);

  state.enemies.back().knockedOut = false;
  state.enemies.back().corpse = EnemySprite::BackCut;
  state.train.emplace();
  WalkSession train(room, spawn, state);
  EXPECT_EQ(train.remainingEnemies(), 0u);
  walkToGate(train);

  state.train.reset();
  WalkSession cleared(room, spawn, state);
  EXPECT_TRUE(cleared.stairsOpen());
  EXPECT_FALSE(cleared.stairsContact());
  walk(cleared, {0, -1}, 8);
  EXPECT_TRUE(cleared.stairsContact());
}

TEST_F(MetroTest, LowerFloorStairsRequireDefeatingTheBriefcaseCarrier) {
  const auto room = loadWalkRoom(rooms / "rmTrainstationDownstairs.room.gmx");
  ASSERT_TRUE(room.stairs);
  const auto spawn = room.arrivalFrom(room.stairs->destination);
  const auto entrance = WalkSession(room, spawn);
  auto state = entrance.state();
  for (auto& enemy : state.enemies) {
    if (enemy.kind != EnemyKind::Briefcase) enemy.corpse = EnemySprite::BackBlunt;
  }
  auto carrier = std::ranges::find(state.enemies, EnemyKind::Briefcase, &EnemyState::kind);
  ASSERT_NE(carrier, state.enemies.end());
  carrier->position = spawn + glm::vec2(18, 0);
  WalkSession player(room, spawn, state);
  EXPECT_EQ(player.remainingEnemies(), 1u);
  EXPECT_FALSE(player.stairsOpen());
  player.step({.movement = {1, 0}, .attackPressed = true});
  EXPECT_EQ(player.remainingEnemies(), 0u);
  EXPECT_TRUE(player.stairsOpen());
}

TEST_F(MetroTest, AutomaticStairRoundTripPreservesCorpsesAndWeapons) {
  WalkRun run(rooms / "rmTrainstationEntrance.room.gmx");
  startTrial(run, RunTrial::Stairs);
  ASSERT_TRUE(run.room().stairs);
  constexpr WalkInput up{.movement = {0, -1}};
  constexpr WalkInput down{.movement = {0, 1}};
  EXPECT_FALSE(run.player().stairsOpen());
  EXPECT_EQ(run.player().remainingEnemies(), 1u);

  for (i32 tick = 0; tick < 30; ++tick) EXPECT_FALSE(run.step(up));
  EXPECT_FALSE(run.leaving());
  EXPECT_FLOAT_EQ(run.player().position().y, run.room().stairs->trigger.bottom - run.room().playerMask.top);
  std::vector<SpriteDraw> draws;
  const auto stairArrow = [](const SpriteDraw& draw) { return draw.texture.filename() == "sprGoArrow_1.png"; };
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
  ASSERT_TRUE(run.room().stairs);
  EXPECT_EQ(run.room().stairs->direction.y, 1);
  EXPECT_FALSE(run.player().stairsContact());
  EXPECT_EQ(run.player().inventory().weapon, WeaponKind::Bat);
  EXPECT_EQ(run.player().inventory().ammo, 12);

  for (i32 tick = 0; tick < 36; ++tick) EXPECT_FALSE(run.step({}));
  EXPECT_EQ(run.fade(), 0);
  bool returned = false;
  for (i32 tick = 0; tick < 45 && !returned; ++tick) returned = run.step(down);
  ASSERT_TRUE(returned);
  ASSERT_TRUE(run.room().stairs);
  EXPECT_EQ(run.room().stairs->direction.y, -1);
  EXPECT_FALSE(run.player().state().train);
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

TEST_F(MetroTest, CameraFollowsAndShiftExtendsLookAhead) {
  const auto room = loadWalkRoom(rooms / "rmTrainstationEntrance.room.gmx");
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
