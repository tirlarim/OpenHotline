#include "TestSupport.hpp"

namespace oh::test {
namespace {

void checkSwing(const DoorDefinition& door, CollisionBox playerMask,
                glm::vec2 contact, f32 expectedSpeed) {
  DoorState state;
  state.contactPlayer(door, contact, collisionShape(playerMask, contact));
  EXPECT_EQ(state.swingSpeed, expectedSpeed) << "Door collision selects the wrong swing direction";
  state.step(door, {});
  EXPECT_EQ(state.angle, expectedSpeed) << "Door does not rotate by its GMX swing speed";
  const auto decay = std::copysign(0.25F, expectedSpeed);
  EXPECT_EQ(state.swingSpeed, expectedSpeed - decay) << "Door has incorrect angular damping";
  for (i32 frame = 1; frame < static_cast<i32>(std::abs(expectedSpeed) * 4); ++frame) state.step(door, {});
  const auto steps = std::abs(expectedSpeed) * 4;
  const auto finalAngle = std::copysign(steps * (std::abs(expectedSpeed) + 0.25F) / 2, expectedSpeed);
  EXPECT_TRUE(state.swingSpeed == 0 && state.angle == finalAngle) << "Door did not settle at its GMX resting angle";
}

TEST_F(GameTest, UnlockedDoorsSwingAndPersist) {
  const auto room = loadRoom(rooms / "rmTrainstationEntrance.room");
  EXPECT_EQ(room.doors.size(), 3u) << "The entrance should have three doors";
  EXPECT_TRUE(std::ranges::none_of(room.doors, [](const auto& door) { return door.solid; }))
      << "The entrance doors should be non-solid";

  const auto first = doorAt(room, {288, 357});
  const auto bathroom = doorAt(room, {256, 197});
  const auto stall = doorAt(room, {309, 96});
  const auto& horizontal = room.doors[bathroom];
  const auto& vertical = room.doors[stall];

  checkSwing(horizontal, room.playerMask, {272, 205}, 7);
  checkSwing(horizontal, room.playerMask, {272, 189}, -7);
  checkSwing(vertical, room.playerMask, {301, 112}, 8);
  checkSwing(vertical, room.playerMask, {317, 112}, -8);

  // The right leaf of a double door has its hinge at the other end. Both leaves give way to the player.
  const auto shop = loadRoom(rooms / "rmVideoStore1.room");
  const auto& left = shop.doors[doorAt(shop, {192, 325})];
  const auto& right = shop.doors[doorAt(shop, {256, 325})];
  EXPECT_TRUE(right.mirrored);
  checkSwing(left, shop.playerMask, {208, 333}, 7);
  checkSwing(right, shop.playerMask, {240, 333}, -8);
  checkSwing(right, shop.playerMask, {240, 317}, 8);
  DoorState half{-60, 0};
  half.contactPlayer(right, {250, 304}, collisionShape(shop.playerMask, {250, 304}));
  EXPECT_EQ(half.swingSpeed, -8) << "The player stands below the end of the open leaf";

  // A rotated rectangle must leave the empty corner of its enclosing AABB free.
  DoorState rotated{45, 0};
  rotated.contactPlayer(horizontal, {280, 195}, collisionShape(room.playerMask, {280, 195}));
  EXPECT_EQ(rotated.swingSpeed, 0) << "Door collision used its enclosing AABB";
  rotated.contactPlayer(horizontal, {270, 182}, collisionShape(room.playerMask, {270, 182}));
  EXPECT_NE(rotated.swingSpeed, 0) << "Door collision missed its rotated leaf";

  // Both bounce branches and the near-closed snap in the GMX Step event.
  DoorState limit{134, 7};
  limit.step(horizontal, {});
  EXPECT_TRUE(limit.angle == 135 && limit.swingSpeed == -6.75F) << "Door failed to rebound from +135 degrees";
  limit = {-134, -7};
  limit.step(horizontal, {});
  EXPECT_TRUE(limit.angle == -135 && limit.swingSpeed == 6.75F) << "Door failed to rebound from -135 degrees";
  const std::array furniture{CollisionBox{284, 192, 290, 195}};
  DoorState rebound{0, 7};
  rebound.step(horizontal, furniture);
  EXPECT_TRUE(rebound.angle == 0 && rebound.swingSpeed == -3.25F) << "Door failed to rebound from furniture";
  rebound.step(horizontal, {});
  EXPECT_TRUE(rebound.angle == 0 && rebound.swingSpeed == 0) << "Door did not snap closed near its resting angle";

  auto fromOutside = movementSession(room, {304, 395});
  walk(fromOutside, {0, -1}, 28);
  EXPECT_TRUE(fromOutside.position().y < 340 && fromOutside.doors()[first].angle > 0)
      << "The player did not open the entrance door and pass through it";
  auto fromInside = movementSession(room, {304, 320});
  walk(fromInside, {0, 1}, 28);
  EXPECT_TRUE(fromInside.position().y > 375 && fromInside.doors()[first].angle < 0)
      << "The entrance door did not swing when approached from the other side";

  auto nearJamb = movementSession(room, {291, 395});
  walk(nearJamb, {0, -1}, 40);
  EXPECT_TRUE(nearJamb.position().x > 295 && nearJamb.position().y < 340)
      << "The player could not slide around the door jamb";
  EXPECT_FALSE(overlaps(room, nearJamb.position())) << "The player slid into a solid wall";

  auto throughStall = movementSession(room, {280, 112});
  walk(throughStall, {1, 0}, 20);
  EXPECT_TRUE(throughStall.position().x > 315 && throughStall.doors()[stall].angle > 0)
      << "The vertical door did not open when the player walked through it";

  RoomSession restored(room, room.spawn, fromOutside.state());
  EXPECT_TRUE(restored.doors()[first].angle == fromOutside.doors()[first].angle &&
      restored.doors()[first].swingSpeed == fromOutside.doors()[first].swingSpeed)
      << "Door state was lost on returning to the room";
}

void checkLockedDoor(const Room& room, glm::vec2 hinge, glm::vec2 spawn, glm::vec2 direction,
                     glm::vec2 expectedPosition) {
  const auto index = doorAt(room, hinge);
  EXPECT_TRUE(room.doors[index].solid) << "The door solid=1 creation override was ignored";
  EXPECT_FALSE(overlaps(room, spawn)) << "Locked-door test starts inside a solid";
  auto player = movementSession(room, spawn);
  walk(player, direction, 60);
  EXPECT_TRUE(glm::distance(player.position(), expectedPosition) < 0.01F) << "The player passed through a locked door";
  EXPECT_TRUE(player.doors()[index].angle == room.doors[index].draw.rotation && player.doors()[index].swingSpeed == 0)
      << "A locked door swung when contacted";
}

TEST_F(GameTest, EnemiesOpenDoorsAndPlayerSlamsKnockOut) {
  const auto room = loadRoom(rooms / "rmTrainstationEntrance.room");
  EXPECT_EQ(room.enemies.size(), 2u) << "The entrance does not contain the two GMX idle enemies";
  const auto horizontal = doorAt(room, {288, 357});
  const auto bathroom = doorAt(room, {256, 197});
  const auto vertical = doorAt(room, {309, 96});
  for (const auto index : {horizontal, bathroom, vertical}) {
    SCOPED_TRACE(index);
    const auto& door = room.doors[index];
    auto enemyPush = makeDoorTrial(room, index, DoorTrial::EnemyPush);
    walk(enemyPush, {0, 0}, 17);
    EXPECT_TRUE(enemyPush.doors()[index].swinger == DoorState::Swinger::Enemy &&
        std::abs(enemyPush.doors()[index].angle) > 0)
        << "The enemy could not open the door";
    EXPECT_TRUE(enemyPush.state().weapons.empty() &&
        std::ranges::none_of(enemyPush.state().enemies, &EnemyState::knockedOut))
        << "The enemy knocked itself out opening a door";

    auto slam = makeDoorTrial(room, index, DoorTrial::PlayerSlam);
    walk(slam, door.horizontal ? glm::vec2(0, -1) : glm::vec2(1, 0), 20);
    EXPECT_TRUE(std::ranges::any_of(slam.state().enemies, &EnemyState::knockedOut))
        << "The player door slam missed the enemy";
    EXPECT_TRUE(slam.state().weapons.size() == 1 && slam.state().weapons.front().kind == WeaponKind::Club)
        << "The knocked-out melee enemy did not drop its club exactly once";
    EXPECT_TRUE(slam.doors()[index].swinger == DoorState::Swinger::Player)
        << "The door lost its player swing attribution";
    EXPECT_EQ(slam.score().summary(0).boldness, 480) << "180 points, and 300 times 1 because nobody hunts the player";
    EXPECT_EQ(slam.score().summary(0).kills.defeated, 0);

    auto state = slam.state();
    RoomSession returned(room, room.spawn, state);
    walk(returned, {0, 0}, 45);
    EXPECT_TRUE(returned.state().weapons.size() == 1 && returned.state().weapons.front().speed == 0)
        << "The dropped weapon did not settle on the floor";
    EXPECT_TRUE(std::ranges::any_of(returned.state().enemies, &EnemyState::knockedOut))
        << "The enemy recovered too soon or disappeared when returning";
    walk(returned, {0, 0}, 300);
    EXPECT_TRUE(std::ranges::none_of(returned.state().enemies, &EnemyState::knockedOut))
        << "The enemy did not recover after the GMX timer and animation";
  }

  for (const auto index : {horizontal, vertical}) {
    SCOPED_TRACE(index);
    const auto& door = room.doors[index];
    const auto trial = makeDoorTrial(room, index, DoorTrial::PlayerSlam);
    auto state = trial.state();
    for (auto& enemy : state.enemies) {
      if (enemy.kind != EnemyKind::Stationary) continue;
      enemy.kind = door.horizontal ? EnemyKind::Smoke : EnemyKind::Pee;
      enemy.weapon = WeaponKind::None;
      enemy.checkDelay = 60;
    }
    RoomSession idle(room, trial.position(), state);
    walk(idle, door.horizontal ? glm::vec2(0, -1) : glm::vec2(1, 0), 20);
    const auto expected = door.horizontal ? WeaponKind::Bat : WeaponKind::Knife;
    EXPECT_TRUE(idle.state().weapons.size() == 1 && idle.state().weapons.front().kind == expected)
        << "The idle enemy did not drop the Metro-specific door weapon";
  }
}

TEST_F(GameTest, LowerFloorAndAlleyDoorsStayLocked) {
  const auto downstairs = loadRoom(rooms / "rmTrainstationDownstairs.room");
  EXPECT_EQ(downstairs.doors.size(), 3u) << "Incorrect number of downstairs doors";
  EXPECT_TRUE(std::ranges::all_of(downstairs.doors, [](const auto& door) { return door.solid; }))
      << "The downstairs door solid overrides were lost";
  checkLockedDoor(downstairs, {485, 128}, {456, 144}, {1, 0}, {475, 144});
  checkLockedDoor(downstairs, {485, 128}, {512, 144}, {-1, 0}, {495, 144});

  const auto alley = loadRoom(rooms / "rmAlley.room");
  EXPECT_EQ(alley.doors.size(), 3u) << "Incorrect number of alley doors";
  EXPECT_TRUE(std::ranges::all_of(alley.doors, [](const auto& door) { return door.solid; }))
      << "The alley door solid overrides were lost";
  checkLockedDoor(alley, {128, 261}, {144, 284}, {0, -1}, {144, 271});
  checkLockedDoor(alley, {128, 261}, {144, 237}, {0, 1}, {144, 251});
}

// The door of the bathroom has its hinge at (256, 197). Its leaf reaches to x = 288 and is 4 pixels thick.
class ExecutionDoorTest : public GameTest {
protected:
  static constexpr glm::vec2 hinge{256, 197};
  static constexpr glm::vec2 below{280, 222};

  void SetUp() override {
    GameTest::SetUp();
    if (IsSkipped()) return;
    room = loadRoom(rooms / "rmTrainstationEntrance.room");
    door = doorAt(room, hinge);
    ASSERT_FALSE(overlaps(room, below));
  }

  const DoorState& leaf(const RoomSession& player) const { return player.doors()[door]; }
  static i32 creaks(const RoomSession& player) { return static_cast<i32>(std::ranges::count(player.state().sounds, Sound::DoorOpen)); }

  Room room;
  usize door = 0;
};

TEST_F(ExecutionDoorTest, TheDoorSwingsAwayFromBothBodies) {
  // The mask of a player who stands ends 8 pixels above his place, at y = 214. The pictures of these executions show both
  // men, and the head lies 28 pixels above it with fists and 26 with a knife. So only an execution reaches the door.
  for (const auto weapon : {WeaponKind::None, WeaponKind::Knife}) {
    SCOPED_TRACE(static_cast<i32>(weapon));
    auto player = overVictim(room, below, 90, weapon);
    walk(player, {0, 0}, 10);
    EXPECT_EQ(leaf(player).swingSpeed, 0);
    player.step({.executePressed = true});
    ASSERT_TRUE(player.executing());
    player.step({});
    // objDoorH: he is not left of the hinge and stands below the end of the leaf, so swingspeed=7.
    EXPECT_EQ(leaf(player).swingSpeed, 7);
    EXPECT_EQ(leaf(player).swinger, DoorState::Swinger::Player);
    EXPECT_EQ(creaks(player), 1);
    // It turns by 7, 6.75, 6.5 and so on, and has left both of them long before it is slow enough for another push.
    constexpr i32 steps = 7 * 4;
    i32 sounds = 0;
    for (i32 tick = 0; tick < steps; ++tick) {
      ASSERT_TRUE(player.executing());
      player.step({.movement = {0, -1}});
      sounds += creaks(player);
    }
    EXPECT_EQ(leaf(player).swingSpeed, 0);
    EXPECT_EQ(leaf(player).angle, steps * (7 + 0.25F) / 2);
    EXPECT_EQ(sounds, 0);
    EXPECT_EQ(player.position(), below) << "He walks while he finishes somebody";
    for (i32 tick = 0; tick < 200 && player.executing(); ++tick) player.step({.attackPressed = true});
    ASSERT_FALSE(player.executing());
    walk(player, {0, 0}, 40);
    EXPECT_EQ(leaf(player).angle, steps * (7 + 0.25F) / 2) << "The open door moves again";
    EXPECT_EQ(player.position(), below);
  }
}

TEST_F(ExecutionDoorTest, TheDoorStaysClosedBesideAnExecutionThatDoesNotReachIt) {
  // The bodies lie along the wall, or the head points away: 21 pixels of the player are left above his place, up to y = 201.
  for (const f32 direction : {0.0F, 180.0F, 270.0F}) {
    SCOPED_TRACE(direction);
    auto player = overVictim(room, below, direction);
    player.step({.executePressed = true});
    ASSERT_TRUE(player.executing());
    for (i32 tick = 0; tick < 200 && player.executing(); ++tick) {
      player.step({.attackPressed = true});
      EXPECT_EQ(leaf(player).swingSpeed, 0);
      EXPECT_EQ(creaks(player), 0);
    }
    EXPECT_FALSE(player.executing());
    EXPECT_EQ(leaf(player).angle, 0);
  }
}

TEST_F(ExecutionDoorTest, ABatReachesTheDoorOnlyWithABlow) {
  // sprPBatKill shows only the player. He holds the bat behind himself, and the blow swings it 27 pixels to the front.
  auto player = overVictim(room, below, 90, WeaponKind::Bat);
  player.step({.executePressed = true});
  walk(player, {0, 0}, 10);
  ASSERT_TRUE(player.executing());
  EXPECT_EQ(leaf(player).swingSpeed, 0);
  player.step({.attackPressed = true});
  player.step({});
  EXPECT_EQ(leaf(player).swingSpeed, 7);
}

TEST_F(ExecutionDoorTest, TheDoorKnocksOutWhoeverStandsBehindIt) {
  auto state = overVictim(room, below, 90).state();
  auto& guard = state.enemies.at(1);
  guard = spawnEnemy({EnemyKind::Stationary, hinge + glm::vec2(16, -18), 270}, state.random);
  guard.weapon = WeaponKind::Club;
  guard.checkDelay = 30;
  RoomSession player(room, below, std::move(state));
  player.step({.executePressed = true});
  walk(player, {0, 0}, 8);
  ASSERT_TRUE(player.executing());
  EXPECT_TRUE(player.state().enemies[1].knockedOut);
  EXPECT_EQ(player.state().weapons.size(), 1u);
  EXPECT_EQ(player.score().summary(0).boldness, 480) << "180 points, and 300 times 1 because nobody hunts the player";
}

TEST_F(ExecutionDoorTest, ALeafInTheWaySwingsUntilTheEnd) {
  // This close to the hinge the leaf cannot leave the two of them: it turns back at 135 degrees and gets a new push as soon
  // as it is slow. The source does that too. Whoever stands there leaves room for it.
  constexpr glm::vec2 close{266, 215};
  auto player = overVictim(room, close, 90);
  player.step({.executePressed = true});
  walk(player, {0, 0}, 1);
  i32 sounds = creaks(player);
  for (i32 tick = 0; tick < 300; ++tick) {
    player.step({});
    ASSERT_NE(leaf(player).swingSpeed, 0) << tick;
    sounds += creaks(player);
  }
  EXPECT_EQ(sounds, 1) << "It creaks only when it starts from rest";
  for (i32 tick = 0; tick < 200 && player.executing(); ++tick) player.step({.attackPressed = true});
  ASSERT_FALSE(player.executing());
  // A free door loses 0.25 of at most 8 in every step.
  walk(player, {0, 0}, 8 * 4);
  EXPECT_EQ(leaf(player).swingSpeed, 0);
  EXPECT_FALSE(overlaps(leaf(player).shape(room.doors[door]), collisionShape(room.playerMask, player.position())));
  EXPECT_EQ(player.position(), close);
}

TEST_F(ExecutionDoorTest, LockedAndBrokenDoorsStayAsTheyAre) {
  for (const bool locked : {true, false}) {
    SCOPED_TRACE(locked);
    auto state = overVictim(room, below, 90).state();
    (locked ? state.doors[door].barred : state.doors[door].destroyed) = true;
    RoomSession player(room, below, std::move(state));
    player.step({.executePressed = true});
    ASSERT_TRUE(player.executing());
    for (i32 tick = 0; tick < 30; ++tick) {
      player.step({});
      EXPECT_EQ(creaks(player), 0);
    }
    EXPECT_EQ(leaf(player).angle, 0);
    EXPECT_EQ(leaf(player).swingSpeed, 0);
  }
}

}
}
