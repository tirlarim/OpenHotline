#include "scene/WalkRun.hpp"

#include <glm/geometric.hpp>
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <stdexcept>

namespace {

using namespace openhotline;

class MetroTest : public testing::Test {
protected:
  const std::filesystem::path rooms{OPENHOTLINE_TEST_ROOMS};

  void SetUp() override {
    if (!std::filesystem::is_directory(rooms)) GTEST_SKIP() << "Missing GMX room assets at " << rooms;
  }
};

void walk(WalkSession& player, glm::vec2 direction, int steps) {
  for (int i = 0; i < steps; ++i) player.step({direction});
}

void walkTo(WalkRun& run, glm::vec2 direction, float coordinate) {
  for (int tick = 0; tick < 170; ++tick) {
    const auto position = run.player().position();
    const float distance = direction.x != 0 ? (coordinate - position.x) * direction.x :
                                              (coordinate - position.y) * direction.y;
    if (distance < 2) break;
    run.step({.movement = direction});
  }
  for (int tick = 0; tick < 6; ++tick) run.step({});
}

WalkSession movementSession(const WalkRoom& room, glm::vec2 position) {
  WalkSession initial(room, position);
  auto state = initial.state();
  for (auto& enemy : state.enemies) enemy.active = false;
  return WalkSession(room, position, std::move(state));
}

bool overlaps(const WalkRoom& room, glm::vec2 player) {
  const auto& mask = room.playerMask;
  for (const auto& solid : room.obstacles) {
    if (player.x + mask.left < solid.right && player.x + mask.right > solid.left &&
        player.y + mask.top < solid.bottom && player.y + mask.bottom > solid.top) return true;
  }
  return false;
}

std::size_t doorAt(const WalkRoom& room, glm::vec2 hinge) {
  for (std::size_t index = 0; index < room.doors.size(); ++index) {
    if (room.doors[index].draw.position == hinge) return index;
  }
  throw std::runtime_error("Missing GMX door at its Create event position");
}

void checkSwing(const DoorDefinition& door, CollisionBox playerMask,
                glm::vec2 contact, float expectedSpeed) {
  DoorState state;
  state.contactPlayer(door, contact, playerMask);
  EXPECT_EQ(state.swingSpeed, expectedSpeed) << "Door collision selects the wrong swing direction";
  state.step(door, {});
  EXPECT_EQ(state.angle, expectedSpeed) << "Door does not rotate by its GMX swing speed";
  const auto decay = std::copysign(0.25F, expectedSpeed);
  EXPECT_EQ(state.swingSpeed, expectedSpeed - decay) << "Door has incorrect angular damping";
  for (int frame = 1; frame < static_cast<int>(std::abs(expectedSpeed) * 4); ++frame) state.step(door, {});
  const auto steps = std::abs(expectedSpeed) * 4;
  const auto finalAngle = std::copysign(steps * (std::abs(expectedSpeed) + 0.25F) / 2, expectedSpeed);
  EXPECT_TRUE(state.swingSpeed == 0 && state.angle == finalAngle) << "Door did not settle at its GMX resting angle";
}

TEST_F(MetroTest, UnlockedDoorsSwingAndPersist) {
  const auto room = loadWalkRoom(rooms / "rmTrainstationEntrance.room.gmx");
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

  // A rotated rectangle must leave the empty corner of its enclosing AABB free.
  DoorState rotated{45, 0};
  rotated.contactPlayer(horizontal, {280, 195}, room.playerMask);
  EXPECT_EQ(rotated.swingSpeed, 0) << "Door collision used its enclosing AABB";
  rotated.contactPlayer(horizontal, {270, 182}, room.playerMask);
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

  EXPECT_TRUE(room.persistent) << "The entrance GMX room should be persistent";
  WalkSession restored(room, room.spawn, fromOutside.state());
  EXPECT_TRUE(restored.doors()[first].angle == fromOutside.doors()[first].angle &&
      restored.doors()[first].swingSpeed == fromOutside.doors()[first].swingSpeed)
      << "Door state was lost on returning to the room";
}

void checkLockedDoor(const WalkRoom& room, glm::vec2 hinge, glm::vec2 spawn, glm::vec2 direction,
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

TEST_F(MetroTest, EnemiesOpenDoorsAndPlayerSlamsKnockOut) {
  const auto room = loadWalkRoom(rooms / "rmTrainstationEntrance.room.gmx");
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
    EXPECT_EQ(slam.score().summary(0).boldness, 180);
    EXPECT_EQ(slam.score().summary(0).kills.defeated, 0);

    auto state = slam.state();
    WalkSession returned(room, room.spawn, state);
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
    WalkSession idle(room, trial.position(), state);
    walk(idle, door.horizontal ? glm::vec2(0, -1) : glm::vec2(1, 0), 20);
    const auto expected = door.horizontal ? WeaponKind::Bat : WeaponKind::Knife;
    EXPECT_TRUE(idle.state().weapons.size() == 1 && idle.state().weapons.front().kind == expected)
        << "The idle enemy did not drop the Metro-specific door weapon";
  }
}

TEST_F(MetroTest, IdleEnemiesRequireLineOfSight) {
  const auto room = loadWalkRoom(rooms / "rmTrainstationEntrance.room.gmx");
  ASSERT_EQ(room.enemies.size(), 2u);
  WalkSession behindDoor(room, {304, 395});
  walk(behindDoor, {0, 0}, 40);
  EXPECT_EQ(behindDoor.state().enemies[1].kind, EnemyKind::Smoke)
      << "The idle enemy detected the player through the closed entrance door";
  WalkSession exposed(room, {304, 300});
  exposed.setInvulnerable(true);
  walk(exposed, {0, 0}, 20);
  EXPECT_TRUE(exposed.state().enemies[1].kind == EnemyKind::Stationary &&
      exposed.state().enemies[1].alerted())
      << "The smoker did not activate on a clear line of sight";
  EXPECT_TRUE(glm::distance(exposed.state().enemies[1].position, room.enemies[1].position) > 1)
      << "The alerted enemy did not move toward the player";
}

TEST(NavigationGridTest, RoutesAroundWallsAndRejectsSealedPartitions) {
  const std::array partial{CollisionBox{40, 0, 56, 64}};
  const NavigationGrid grid(96, 96, partial, 8);
  const glm::vec2 start(24, 24);
  const glm::vec2 goal(72, 24);
  EXPECT_FALSE(grid.segmentClear(start, goal)) << "Navigation failed to detect the intervening wall";
  const auto route = grid.path(start, goal);
  EXPECT_TRUE(!route.empty() && route.back() == goal) << "Navigation cannot find the route around a wall";
  auto previous = start;
  for (const auto point : route) {
    EXPECT_TRUE(grid.segmentClear(previous, point)) << "Navigation route crosses a wall";
    previous = point;
  }
  const std::array barrier{CollisionBox{40, 0, 56, 96}};
  const NavigationGrid blocked(96, 96, barrier, 8);
  EXPECT_TRUE(blocked.path(start, goal).empty()) << "Navigation crossed a sealed partition";
}

TEST_F(MetroTest, EntrancePursuitRoutesAroundWallAndReplans) {
  const auto room = loadWalkRoom(rooms / "rmTrainstationEntrance.room.gmx");
  auto chase = makeAiTrial(room, AiTrial::WallChase);
  bool usedPath = false;
  bool reachedHall = false;
  for (int tick = 0; tick < 300 && !chase.dead(); ++tick) {
    chase.step({});
    const auto& enemy = chase.state().enemies.front();
    if (enemy.mode == EnemyMode::Navigate && !enemy.path.empty()) usedPath = true;
    if (enemy.position.y > 205) reachedHall = true;
    const auto mask = collisionShape(room.enemyAssets.art(enemy.sprite()).mask, enemy.position, enemy.direction);
    for (const auto obstacle : room.obstacles) {
      EXPECT_FALSE(openhotline::overlaps(mask, obstacle)) << "A pursuing enemy entered a solid obstacle";
    }
  }
  EXPECT_TRUE(usedPath && reachedHall && chase.dead()) << "Enemy could not navigate around the bathroom wall and attack";

  auto movingTarget = makeAiTrial(room, AiTrial::WallChase);
  movingTarget.setInvulnerable(true);
  walk(movingTarget, {0, 0}, 10);
  const auto firstGoal = movingTarget.state().enemies.front().pathGoal;
  walk(movingTarget, {1, 0}, 30);
  const auto& pursuit = movingTarget.state().enemies.front();
  EXPECT_TRUE(pursuit.mode == EnemyMode::Charge || glm::distance(pursuit.pathGoal, firstGoal) > 16)
      << "Enemy did not update its route when the target moved";
}

TEST_F(MetroTest, EnemyMeleeContactAndDeathSprites) {
  const auto room = loadWalkRoom(rooms / "rmTrainstationEntrance.room.gmx");
  auto attack = makeAiTrial(room, AiTrial::MeleeAttack);
  bool attacked = false;
  for (int tick = 0; tick < 90 && !attack.dead(); ++tick) {
    attack.step({});
    attacked |= attack.state().enemies.front().attacking;
  }
  EXPECT_TRUE(attacked && attack.dead()) << "Melee contact did not enter the attack and kill the player";
  EXPECT_FALSE(attack.stairsContact()) << "A dead player could still travel";
  walk(attack, {1, 0}, 60);
  const auto corpse = attack.position();
  walk(attack, {1, 0}, 20);
  EXPECT_EQ(attack.position(), corpse) << "Input moved the dead player";

  for (const auto weapon : {WeaponKind::Pipe, WeaponKind::Bat, WeaponKind::Knife}) {
    SCOPED_TRACE(static_cast<int>(weapon));
    auto trial = makeAiTrial(room, AiTrial::MeleeAttack);
    auto state = trial.state();
    state.enemies.front().weapon = weapon;
    WalkSession variant(room, trial.position(), std::move(state));
    for (int tick = 0; tick < 90 && !variant.dead(); ++tick) variant.step({});
    EXPECT_TRUE(variant.dead()) << "A Metro melee weapon could not kill";
    std::vector<SpriteDraw> draws;
    variant.appendEnemyDraws(draws);
    const auto deathSprite = weapon == WeaponKind::Knife ? "sprPBackCut" : "Blunt";
    const bool drewDeathSprite = std::ranges::any_of(draws, [&](const auto& draw) {
      return draw.texture.filename().string().find(deathSprite) != std::string::npos;
    });
    EXPECT_TRUE(drewDeathSprite) << "The player's death sprite did not match the melee weapon";
  }

  auto missed = makeAiTrial(room, AiTrial::MeleeAttack);
  auto missedState = missed.state();
  missedState.enemies.front().direction = 0;
  missedState.enemies.front().speed = 3;
  WalkSession sidestep(room, {320, 277}, std::move(missedState));
  sidestep.step({{0, 1}});
  EXPECT_TRUE(sidestep.state().enemies.front().attacking && !sidestep.dead())
      << "A melee attack outside its collision mask incorrectly killed the player";
}

TEST_F(MetroTest, EnemyReturnsToPostAfterPlayerDeath) {
  const auto room = loadWalkRoom(rooms / "rmTrainstationEntrance.room.gmx");
  auto returning = makeAiTrial(room, AiTrial::ReturnToPost);
  bool returned = false;
  for (int tick = 0; tick < 330; ++tick) {
    returning.step({});
    const auto& enemy = returning.state().enemies.front();
    if (returning.dead() && enemy.mode == EnemyMode::Standby &&
        glm::distance(enemy.position, enemy.spawn) <= 4) returned = true;
  }
  EXPECT_TRUE(returned) << "Stationary enemy did not return to its post after losing its target";
}

TEST_F(MetroTest, LowerFloorPursuitAndLostTarget) {
  const auto room = loadWalkRoom(rooms / "rmTrainstationDownstairs.room.gmx");
  auto chase = makeAiTrial(room, AiTrial::WallChase);
  const auto active = [](const WalkSession& session) -> const EnemyState& {
    const auto it = std::ranges::find_if(session.state().enemies, &EnemyState::active);
    if (it == session.state().enemies.end()) throw std::runtime_error("AI trial has no active enemy");
    return *it;
  };
  bool usedPath = false;
  for (int tick = 0; tick < 350 && !chase.dead(); ++tick) {
    chase.step({});
    const auto& enemy = active(chase);
    usedPath |= enemy.mode == EnemyMode::Navigate && !enemy.path.empty();
    const auto shape = collisionShape(room.enemyAssets.art(enemy.sprite()).mask, enemy.position, enemy.direction);
    for (const auto obstacle : room.obstacles) {
      EXPECT_FALSE(openhotline::overlaps(shape, obstacle)) << "Downstairs enemy hit a wall or locker during pursuit";
    }
  }
  EXPECT_TRUE(usedPath && chase.dead()) << "Enemy could not route around the lower-floor wall and lockers";

  auto lost = makeAiTrial(room, AiTrial::LostTarget);
  bool searched = false;
  bool returned = false;
  for (int tick = 0; tick < 250; ++tick) {
    lost.step({});
    const auto& enemy = active(lost);
    searched |= enemy.mode == EnemyMode::Search;
    returned |= enemy.mode == EnemyMode::Standby && glm::distance(enemy.position, enemy.spawn) <= 4;
  }
  EXPECT_TRUE(searched && returned && !lost.dead())
      << "Enemy did not search and return after a locked door blocked its target";
}

TEST_F(MetroTest, MobileEnemiesPatrolWhileStationaryEnemiesHoldPost) {
  const auto room = loadWalkRoom(rooms / "rmTrainstationDownstairs.room.gmx");
  EXPECT_EQ(room.enemies.size(), 7u) << "The lower floor should have six melee enemies and a carrier";
  WalkSession session(room, {620, 470});
  const auto initial = session.state().enemies;
  walk(session, {0, 0}, 24);
  int moved = 0;
  for (std::size_t index = 0; index < initial.size(); ++index) {
    const auto& before = initial[index];
    const auto& after = session.state().enemies[index];
    if (before.kind == EnemyKind::Mobile) {
      if (glm::distance(before.position, after.position) > 1) ++moved;
    } else {
      EXPECT_EQ(before.position, after.position) << "An undetected stationary enemy left its post";
    }
  }
  EXPECT_EQ(moved, 2) << "The mobile enemies did not patrol";
}

constexpr std::array meleeWeapons{WeaponKind::None, WeaponKind::Club, WeaponKind::Pipe, WeaponKind::Bat, WeaponKind::Knife};

TEST_F(MetroTest, PlayerMeleeHitsAndRespectsCooldown) {
  const auto room = loadWalkRoom(rooms / "rmTrainstationEntrance.room.gmx");
  constexpr WalkInput attack{.attackPressed = true};
  constexpr std::array reloadSteps{20, 19, 22, 25, 10};
  for (std::size_t index = 0; index < meleeWeapons.size(); ++index) {
    const auto weapon = meleeWeapons[index];
    SCOPED_TRACE(static_cast<int>(weapon));
    auto player = makeCombatTrial(room, CombatTrial::Strike, weapon);
    const auto entry = player;
    EXPECT_FALSE(overlaps(room, player.position())) << "The combat trial starts inside a wall";
    player.step(attack);
    const auto& enemy = player.state().enemies.front();
    EXPECT_TRUE(player.attacking());
    EXPECT_EQ(player.reload(), reloadSteps[index]) << "Wrong GMX cooldown on attack";
    EXPECT_TRUE(player.state().weapons.size() == 1 && player.state().weapons.front().kind == WeaponKind::Club)
        << "A struck enemy did not drop its weapon";
    EXPECT_TRUE(weapon == WeaponKind::None ? enemy.knockedOut && !enemy.corpse : enemy.corpse.has_value())
        << "Fists must stun and an armed strike must kill";
    EXPECT_EQ(player.score().summary(0).kills.points, weapon == WeaponKind::None ? 0 : 200);
    EXPECT_EQ(player.score().summary(0).boldness, weapon == WeaponKind::None ? 200 : 0);
    std::vector<SpriteDraw> sprites;
    player.appendPlayerDraws(sprites);
    ASSERT_FALSE(sprites.empty());
    EXPECT_TRUE(sprites.back().texture.filename().string().starts_with("sprPAttack"))
        << "The player attack sprite was not drawn";
    player.step(attack);
    EXPECT_EQ(player.state().weapons.size(), 1u) << "A repeated hit duplicated an enemy weapon";
    if (weapon != WeaponKind::None) {
      const WalkSession returned(room, entry.position(), player.state(), player.inventory());
      EXPECT_TRUE(returned.state().enemies.front().corpse == enemy.corpse &&
          returned.inventory().weapon == weapon)
          << "Death or inventory was lost in the room snapshot";
      sprites.clear();
      returned.appendEnemyDraws(sprites);
      EXPECT_TRUE(std::ranges::any_of(sprites, [](const auto& draw) { return draw.depth == 2; }))
          << "The slain enemy has no corpse at the GMX depth";
    }
  }
}

TEST_F(MetroTest, PlayerExecutesKnockedOutEnemies) {
  const auto room = loadWalkRoom(rooms / "rmTrainstationEntrance.room.gmx");
  constexpr WalkInput execute{.executePressed = true};
  for (const auto weapon : meleeWeapons) {
    SCOPED_TRACE(static_cast<int>(weapon));
    auto finish = makeCombatTrial(room, CombatTrial::Execution, weapon);
    finish.step(execute);
    EXPECT_TRUE(finish.executing() && finish.state().enemies.front().executing) << "Space did not begin an execution";
    const auto position = finish.position();
    EXPECT_FALSE(finish.stairsContact()) << "Room travel was available during an execution";
    for (int tick = 0; tick < 150 && finish.executing(); ++tick) {
      WalkInput input;
      input.movement = {0, 1};
      input.attackPressed = tick % 16 == 0;
      finish.step(input);
      EXPECT_TRUE(glm::distance(finish.position(), position) < 0.1F) << "A player could move during an execution";
      if (tick == 0) {
        std::vector<SpriteDraw> sprites;
        finish.appendPlayerDraws(sprites);
        ASSERT_FALSE(sprites.empty());
        EXPECT_EQ(sprites.back().depth, 0) << "The execution sprites are not drawn at the GMX depth";
      }
    }
    EXPECT_TRUE(!finish.executing() && finish.state().enemies.front().corpse.has_value())
        << "Execution did not leave a body";
    EXPECT_TRUE(finish.inventory().weapon == weapon && finish.reload() > 0)
        << "Execution lost the player's weapon or cooldown";
  }
}

TEST_F(MetroTest, PlayerMeleeAndExecutionsRespectDirectionAndWalls) {
  const auto room = loadWalkRoom(rooms / "rmTrainstationEntrance.room.gmx");
  WalkInput attack{.attackPressed = true};
  constexpr WalkInput execute{.executePressed = true};
  auto miss = makeCombatTrial(room, CombatTrial::Strike, WeaponKind::Bat);
  attack.look = glm::vec2(-80, 0);
  miss.step(attack);
  EXPECT_TRUE(!miss.state().enemies.front().corpse && miss.state().weapons.empty()) << "A backwards attack hit the enemy";
  attack.look.reset();

  auto blockedRoom = room;
  blockedRoom.obstacles.push_back({310, 270, 314, 290});
  auto blocked = makeCombatTrial(blockedRoom, CombatTrial::Strike, WeaponKind::Bat);
  blocked.step(attack);
  EXPECT_FALSE(blocked.state().enemies.front().corpse) << "A melee strike passed through a solid wall";
  auto blockedFinish = makeCombatTrial(blockedRoom, CombatTrial::Execution, WeaponKind::None);
  blockedFinish.step(execute);
  EXPECT_FALSE(blockedFinish.executing()) << "An execution passed through a solid wall";
}

TEST_F(MetroTest, PlayerPicksUpExchangesAndDropsWeapons) {
  const auto room = loadWalkRoom(rooms / "rmTrainstationEntrance.room.gmx");
  constexpr WalkInput use{.secondaryReleased = true};
  auto pickup = makeCombatTrial(room, CombatTrial::Pickup, WeaponKind::Pipe);
  pickup.step(use);
  EXPECT_TRUE(pickup.inventory().weapon == WeaponKind::Pipe && pickup.inventory().ammo == 24 &&
      pickup.state().weapons.empty())
      << "Pickup did not transfer the weapon and ammo";
  pickup.step(use);
  EXPECT_TRUE(pickup.inventory().weapon == WeaponKind::None && pickup.state().weapons.size() == 1 &&
      pickup.state().weapons.front().ammo == 24 && pickup.state().weapons.front().speed > 0)
      << "Throw did not transfer the held weapon into a moving object";

  auto exchange = makeCombatTrial(room, CombatTrial::Pickup, WeaponKind::Pipe);
  exchange = WalkSession(room, exchange.position(), exchange.state(), {WeaponKind::Club, 8});
  exchange.step(use);
  EXPECT_TRUE(exchange.inventory().weapon == WeaponKind::Pipe && exchange.state().weapons.size() == 1 &&
      exchange.state().weapons.front().kind == WeaponKind::Club &&
      exchange.state().weapons.front().ammo == 8)
      << "Swapping weapons lost an item or ammo";

  auto drop = makeCombatTrial(room, CombatTrial::Throw, WeaponKind::Bat);
  WalkInput hold;
  hold.secondaryHeld = true;
  for (int i = 0; i < 19; ++i) drop.step(hold);
  EXPECT_EQ(drop.inventory().weapon, WeaponKind::Bat) << "Long press dropped too early";
  drop.step(hold);
  EXPECT_TRUE(drop.inventory().weapon == WeaponKind::None && drop.state().weapons.size() == 1 &&
      drop.state().weapons.front().speed < 3 && drop.state().weapons.front().position.y < drop.position().y)
      << "Long press did not drop the weapon to the side";
  drop.step(use);
  EXPECT_EQ(drop.inventory().weapon, WeaponKind::None) << "Releasing a long press triggered another pickup";
}

TEST_F(MetroTest, ThrownWeaponsHitEnemiesAndBounceOffWalls) {
  const auto room = loadWalkRoom(rooms / "rmTrainstationEntrance.room.gmx");
  constexpr WalkInput use{.secondaryReleased = true};
  auto thrown = makeCombatTrial(room, CombatTrial::Throw, WeaponKind::Bat);
  thrown.step(use);
  for (int i = 0; i < 15 && !thrown.state().enemies.front().knockedOut; ++i) thrown.step({});
  EXPECT_TRUE(thrown.state().enemies.front().knockedOut && thrown.state().weapons.size() == 2)
      << "The thrown bat did not knock out and disarm the enemy";

  auto blockedRoom = room;
  blockedRoom.obstacles.push_back({349, 265, 353, 295});
  auto blockedThrow = makeCombatTrial(blockedRoom, CombatTrial::Throw, WeaponKind::Bat);
  blockedThrow.step(use);
  for (int i = 0; i < 15; ++i) blockedThrow.step({});
  EXPECT_TRUE(!blockedThrow.state().enemies.front().knockedOut && blockedThrow.state().weapons.size() == 1 &&
      blockedThrow.state().weapons.front().position.x < 349)
      << "The weapon passed through a wall";

  auto knifeTrial = makeCombatTrial(room, CombatTrial::Throw, WeaponKind::Knife);
  knifeTrial.step(use);
  for (int i = 0; i < 15; ++i) knifeTrial.step({});
  const auto& victim = knifeTrial.state().enemies.front();
  EXPECT_TRUE(victim.knockedOut || victim.corpse) << "A thrown knife missed its target";
  EXPECT_EQ(knifeTrial.state().weapons.size(), victim.corpse ? 1u : 2u) << "Thrown knife impact duplicated a weapon";
}

TEST_F(MetroTest, DeathDropsHeldWeaponAndRetryRestoresIt) {
  const auto room = loadWalkRoom(rooms / "rmTrainstationEntrance.room.gmx");
  auto attackOnPlayer = makeAiTrial(room, AiTrial::MeleeAttack);
  auto armedPlayer = WalkSession(room, attackOnPlayer.position(), attackOnPlayer.state(), {WeaponKind::Pipe, 12});
  const auto armedEntry = armedPlayer;
  for (int i = 0; i < 60 && !armedPlayer.dead(); ++i) armedPlayer.step({});
  EXPECT_TRUE(armedPlayer.dead() && armedPlayer.inventory().weapon == WeaponKind::None &&
      armedPlayer.state().weapons.size() == 1 && armedPlayer.state().weapons.front().ammo == 12)
      << "Dying while armed did not drop exactly one weapon with its ammo";
  armedPlayer = armedEntry;
  EXPECT_TRUE(!armedPlayer.dead() && armedPlayer.inventory().weapon == WeaponKind::Pipe &&
      armedPlayer.state().weapons.empty())
      << "Retry lost or duplicated the weapon";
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

TEST_F(MetroTest, LowerFloorAndAlleyDoorsStayLocked) {
  const auto downstairs = loadWalkRoom(rooms / "rmTrainstationDownstairs.room.gmx");
  EXPECT_EQ(downstairs.doors.size(), 3u) << "Incorrect number of downstairs doors";
  EXPECT_TRUE(std::ranges::all_of(downstairs.doors, [](const auto& door) { return door.solid; }))
      << "The downstairs door solid overrides were lost";
  checkLockedDoor(downstairs, {485, 128}, {456, 144}, {1, 0}, {475, 144});
  checkLockedDoor(downstairs, {485, 128}, {512, 144}, {-1, 0}, {495, 144});

  const auto alley = loadWalkRoom(rooms / "rmAlley.room.gmx");
  EXPECT_EQ(alley.doors.size(), 3u) << "Incorrect number of alley doors";
  EXPECT_TRUE(std::ranges::all_of(alley.doors, [](const auto& door) { return door.solid; }))
      << "The alley door solid overrides were lost";
  checkLockedDoor(alley, {128, 261}, {144, 284}, {0, -1}, {144, 271});
  checkLockedDoor(alley, {128, 261}, {144, 237}, {0, 1}, {144, 251});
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
  run.startStairTrial();
  ASSERT_TRUE(run.room().stairs);
  constexpr WalkInput up{.movement = {0, -1}};
  constexpr WalkInput down{.movement = {0, 1}};
  EXPECT_FALSE(run.player().stairsOpen());
  EXPECT_EQ(run.player().remainingEnemies(), 1u);

  for (int tick = 0; tick < 30; ++tick) EXPECT_FALSE(run.step(up));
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

  for (int tick = 0; tick < 60; ++tick) EXPECT_FALSE(run.step({}));
  const auto before = run.player().state();
  ASSERT_TRUE(before.enemies.front().corpse);
  ASSERT_EQ(before.weapons.size(), 1u);
  ASSERT_EQ(before.weapons.front().speed, 0);

  for (int tick = 0; tick < 20 && !run.leaving(); ++tick) EXPECT_FALSE(run.step(up));
  ASSERT_TRUE(run.leaving());
  EXPECT_FALSE(run.step(up));
  EXPECT_GT(run.fade(), 0);
  for (int tick = 1; tick < 17; ++tick) EXPECT_FALSE(run.step(up));
  EXPECT_TRUE(run.step(up));
  EXPECT_EQ(run.fade(), 1);
  ASSERT_TRUE(run.room().stairs);
  EXPECT_EQ(run.room().stairs->direction.y, 1);
  EXPECT_FALSE(run.player().stairsContact());
  EXPECT_EQ(run.player().inventory().weapon, WeaponKind::Bat);
  EXPECT_EQ(run.player().inventory().ammo, 12);

  for (int tick = 0; tick < 36; ++tick) EXPECT_FALSE(run.step({}));
  EXPECT_EQ(run.fade(), 0);
  bool returned = false;
  for (int tick = 0; tick < 45 && !returned; ++tick) returned = run.step(down);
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

TEST_F(MetroTest, BriefcaseDropsOnceAndSlidesFromTheCarrier) {
  const auto room = loadWalkRoom(rooms / "rmTrainstationDownstairs.room.gmx");
  ASSERT_TRUE(room.briefcaseArt);
  auto state = WalkSession(room, room.spawn).state();
  for (auto& enemy : state.enemies) enemy.active = enemy.kind == EnemyKind::Briefcase;
  auto carrier = std::ranges::find(state.enemies, EnemyKind::Briefcase, &EnemyState::kind);
  ASSERT_NE(carrier, state.enemies.end());
  carrier->direction = 270;
  const auto carrierPosition = carrier->position;
  WalkSession player(room, carrierPosition - glm::vec2(24, 0), state, {WeaponKind::Bat, 12});
  EXPECT_FALSE(player.state().briefcase);
  player.step({.attackPressed = true});
  ASSERT_TRUE(player.state().briefcase);
  const auto start = *player.state().briefcase;
  EXPECT_EQ(start.position, carrierPosition - glm::vec2(6, 0));
  EXPECT_GE(start.speed, 1);
  EXPECT_LT(start.speed, 2);
  player.step({});
  EXPECT_GT(player.state().briefcase->position.x, start.position.x);
  EXPECT_NE(player.state().briefcase->angle, start.angle);
  walk(player, {0, 0}, 25);
  ASSERT_TRUE(player.state().briefcase);
  const auto settled = *player.state().briefcase;
  EXPECT_EQ(settled.speed, 0);

  player.step({.secondaryPressed = true});
  EXPECT_FALSE(player.inventory().briefcase) << "The pickup requires overlap with the case";
  player.step({.attackPressed = true});
  ASSERT_TRUE(player.state().briefcase);
  EXPECT_EQ(player.state().briefcase->position, settled.position);
  EXPECT_EQ(player.state().briefcase->angle, settled.angle);

  std::vector<SpriteDraw> draws;
  player.appendRoomDraws(draws, false);
  EXPECT_TRUE(std::ranges::any_of(draws, [](const SpriteDraw& draw) {
    return draw.texture.filename() == "sprArrow_0.png";
  })) << "A cleared floor should point to the dropped briefcase";
}

TEST_F(MetroTest, CasePickupUsesRightPressEvenBeforeFloorClear) {
  const auto room = loadWalkRoom(rooms / "rmTrainstationDownstairs.room.gmx");
  ASSERT_TRUE(room.briefcaseArt);
  auto state = WalkSession(room, room.spawn).state();
  const glm::vec2 position{388, 100};
  state.briefcase = BriefcaseDrop{position, 1, 25, 1, 0};
  WalkSession player(room, position, std::move(state));
  player.setInvulnerable(true);
  ASSERT_GT(player.remainingEnemies(), 0u);

  player.step({.secondaryReleased = true});
  ASSERT_TRUE(player.state().briefcase);
  EXPECT_FALSE(player.inventory().briefcase);
  std::vector<SpriteDraw> draws;
  player.appendRoomDraws(draws, false);
  EXPECT_EQ(draws.size(), 2u) << "The arrow stays hidden while enemies remain";

  player.step({.secondaryPressed = true});
  EXPECT_TRUE(player.inventory().briefcase);
  EXPECT_FALSE(player.state().briefcase);
  EXPECT_FALSE(player.stairsOpen()) << "Picking up the case does not defeat enemies";
}

TEST_F(MetroTest, BriefcaseExecutionUsesBagSpritesAndKeepsTheCase) {
  const auto room = loadWalkRoom(rooms / "rmTrainstationEntrance.room.gmx");
  auto trial = makeCombatTrial(room, CombatTrial::Execution, WeaponKind::None);
  WalkSession carrying(room, trial.position(), trial.state(), {.briefcase = true});
  carrying.step({.executePressed = true});
  ASSERT_TRUE(carrying.executing());
  std::vector<SpriteDraw> draws;
  carrying.appendPlayerDraws(draws);
  ASSERT_FALSE(draws.empty());
  EXPECT_EQ(draws.back().texture.filename(), "sprPBagKill_0.png");

  for (int tick = 0; tick < 60 && carrying.executing(); ++tick) {
    carrying.step({.attackPressed = tick % 16 == 0});
  }
  EXPECT_FALSE(carrying.executing());
  EXPECT_TRUE(carrying.state().enemies.front().corpse);
  EXPECT_TRUE(carrying.inventory().briefcase);
}

TEST_F(MetroTest, ReturningUpstairsWithTheBriefcaseStartsTheTrain) {
  WalkRun run(rooms / "rmTrainstationEntrance.room.gmx");
  ASSERT_TRUE(run.startBriefcaseTrial());
  ASSERT_TRUE(run.room().briefcaseArt);
  EXPECT_EQ(run.player().remainingEnemies(), 1u);

  EXPECT_FALSE(run.step({.attackPressed = true}));
  ASSERT_TRUE(run.player().state().briefcase);
  EXPECT_TRUE(run.player().stairsOpen());
  for (int tick = 0; tick < 24; ++tick) EXPECT_FALSE(run.step({}));
  const auto target = run.player().state().briefcase->position;
  for (int tick = 0; tick < 18; ++tick) {
    const auto delta = target - run.player().position();
    if (glm::length(delta) <= 6) break;
    EXPECT_FALSE(run.step({.movement = glm::normalize(delta)}));
  }
  EXPECT_FALSE(run.step({.secondaryPressed = true, .secondaryReleased = true}));
  ASSERT_TRUE(run.player().inventory().briefcase);
  EXPECT_EQ(run.player().inventory().weapon, WeaponKind::None);
  EXPECT_FALSE(run.player().state().briefcase);
  ASSERT_EQ(run.player().state().weapons.size(), 1u);
  EXPECT_EQ(run.player().state().weapons.front().kind, WeaponKind::Bat);
  EXPECT_EQ(run.player().state().weapons.front().ammo, 12);

  // Neither a click nor a hold can pick up the dropped bat while carrying the briefcase.
  for (int tick = 0; tick < 45; ++tick) EXPECT_FALSE(run.step({.secondaryHeld = true}));
  EXPECT_FALSE(run.step({.secondaryReleased = true}));
  EXPECT_TRUE(run.player().inventory().briefcase);
  EXPECT_EQ(run.player().inventory().weapon, WeaponKind::None);
  ASSERT_EQ(run.player().state().weapons.size(), 1u);

  std::vector<SpriteDraw> draws;
  EXPECT_FALSE(run.step({.attackPressed = true}));
  run.player().appendPlayerDraws(draws);
  ASSERT_FALSE(draws.empty());
  EXPECT_TRUE(draws.back().texture.filename().string().starts_with("sprPAttackBag_"));

  constexpr WalkInput down{.movement = {0, 1}};
  bool upstairs = false;
  for (int tick = 0; tick < 60 && !upstairs; ++tick) upstairs = run.step(down);
  ASSERT_TRUE(upstairs);
  EXPECT_FALSE(run.room().briefcaseArt);
  EXPECT_TRUE(run.player().inventory().briefcase);
  EXPECT_FALSE(run.player().state().briefcase);
  EXPECT_TRUE(run.player().state().train);
  draws.clear();
  run.player().appendPlayerDraws(draws);
  ASSERT_FALSE(draws.empty());
  EXPECT_TRUE(draws.back().texture.filename().string().starts_with("sprPWalkBag_"));

  EXPECT_FALSE(run.player().stairsOpen());
  run.retry();
  EXPECT_TRUE(run.player().inventory().briefcase);
  ASSERT_TRUE(run.player().state().train);
  EXPECT_EQ(run.player().state().train->ticks, 0);
  EXPECT_EQ(run.player().remainingEnemies(), 0u);
}

TEST_F(MetroTest, SubwayAlarmsOpenOnlyEligibleDoorsAndSpawnAtFullFrame) {
  WalkRun run(rooms / "rmTrainstationEntrance.room.gmx");
  ASSERT_TRUE(run.room().train);
  const auto& train = *run.room().train;
  EXPECT_EQ(train.draw.position, glm::vec2(104, 244));
  ASSERT_EQ(train.doors.size(), 4u);
  EXPECT_EQ(train.doors[0].position, glm::vec2(140, 300));
  EXPECT_EQ(train.doors[1].position, glm::vec2(140, 184));
  EXPECT_EQ(train.doors[2].position, glm::vec2(140, 92));
  EXPECT_EQ(train.doors[3].position, glm::vec2(140, 392));
  EXPECT_FALSE(train.doors[0].opens);
  EXPECT_TRUE(train.doors[1].opens);
  EXPECT_FALSE(train.doors[2].opens);
  EXPECT_TRUE(train.doors[3].opens);
  EXPECT_FALSE(run.player().state().train);
  const auto trainDraws = [&] {
    std::vector<SpriteDraw> draws;
    run.player().appendRoomDraws(draws, false);
    std::erase_if(draws, [](const SpriteDraw& draw) {
      return !draw.texture.filename().string().starts_with("sprSubway");
    });
    return draws;
  };
  EXPECT_TRUE(trainDraws().empty()) << "The train and doors start hidden before the briefcase return";

  run.startTrainTrial();
  run.setInvulnerable(true);
  ASSERT_TRUE(run.player().state().train);
  const auto& subway = *run.player().state().train;
  const auto& room = run.room();
  EXPECT_FALSE(room.geometry(run.player().state()).navigation.freeCell(7, 11));
  auto draws = trainDraws();
  ASSERT_EQ(draws.size(), 5u);
  EXPECT_EQ(draws.front().texture.filename(), "sprSubwayTrain_0.png");
  EXPECT_EQ(draws.back().texture.filename(), "sprSubwayDoor_0.png");

  for (int step = 0; step < 39; ++step) EXPECT_FALSE(run.step({}));
  EXPECT_FALSE(subway.controlsLocked());
  const auto position = run.player().position();
  const WalkInput moveAndStrike{.movement = {1, 0}, .attackPressed = true};
  EXPECT_FALSE(run.step(moveAndStrike));
  EXPECT_TRUE(subway.controlsLocked());
  EXPECT_EQ(run.player().position(), position);
  EXPECT_FALSE(run.player().attacking());

  for (int tick = 41; tick <= 100; ++tick) EXPECT_FALSE(run.step({}));
  EXPECT_EQ(subway.ticks, 100);
  EXPECT_NEAR(run.player().camera().center.x, 217.6F, 1.0F);
  EXPECT_NEAR(run.player().camera().center.y, 246.4F, 1.0F);
  EXPECT_EQ(subway.doorFrame(), 0u);
  EXPECT_EQ(run.player().remainingEnemies(), 0u);
  for (int tick = 101; tick <= 124; ++tick) EXPECT_FALSE(run.step({}));
  EXPECT_EQ(subway.doorFrame(), 12u);
  EXPECT_EQ(run.player().remainingEnemies(), 0u);
  EXPECT_FALSE(run.step(moveAndStrike));
  EXPECT_EQ(subway.ticks, 125);
  EXPECT_EQ(run.player().position(), position);
  EXPECT_FALSE(run.player().attacking());
  EXPECT_EQ(run.player().remainingEnemies(), 2u);
  ASSERT_EQ(run.player().state().enemies.size(), room.enemies.size() + 2);
  const auto& wave = run.player().state().enemies;
  EXPECT_EQ(wave[room.enemies.size()].kind, EnemyKind::Mobile);
  EXPECT_EQ(wave[room.enemies.size()].spawn, glm::vec2(120, 184));
  EXPECT_EQ(wave.back().kind, EnemyKind::Mobile);
  EXPECT_EQ(wave.back().spawn, glm::vec2(120, 392));
  EXPECT_FALSE(subway.solid);
  EXPECT_TRUE(room.geometry(run.player().state()).navigation.freeCell(7, 11));

  draws = trainDraws();
  ASSERT_EQ(draws.size(), 5u);
  EXPECT_EQ(draws[1].texture.filename(), "sprSubwayDoor_0.png");
  EXPECT_EQ(draws[2].texture.filename(), "sprSubwayDoor_12.png");
  EXPECT_EQ(draws[3].texture.filename(), "sprSubwayDoor_0.png");
  EXPECT_EQ(draws[4].texture.filename(), "sprSubwayDoor_12.png");

  for (int tick = 126; tick < 140; ++tick) EXPECT_FALSE(run.step({}));
  EXPECT_TRUE(subway.controlsLocked());
  EXPECT_FALSE(run.step(moveAndStrike));
  EXPECT_FALSE(subway.controlsLocked());
  EXPECT_GT(run.player().position().x, position.x);
  EXPECT_TRUE(run.player().attacking());
  for (int tick = 141; tick <= 224; ++tick) EXPECT_FALSE(run.step({}));
  EXPECT_TRUE(subway.solid) << "The train must become solid once both enemies are outside";
  EXPECT_FALSE(room.geometry(run.player().state()).navigation.freeCell(7, 11));
  EXPECT_GT(wave[room.enemies.size()].position.x, train.bounds.right);
  EXPECT_GT(wave.back().position.x, train.bounds.right);
  EXPECT_FALSE(subway.doorsClosing());
  EXPECT_EQ(subway.doorFrame(), 12u);
  EXPECT_FALSE(run.step({}));
  EXPECT_TRUE(subway.doorsClosing());
  EXPECT_EQ(subway.doorFrame(), 11u);
  for (int tick = 226; tick <= 260; ++tick) EXPECT_FALSE(run.step({}));
  EXPECT_EQ(subway.doorFrame(), 0u);
  EXPECT_EQ(wave.size(), room.enemies.size() + 2);
  EXPECT_FALSE(subway.cleared);

  run.retry();
  ASSERT_TRUE(run.player().state().train);
  EXPECT_EQ(run.player().state().train->ticks, 0);
  EXPECT_EQ(run.player().remainingEnemies(), 0u);
  for (int tick = 0; tick < 125; ++tick) EXPECT_FALSE(run.step({}));
  EXPECT_EQ(run.player().state().enemies.size(), room.enemies.size() + 2);
}

TEST_F(MetroTest, SubwayWaveBlocksBoardingUntilEveryFighterIsDead) {
  WalkRun run(rooms / "rmTrainstationEntrance.room.gmx");
  run.startTrainTrial();
  run.setInvulnerable(true);
  for (int tick = 0; tick < 125; ++tick) EXPECT_FALSE(run.step({}));
  auto state = run.player().state();
  const auto& room = run.room();
  ASSERT_TRUE(state.train);
  ASSERT_EQ(state.enemies.size(), room.enemies.size() + 2);
  auto& survivor = state.enemies.back();
  survivor.knockedOut = true;
  survivor.speed = 0;
  survivor.recovery = 1000;
  state.enemies[room.enemies.size()].corpse = EnemySprite::BackBlunt;
  run.setTrial(WalkSession(room, room.spawn, std::move(state), {.briefcase = true}));

  constexpr WalkInput intoCar{.movement = {0, 1}};
  for (int tick = 125; tick < 248; ++tick) EXPECT_FALSE(run.step(intoCar));
  EXPECT_FALSE(run.player().state().train->cleared);
  EXPECT_EQ(run.player().remainingEnemies(), 1u);
  EXPECT_FALSE(run.player().carReady());
  EXPECT_EQ(run.player().car().phase, CarPhase::Parked);
  EXPECT_EQ(run.player().car().frame(), 0u);

  auto resolved = run.player().state();
  resolved.enemies.back().knockedOut = false;
  resolved.enemies.back().corpse = EnemySprite::BackBashed;
  const auto doorContact = run.player().position();
  run.setTrial(WalkSession(room, doorContact, std::move(resolved), {.briefcase = true}));
  EXPECT_FALSE(run.step(intoCar));
  ASSERT_TRUE(run.player().state().train->cleared);
  EXPECT_TRUE(run.player().carReady());
  EXPECT_FALSE(run.player().stairsOpen()) << "The train remains visible after the wave";
  EXPECT_EQ(run.player().car().phase, CarPhase::Boarding);
}

TEST_F(MetroTest, TrainStaysOpenAroundAKnockedOutFighter) {
  const auto room = loadWalkRoom(rooms / "rmTrainstationEntrance.room.gmx");
  ASSERT_TRUE(room.train);
  const auto& bounds = room.train->bounds;
  const auto fightAtDoor = [&](glm::vec2 door) {
    const auto position = door + glm::vec2(22, 0);
    auto state = movementSession(room, position).state();
    WalkSession player(room, position, std::move(state), {.briefcase = true}, 180);
    player.setInvulnerable(true);
    player.startTrain();
    for (int tick = 0; tick < 400; ++tick) {
      player.step({.look = player.position() + glm::vec2(-60, 0) - player.camera().center, .attackHeld = true});
    }
    return player;
  };
  for (const auto& door : room.train->doors) {
    if (!door.opens) continue;
    SCOPED_TRACE(door.position.y);
    auto player = fightAtDoor(door.position);
    for (int tick = 0; tick < 900; ++tick) {
      player.step({});
      const auto& state = player.state();
      const bool sealed = state.train->solid && std::ranges::any_of(state.enemies, [&](const EnemyState& enemy) {
        return enemy.active && !enemy.corpse && enemy.position.x > bounds.left && enemy.position.x < bounds.right &&
               enemy.position.y > bounds.top && enemy.position.y < bounds.bottom;
      });
      ASSERT_FALSE(sealed) << "The train closed on a living fighter at step " << tick;
    }
  }
}

TEST_F(MetroTest, KnockedOutEnemiesStandUpWhereTheyFell) {
  for (const auto* name : {"rmTrainstationEntrance.room.gmx", "rmTrainstationDownstairs.room.gmx"}) {
    const auto room = loadWalkRoom(rooms / name);
    int knockouts = 0;
    for (int y = 1; y < room.navigation.rows(); y += 2) {
      for (int x = 1; x < room.navigation.columns(); x += 2) {
        for (const float angle : {0.0F, 90.0F, 180.0F, 270.0F}) {
          const glm::vec2 direction{std::cos(angle * 0.01745329252F), -std::sin(angle * 0.01745329252F)};
          const auto position = room.navigation.center(x, y);
          const auto target = position + direction * 18.0F;
          if (!room.navigation.segmentClear(position, target)) continue;
          auto state = movementSession(room, position).state();
          auto& enemy = state.enemies.front();
          enemy = spawnEnemy({EnemyKind::Stationary, target, angle}, state.random);
          enemy.spawn = {320, 260};
          enemy.checkDelay = 600;
          WalkSession player(room, position, std::move(state), {}, angle);
          player.setInvulnerable(true);
          player.step({.look = direction * 60.0F, .attackPressed = true});
          const auto& victim = player.state().enemies.front();
          if (!victim.knockedOut) continue;
          ++knockouts;
          SCOPED_TRACE(testing::Message() << name << " cell " << x << ", " << y << " angle " << angle);
          auto previous = victim.position;
          for (int tick = 0; tick < 400 && victim.knockedOut; ++tick) {
            player.step({});
            ASSERT_LE(glm::distance(previous, victim.position), 46.0F) << "The enemy returned to its post";
            previous = victim.position;
          }
          ASSERT_FALSE(victim.knockedOut);
          const auto shape = collisionShape(room.enemyAssets.art(victim.sprite()).mask, victim.position,
                                            victim.direction, {1, victim.scaleY});
          EXPECT_TRUE(std::ranges::none_of(room.obstacles, [&](const auto& box) { return openhotline::overlaps(shape, box); }))
              << "The enemy stood up inside a wall";
        }
      }
    }
    EXPECT_GT(knockouts, 50);
  }
}

TEST_F(MetroTest, CarDepartureOpensAndBoardsOnContactThenFadesToTheAlley) {
  WalkRun run(rooms / "rmTrainstationEntrance.room.gmx");
  run.startCarTrial();
  ASSERT_TRUE(run.player().carReady());
  const auto& car = run.player().car();
  const auto approach = run.player().position();
  for (int tick = 0; tick < 10; ++tick) EXPECT_FALSE(run.step({}));
  EXPECT_EQ(car.frame(), 2u);
  EXPECT_EQ(car.phase, CarPhase::Parked);
  EXPECT_EQ(run.player().position(), approach);

  const auto carDraws = [&] {
    std::vector<SpriteDraw> draws;
    run.player().appendRoomDraws(draws, false);
    std::erase_if(draws, [](const SpriteDraw& draw) {
      const auto texture = draw.texture.filename().string();
      return !texture.starts_with("sprPlayerCar_") && !texture.starts_with("sprCarThrashedBottom_");
    });
    return draws;
  };
  const auto parked = carDraws();
  ASSERT_EQ(parked.size(), 2u);
  EXPECT_EQ(parked[0].texture.filename(), "sprCarThrashedBottom_0.png");
  EXPECT_EQ(parked[0].depth, 3);
  EXPECT_EQ(parked[1].texture.filename(), "sprPlayerCar_2.png");
  EXPECT_EQ(parked[1].depth, -3);

  constexpr WalkInput intoCar{.movement = {0, 1}};
  for (int tick = 0; tick < 20 && car.phase == CarPhase::Parked; ++tick) EXPECT_FALSE(run.step(intoCar));
  ASSERT_EQ(car.phase, CarPhase::Boarding);
  EXPECT_EQ(run.fade(), 0);
  const auto contact = run.player().position();

  std::array<bool, 13> frames{};
  const WalkInput otherControls{.movement = {-1, -1}, .attackHeld = true, .secondaryPressed = true};
  for (int tick = 0; tick < 90 && car.phase == CarPhase::Boarding; ++tick) {
    EXPECT_FALSE(run.step(otherControls));
    EXPECT_EQ(run.player().position().x, contact.x);
    EXPECT_FALSE(run.player().attacking());
    ASSERT_LT(car.frame(), frames.size());
    frames[car.frame()] = true;
  }
  ASSERT_EQ(car.phase, CarPhase::Departing);
  EXPECT_TRUE(frames[3]);
  EXPECT_TRUE(frames[12]);
  EXPECT_GT(run.player().position().y, contact.y);
  EXPECT_TRUE(run.player().inventory().briefcase);
  EXPECT_EQ(run.fade(), 0);

  const auto headlights = carDraws();
  ASSERT_EQ(headlights.size(), 2u);
  EXPECT_EQ(headlights.back().texture.filename(), "sprPlayerCar_12.png");
  std::vector<SpriteDraw> playerDraws;
  run.player().appendPlayerDraws(playerDraws);
  EXPECT_TRUE(playerDraws.empty()) << "The seated player should move with the car";

  EXPECT_FALSE(run.step({}));
  EXPECT_GT(run.fade(), 0);
  const auto rolling = carDraws();
  ASSERT_EQ(rolling.size(), 2u);
  EXPECT_GT(rolling.back().position.x, headlights.back().position.x);
  EXPECT_EQ(rolling.front().position, rolling.back().position);
  for (int tick = 1; tick < 17; ++tick) EXPECT_FALSE(run.step({}));
  ASSERT_TRUE(run.step({}));
  EXPECT_EQ(run.room().title, "The Metro — Alley");
  EXPECT_EQ(run.fade(), 1);
  EXPECT_EQ(run.player().position(), glm::vec2(152, 16));
  EXPECT_TRUE(run.player().inventory().briefcase);
  EXPECT_EQ(run.player().car().phase, CarPhase::Parked);
  EXPECT_FALSE(run.player().state().train);
  for (int tick = 0; tick < 36; ++tick) EXPECT_FALSE(run.step({}));
  EXPECT_EQ(run.fade(), 0);
  EXPECT_FALSE(run.player().carReady()) << "The alley car belongs to the later encounter";
}

TEST_F(MetroTest, DumpsterRequiresAimedContactWithTheBagAndOpensOnce) {
  WalkRun run(rooms / "rmAlley.room.gmx");
  ASSERT_TRUE(run.room().dumpster);
  const WalkInput attack{.attackPressed = true};
  run.step(attack);
  EXPECT_FALSE(run.player().state().alley);
  run.startAlleyTrial();
  const auto approach = run.player().position();
  EXPECT_FALSE(overlaps(run.room(), approach));

  WalkSession empty(run.room(), approach, std::nullopt, {}, 90);
  empty.step(attack);
  EXPECT_FALSE(empty.state().alley);
  run.step({.look = glm::vec2(0, 50), .attackPressed = true});
  EXPECT_FALSE(run.player().state().alley);
  EXPECT_TRUE(run.player().inventory().briefcase);
  run.step({.look = glm::vec2(0, -50), .attackPressed = true});
  ASSERT_TRUE(run.player().depositingBriefcase());
  EXPECT_TRUE(run.player().inventory().unarmed());
  ASSERT_EQ(run.player().remainingEnemies(), 1u);
  EXPECT_EQ(run.player().state().enemies.front().position, glm::vec2(52, 304));
  EXPECT_EQ(run.player().state().enemies.front().sprite(), EnemySprite::HoboBat);

  std::vector<SpriteDraw> draws;
  run.player().appendPlayerDraws(draws);
  ASSERT_FALSE(draws.empty());
  EXPECT_EQ(draws.back().texture.filename(), "sprPLeaveBag_1.png");
  for (int tick = 1; tick <= 15; ++tick) {
    const auto input = tick <= 10 ? WalkInput{.movement = {-1, 0}, .attackHeld = true} : WalkInput{};
    run.step(input);
    EXPECT_EQ(run.player().position(), approach);
    EXPECT_EQ(run.player().state().alley->lidFrame(), static_cast<std::size_t>(tick / 5));
    EXPECT_EQ(run.player().depositingBriefcase(), tick < 10);
  }
  draws.clear();
  run.player().appendRoomDraws(draws, false);
  EXPECT_EQ(std::ranges::count_if(draws, [](const SpriteDraw& draw) {
    return draw.texture.filename() == "sprDumpster_3.png";
  }), 2);
  draws.clear();
  run.player().appendPlayerDraws(draws);
  ASSERT_FALSE(draws.empty());
  EXPECT_EQ(draws.back().texture.filename(), "sprPWalkUnarmed_0.png");
  EXPECT_EQ(run.player().state().enemies.size(), 1u);

  WalkSession walker(run.room(), approach, std::nullopt, {.briefcase = true}, 90);
  walk(walker, {0, -1}, 60);
  EXPECT_GE(walker.position().y + run.room().playerMask.top, run.room().dumpster->bounds.bottom);
}

TEST_F(MetroTest, WalkFromAlleyEntranceToDumpsterAndRetryTheActualAmbush) {
  WalkRun run(rooms / "rmAlley.room.gmx");
  walkTo(run, {0, 1}, 205);
  walkTo(run, {-1, 0}, 52);
  walkTo(run, {0, 1}, 391);
  walkTo(run, {1, 0}, 420);
  walkTo(run, {0, -1}, 288);
  EXPECT_LT(glm::distance(run.player().position(), glm::vec2(423, 287)), 15);
  run.step({.attackPressed = true});
  ASSERT_TRUE(run.player().depositingBriefcase()) << run.player().position().x << ' ' << run.player().position().y;
  const auto checkpoint = run.player().position();
  for (int tick = 0; tick < 10; ++tick) run.step({});
  walkTo(run, {0, 1}, 388);
  walkTo(run, {-1, 0}, 54);
  for (int tick = 0; tick < 150 && !run.player().dead(); ++tick) run.step({});
  ASSERT_TRUE(run.player().dead());
  EXPECT_GT(run.player().state().enemies.front().position.y, 320) << "The hobo must leave his spawn and reach the player";

  for (int repeat = 0; repeat < 2; ++repeat) {
    run.retry();
    EXPECT_EQ(run.player().position(), checkpoint);
    EXPECT_FALSE(run.player().dead());
    EXPECT_FALSE(run.player().inventory().briefcase);
    ASSERT_EQ(run.player().state().enemies.size(), 1u);
    EXPECT_EQ(run.player().state().enemies.front().position, glm::vec2(52, 304));
    EXPECT_EQ(run.player().state().enemies.front().weapon, WeaponKind::Bat);
    EXPECT_TRUE(run.player().state().weapons.empty());
  }
}

TEST_F(MetroTest, HoboDropsOnlyOneBatAndFistsNeedMultipleExecutionClicks) {
  WalkRun run(rooms / "rmAlley.room.gmx");
  run.startAlleyTrial();
  run.step({.attackPressed = true});
  for (int tick = 0; tick < 10; ++tick) run.step({});
  ASSERT_EQ(run.player().state().enemies.size(), 1u);
  const auto& room = run.room();
  const auto& state = run.player().state();
  const auto approach = state.enemies.front().position + glm::vec2(0, 21);
  const WalkInput attack{.attackPressed = true};
  WalkSession withKnife(room, approach, state, {.weapon = WeaponKind::Knife}, 90);
  withKnife.step(attack);
  EXPECT_FALSE(withKnife.state().enemies.front().knockedOut);
  EXPECT_TRUE(withKnife.state().weapons.empty());

  WalkSession withBat(room, approach, state, {.weapon = WeaponKind::Bat}, 90);
  withBat.step(attack);
  EXPECT_TRUE(withBat.state().enemies.front().knockedOut);
  EXPECT_FALSE(withBat.alleyCleared());

  WalkSession player(room, approach, state, {}, 90);
  player.step(attack);
  ASSERT_TRUE(player.state().enemies.front().knockedOut);
  EXPECT_FALSE(player.alleyCleared());
  ASSERT_EQ(player.state().weapons.size(), 1u);
  EXPECT_EQ(player.state().weapons.front().kind, WeaponKind::Bat);
  EXPECT_EQ(player.state().weapons.front().ammo, 0);
  player.step({.executePressed = true});
  ASSERT_TRUE(player.executing());
  player.step(attack);
  ASSERT_TRUE(player.executing());
  for (int tick = 0; tick < 60 && player.executing(); ++tick) player.step(attack);
  EXPECT_FALSE(player.executing());
  EXPECT_TRUE(player.alleyCleared());
  EXPECT_TRUE(player.carReady());
  EXPECT_EQ(player.state().enemies.front().sprite(), EnemySprite::HoboBashed);
  EXPECT_EQ(player.score().summary(0).kills.points, 200);
  EXPECT_EQ(player.state().weapons.size(), 1u);
}

TEST_F(MetroTest, HoboRecoversAndCanFinishWithHisOwnBat) {
  WalkRun run(rooms / "rmAlley.room.gmx");
  run.startAlleyTrial();
  run.step({.attackHeld = true});
  for (int tick = 0; tick < 10; ++tick) run.step({});
  ASSERT_EQ(run.player().state().enemies.size(), 1u);
  const auto& room = run.room();
  const auto& state = run.player().state();
  const auto approach = state.enemies.front().position + glm::vec2(0, 21);
  WalkSession player(room, approach, state, {}, 90);
  player.step({.attackPressed = true});
  ASSERT_TRUE(player.state().enemies.front().knockedOut);
  auto knockedOut = player.state();

  for (int tick = 0; tick < 300 && player.state().enemies.front().weapon == WeaponKind::None; ++tick) {
    player.step({});
  }
  EXPECT_FALSE(player.state().enemies.front().knockedOut);
  EXPECT_EQ(player.state().enemies.front().kind, EnemyKind::Hobo);
  EXPECT_EQ(player.state().enemies.front().weapon, WeaponKind::Bat);
  EXPECT_TRUE(player.state().weapons.empty());

  WalkSession withBat(room, approach, std::move(knockedOut), {}, 90);
  for (int tick = 0; tick < 24; ++tick) withBat.step({});
  ASSERT_EQ(withBat.state().weapons.size(), 1u);
  withBat.step({.secondaryReleased = true});
  ASSERT_EQ(withBat.inventory().weapon, WeaponKind::Bat);
  walk(withBat, {0, -1}, 12);
  withBat.step({.executePressed = true});
  ASSERT_TRUE(withBat.executing());
  withBat.step({.attackPressed = true});
  for (int tick = 0; tick < 20 && withBat.executing(); ++tick) withBat.step({});
  EXPECT_TRUE(withBat.alleyCleared());
  EXPECT_EQ(withBat.state().enemies.front().sprite(), EnemySprite::HoboGround);
  EXPECT_EQ(withBat.state().enemies.front().frame, 3);
  EXPECT_EQ(withBat.score().summary(0).kills.points, 600);
  EXPECT_EQ(withBat.score().summary(0).flexibility, 500);
  EXPECT_EQ(withBat.inventory().weapon, WeaponKind::Bat);
  EXPECT_TRUE(withBat.state().weapons.empty());
}

TEST_F(MetroTest, AlleyExitAllowsEntryAndBlocksReturnUntilExecution) {
  WalkRun run(rooms / "rmAlley.room.gmx");
  const auto& room = run.room();
  ASSERT_EQ(room.alleyExitBarriers.size(), 3u);
  WalkSession arriving(room, room.spawn, std::nullopt, room.spawnInventory);
  walk(arriving, {0, 1}, 26);
  ASSERT_GT(arriving.position().y, 80);
  walk(arriving, {0, -1}, 62);
  EXPECT_NEAR(arriving.position().y + room.playerMask.top, 52, 0.01);
  EXPECT_FALSE(arriving.carReady());
  EXPECT_EQ(arriving.car().frame(), 0u);

  run.startAlleyTrial();
  run.step({.attackPressed = true});
  for (int tick = 0; tick < 15; ++tick) run.step({});
  auto state = run.player().state();
  ASSERT_EQ(state.enemies.size(), 1u);
  state.enemies.front().knockedOut = true;
  state.enemies.front().recovery = 500;
  WalkSession before(room, {152, 72}, std::move(state));
  walk(before, {0, -1}, 60);
  EXPECT_FALSE(before.carReady());
  EXPECT_EQ(before.car().phase, CarPhase::Parked);
  EXPECT_NEAR(before.position().y + room.playerMask.top, 52, 0.01);
}

TEST_F(MetroTest, AlleyDepartureBoardsNorthRollsLeftAndShowsFrozenResults) {
  WalkRun run(rooms / "rmAlley.room.gmx");
  run.startAlleyDepartureTrial();
  ASSERT_TRUE(run.player().carReady());
  const auto& car = run.player().car();
  EXPECT_GT(run.player().position().y, 52);
  constexpr WalkInput north{.movement = {0, -1}};
  for (int tick = 0; tick < 32 && car.phase == CarPhase::Parked; ++tick) EXPECT_FALSE(run.step(north));
  ASSERT_EQ(car.phase, CarPhase::Boarding);
  EXPECT_GT(run.player().position().y, 0);
  EXPECT_EQ(run.player().facing(), 90);
  EXPECT_EQ(run.fade(), 0);

  constexpr WalkInput ignored{.movement = {1, 1}, .attackHeld = true};
  for (int tick = 0; tick < 90 && car.phase == CarPhase::Boarding; ++tick) {
    EXPECT_FALSE(run.step(ignored));
    EXPECT_EQ(run.player().position().x, 152);
    EXPECT_FALSE(run.player().attacking());
  }
  ASSERT_EQ(car.phase, CarPhase::Departing);
  EXPECT_EQ(car.frame(), 12u);
  EXPECT_EQ(run.player().position().y, -28);
  const auto framePosition = [&] {
    std::vector<SpriteDraw> draws;
    run.player().appendRoomDraws(draws, false);
    const auto frame = std::ranges::find_if(draws, [](const SpriteDraw& draw) {
      return draw.texture.filename() == "sprPlayerCar_12.png";
    });
    EXPECT_NE(frame, draws.end());
    return frame == draws.end() ? glm::vec2(0) : frame->position;
  };
  const auto parked = framePosition();
  for (int tick = 0; tick < 17; ++tick) EXPECT_FALSE(run.step(ignored));
  EXPECT_LT(framePosition().x, parked.x);
  EXPECT_EQ(framePosition().y, parked.y);
  EXPECT_FALSE(run.results());
  ASSERT_TRUE(run.step(ignored));

  ASSERT_TRUE(run.results());
  EXPECT_EQ(run.fade(), 1);
  const auto& summary = run.results()->summary;
  EXPECT_EQ(summary.kills.defeated, 1);
  EXPECT_EQ(summary.kills.points, 600);
  EXPECT_EQ(summary.total(), summary.kills.points + (18'000 - summary.elapsedSteps) / 2);
  const auto steps = summary.elapsedSteps;
  EXPECT_GT(steps, 18);
  const auto scene = run.results()->scene();
  EXPECT_EQ(scene.camera.width, 480);
  EXPECT_EQ(scene.camera.height, 270);
  EXPECT_TRUE(std::ranges::any_of(scene.draws, [](const SpriteDraw& draw) {
    return draw.texture.filename() == "fntPointShow.png";
  }));
  for (int tick = 0; tick < 60; ++tick) EXPECT_FALSE(run.step(ignored));
  EXPECT_EQ(run.fade(), 0);
  EXPECT_EQ(summary.elapsedSteps, steps);
  EXPECT_EQ(car.departureSteps, 18);
  run.retry();
  EXPECT_FALSE(run.results());
  EXPECT_TRUE(run.player().carReady());
  EXPECT_EQ(car.phase, CarPhase::Parked);
  EXPECT_GT(run.player().position().y, 52);
}

TEST_F(MetroTest, ResultsCountStationKillsAndTheActualAlleyExecutionOnce) {
  WalkRun run(rooms / "rmTrainstationEntrance.room.gmx");
  run.startCarTrial();
  auto station = run.player().state();
  MissionScore score;
  score.pickUp(WeaponKind::Club);
  int stationKills = 0;
  for (auto& enemy : station.enemies) {
    if (!enemy.active) continue;
    finishEnemy(enemy, {.weapon = WeaponKind::Bat}, station, score);
    ++stationKills;
  }
  ASSERT_GT(stationKills, 0);
  run.setTrial(WalkSession(run.room(), run.player().position(), std::move(station),
                           {.briefcase = true}, 270, std::move(score)));
  for (int tick = 0; tick < 150 && !run.room().dumpster; ++tick) run.step({.movement = {0, 1}});
  ASSERT_TRUE(run.room().dumpster);

  walkTo(run, {0, 1}, 205);
  walkTo(run, {-1, 0}, 52);
  walkTo(run, {0, 1}, 391);
  walkTo(run, {1, 0}, 420);
  walkTo(run, {0, -1}, 288);
  run.step({.attackPressed = true});
  for (int tick = 0; tick < 15; ++tick) run.step({});
  run.retry();
  ASSERT_EQ(run.player().state().enemies.size(), 1u);
  ASSERT_FALSE(run.player().carReady());
  EXPECT_EQ(run.player().score().summary(0).kills.defeated, stationKills);
  EXPECT_GT(run.player().score().summary(0).combos, 0);
  const auto& room = run.room();
  WalkSession fight(room, {52, 325}, run.player().state(), {}, 90, run.player().score());
  fight.step({.attackPressed = true});
  fight.step({.executePressed = true});
  ASSERT_TRUE(fight.executing());
  for (int tick = 0; tick < 65 && fight.executing(); ++tick) fight.step({.attackPressed = true});
  ASSERT_TRUE(fight.carReady());
  run.setTrial(std::move(fight));

  int previousTotal = 0;
  for (int repeat = 0; repeat < 2; ++repeat) {
    for (int tick = 0; tick < 60 && run.player().position().y > 214; ++tick) {
      run.step({.movement = {0, -1}});
    }
    for (int tick = 0; tick < 55 && run.player().position().x < 145; ++tick) {
      run.step({.movement = {1, 0}});
    }
    for (int tick = 0; tick < 165 && !run.results(); ++tick) run.step({.movement = {0, -1}});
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

TEST_F(MetroTest, ArmedMeleeScoresAlertedEnemiesBeforeReplacingTheVictim) {
  const auto room = loadWalkRoom(rooms / "rmTrainstationEntrance.room.gmx");
  const auto trial = makeCombatTrial(room, CombatTrial::Strike, WeaponKind::Bat);
  auto state = trial.state();
  state.enemies.front().mode = EnemyMode::Charge;
  auto& witness = state.enemies.back();
  witness.active = true;
  witness.mode = EnemyMode::Navigate;
  witness.kind = EnemyKind::Unarmed;
  witness.weapon = WeaponKind::None;
  WalkSession player(room, trial.position(), std::move(state), trial.inventory());
  player.step({.attackPressed = true});
  const auto summary = player.score().summary(0);
  EXPECT_EQ(summary.kills.defeated, 1);
  EXPECT_EQ(summary.kills.points, 200);
  EXPECT_EQ(summary.boldness, 200);
}

TEST(ResultsTest, MetroParAndStrictGradeBoundaries) {
  EXPECT_EQ(MissionResults::parScore, 13'000);
  const auto grade = [](int score) {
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

TEST(ResultsTest, KnockoutExtendsAnExistingChainAndUnarmedKillsReplaceBoldness) {
  MissionScore score;
  score.record(CombatAward::MeleeKillArmedEnemy, {0, 0}, 2);
  for (int tick = 0; tick < 110; ++tick) score.advanceCombo();
  score.record(CombatAward::PunchKnockout, {2, 0}, 1);
  for (int tick = 0; tick < 40; ++tick) score.advanceCombo();
  score.record(CombatAward::MeleeKillUnarmedEnemy, {4, 0}, 1);
  for (int tick = 0; tick < 120; ++tick) score.advanceCombo();
  EXPECT_EQ(score.summary(18'001).combos, 0);
  score.advanceCombo();
  const auto results = score.summary(18'001);
  EXPECT_EQ(results.kills.defeated, 2);
  EXPECT_EQ(results.kills.points, 300);
  EXPECT_EQ(results.boldness, 100);
  EXPECT_EQ(results.combos, 1'100);
  EXPECT_EQ(results.mobility, 8);
  EXPECT_EQ(results.timeBonus(), 0);
  score.advanceCombo();
  EXPECT_EQ(score.summary(18'001).combos, 1'100);
}

TEST_F(MetroTest, ScorePreviewShowsKnownGmxBonusesWithoutChangingTheRun) {
  WalkRun run(rooms / "rmTrainstationEntrance.room.gmx");
  run.startScoreTrial();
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

TEST_F(MetroTest, RecordingPreviewReproducesTheScoreAndDetailsFromTheReference) {
  const auto scanlines = loadGmxScanlines(rooms);
  EXPECT_EQ(scanlines.gui.width, 480);
  EXPECT_EQ(scanlines.gui.height, 270);
  EXPECT_EQ(scanlines.tile.source.width, 32);
  EXPECT_EQ(scanlines.tile.source.height, 32);
  EXPECT_EQ(scanlines.tile.texture.filename(), "sprScanlines_0.png");

  WalkRun run(rooms / "rmTrainstationEntrance.room.gmx");
  run.startRecordingTrial();
  ASSERT_TRUE(run.results());
  const auto& results = *run.results();
  EXPECT_TRUE(results.preview());
  EXPECT_EQ(run.fade(), 1);
  EXPECT_EQ(results.summary.categories(), (std::array{3400, 3180, 4300, 6655, 1500, 4382, 0}));
  EXPECT_EQ(results.summary.total(), 23'417);
  EXPECT_EQ(results.summary.grade(), "B+");
  EXPECT_EQ(results.summary.playStyle(), "COMBO TRAINEE");
  EXPECT_EQ(results.pointsToNextWeapon(), 76'583);
  for (int tick = 0; tick < 900 && !results.canContinue(); ++tick) run.step({});
  ASSERT_TRUE(results.canContinue());
  const auto scoreScene = results.scene();
  EXPECT_TRUE(scoreScene.vignette);
  for (const auto name : {"sprHouse_", "sprPalmTrees_", "fntDate.png"}) {
    EXPECT_TRUE(std::ranges::any_of(scoreScene.draws, [&](const SpriteDraw& draw) {
      return draw.texture.filename().string().starts_with(name);
    }));
  }
  run.step({.attackPressed = true});
  for (int tick = 0; tick < 36; ++tick) run.step({});
  EXPECT_EQ(results.page(), ResultsPage::Details);
  EXPECT_EQ(run.progress().totalScore, 0);
}

TEST(ResultsTest, CountsRowsBeforeTheTotalAndAllowsHeldFastForward) {
  MissionResults summary{.kills = {1, 450}, .elapsedSteps = 18'000, .boldness = 351, .special = 23};
  EXPECT_FALSE(ResultsScreen(summary).step(false, true)) << "An early click must not open details";
  ResultsScreen results(summary);
  EXPECT_EQ(results.shownScores()[0], 0);
  for (int tick = 0; tick < 45; ++tick) results.step(false, false);
  EXPECT_EQ(results.shownScores()[0], 0);
  results.step(false, false);
  EXPECT_EQ(results.shownScores()[0], 100);
  for (int tick = 0; tick < 3; ++tick) results.step(false, false);
  EXPECT_EQ(results.shownScores()[0], 310);
  EXPECT_EQ(results.shownScores()[1], 0);

  for (int tick = 0; tick < 160 && !results.canContinue(); ++tick) EXPECT_FALSE(results.step(true, false));
  ASSERT_TRUE(results.canContinue());
  EXPECT_EQ(results.shownScores(), summary.categories());
  EXPECT_EQ(results.page(), ResultsPage::Score);
  EXPECT_TRUE(results.step(false, true));
  results.nextPage();
  EXPECT_EQ(results.page(), ResultsPage::Details);
  EXPECT_FALSE(results.step(false, true)) << "The grade must arrive before continuing";
}

TEST(ResultsTest, UnlocksUseGradeAndStrictCareerThresholds) {
  const auto result = [](int score) { return MissionResults{.kills = {1, score}, .elapsedSteps = 18'000}; };
  EXPECT_FALSE(ResultsScreen(result(13'066)).newMask());
  EXPECT_TRUE(ResultsScreen(result(13'067)).newMask());
  EXPECT_FALSE(ResultsScreen(result(40'000), {.rasmus = true}).newMask());
  EXPECT_EQ(ResultsScreen(result(13'808), {.totalScore = 36'192}).newWeapons(), 0);
  EXPECT_EQ(ResultsScreen(result(13'808), {.totalScore = 36'193}).newWeapons(), 1);
  EXPECT_EQ(ResultsScreen(result(13'808), {.totalScore = 50'000}).newWeapons(), 0);
  EXPECT_EQ(ResultsScreen(result(50'001), {.totalScore = 50'000}).newWeapons(), 2);
  EXPECT_EQ(ResultsScreen(result(13'808), {.totalScore = 95'000, .weapons = 1}).weaponIndex(), 1);
  EXPECT_EQ(ResultsScreen(result(130'000), {.totalScore = 45'000}).newWeapons(), 2);
  EXPECT_FALSE(ResultsScreen(result(13'808), {.totalScore = 805'000, .weapons = 16}).pointsToNextWeapon());
}

TEST_F(MetroTest, UnlockPreviewRevealsMaskBeforeTheWeaponWithoutSavingProgress) {
  const MetroProgress saved{.totalScore = 2'000, .highScore = 2'000, .bestGrade = 2};
  WalkRun run(rooms / "rmTrainstationEntrance.room.gmx", saved);
  run.startScoreTrial(true);
  ASSERT_TRUE(run.results());
  const auto& results = *run.results();
  EXPECT_TRUE(results.preview());
  EXPECT_EQ(results.newWeapons(), 1);
  EXPECT_TRUE(results.newMask());
  EXPECT_EQ(results.progress().highScore, 16'200);
  EXPECT_EQ(results.summary.playStyle(), "GENERIC");
  EXPECT_EQ(results.summary.feats.size(), 4u);

  const auto settle = [&] {
    for (int tick = 0; tick < 300 && (!results.canContinue() || run.fade() > 0); ++tick) {
      run.step({.attackHeld = true});
    }
  };
  const auto advance = [&](ResultsPage destination) {
    run.step({.attackPressed = true});
    for (int tick = 0; tick < 36; ++tick) run.step({});
    EXPECT_EQ(results.page(), destination);
  };
  settle();
  advance(ResultsPage::Details);
  EXPECT_EQ(results.shownFeats(), 0u);
  settle();
  EXPECT_EQ(results.shownFeats(), 4u);
  advance(ResultsPage::Mask);
  settle();
  run.step({.attackPressed = true});
  EXPECT_TRUE(results.rewardRevealed());
  EXPECT_TRUE(results.progress().rasmus);
  EXPECT_FALSE(results.canContinue());
  settle();
  advance(ResultsPage::Weapon);
  settle();
  run.step({.attackPressed = true});
  EXPECT_TRUE(results.rewardRevealed());
  EXPECT_EQ(results.weaponIndex(), 0);
  EXPECT_EQ(results.progress().weapons, 1);
  EXPECT_FALSE(results.canContinue());
  settle();
  advance(ResultsPage::Complete);
  EXPECT_TRUE(results.progress().metroCleared);
  EXPECT_EQ(results.progress().totalScore, 58'808);
  EXPECT_EQ(run.progress(), saved);
  run.retry();
  EXPECT_FALSE(run.results());
  EXPECT_EQ(run.progress(), saved);
}

TEST_F(MetroTest, NormalAlleyCompletionCommitsTheCareerRewardOnce) {
  const MetroProgress before{.totalScore = 49'950};
  WalkRun run(rooms / "rmAlley.room.gmx", before);
  walkTo(run, {0, 1}, 205);
  walkTo(run, {-1, 0}, 52);
  walkTo(run, {0, 1}, 391);
  walkTo(run, {1, 0}, 420);
  walkTo(run, {0, -1}, 288);
  run.step({.attackPressed = true});
  ASSERT_TRUE(run.player().depositingBriefcase());
  for (int tick = 0; tick < 15; ++tick) run.step({});
  walkTo(run, {0, 1}, 388);
  run.setInvulnerable(true);
  walkTo(run, {-1, 0}, 54);

  for (int tick = 0; tick < 140 && !run.player().state().enemies.front().knockedOut; ++tick) {
    const auto& camera = run.player().camera();
    const auto offset = run.player().state().enemies.front().position - camera.center;
    const auto angle = camera.angle * 0.01745329252F;
    const glm::vec2 cursor{offset.x * std::cos(angle) - offset.y * std::sin(angle),
                           offset.x * std::sin(angle) + offset.y * std::cos(angle)};
    run.step({.look = cursor, .attackHeld = true});
  }
  ASSERT_TRUE(run.player().state().enemies.front().knockedOut);
  for (int tick = 0; tick < 30 && !run.player().executing(); ++tick) {
    const auto offset = run.player().state().enemies.front().position - run.player().position();
    run.step({.movement = offset, .executePressed = true});
  }
  ASSERT_TRUE(run.player().executing());
  for (int tick = 0; tick < 65 && run.player().executing(); ++tick) run.step({.attackPressed = true});
  ASSERT_TRUE(run.player().alleyCleared());

  walkTo(run, {0, -1}, 214);
  walkTo(run, {1, 0}, 145);
  for (int tick = 0; tick < 165 && !run.results(); ++tick) run.step({.movement = {0, -1}});
  ASSERT_TRUE(run.results());
  EXPECT_FALSE(run.results()->preview());
  EXPECT_EQ(run.results()->newWeapons(), 1);
  EXPECT_FALSE(run.results()->newMask());
  const auto score = run.results()->summary.total();
  EXPECT_EQ(run.progress(), before);
  for (int tick = 0; tick < 450 && run.results()->page() != ResultsPage::Complete; ++tick) {
    const auto advance = run.results()->canContinue() && run.fade() == 0;
    run.step({.attackHeld = true, .executePressed = advance});
  }
  ASSERT_EQ(run.results()->page(), ResultsPage::Complete);
  const auto complete = run.progress();
  EXPECT_EQ(complete.totalScore, 49'950 + score);
  EXPECT_EQ(complete.highScore, score);
  EXPECT_EQ(complete.weapons, 1);
  EXPECT_TRUE(complete.metroCleared);
  for (int tick = 0; tick < 60; ++tick) run.step({.attackPressed = true});
  run.retry();
  EXPECT_EQ(run.progress(), complete);
  EXPECT_FALSE(run.results());
  EXPECT_FALSE(run.player().state().alley) << "A saved mission must not replay from its last checkpoint";
  EXPECT_EQ(run.player().position(), run.room().spawn);
  EXPECT_TRUE(run.player().inventory().briefcase);
}

TEST_F(MetroTest, ResetOutsideTheFirstRoomKeepsResultsAsAPreview) {
  const auto finish = [](WalkRun& run) {
    run.startAlleyDepartureTrial();
    for (int tick = 0; tick < 400 && !run.results(); ++tick) run.step({.movement = {0, -1}});
  };
  WalkRun alley(rooms / "rmAlley.room.gmx");
  finish(alley);
  ASSERT_TRUE(alley.results());
  EXPECT_TRUE(alley.results()->preview());

  // Skip the station with the car trial, then reset in the alley.
  WalkRun run(rooms / "rmTrainstationEntrance.room.gmx");
  run.startCarTrial();
  for (int tick = 0; tick < 400 && !run.room().dumpster; ++tick) run.step({.movement = {0, 1}});
  ASSERT_TRUE(run.room().dumpster);
  EXPECT_TRUE(run.trial());
  run.resetRoom();
  EXPECT_TRUE(run.trial()) << "A partial mission must not reach the saved profile";

  WalkRun first(rooms / "rmTrainstationEntrance.room.gmx");
  first.startTrainTrial();
  EXPECT_TRUE(first.trial());
  first.resetRoom();
  EXPECT_FALSE(first.trial());
  EXPECT_FALSE(first.player().inventory().briefcase);
  EXPECT_EQ(first.player().remainingEnemies(), first.room().enemies.size());
}

TEST_F(MetroTest, CameraFollowsAndShiftExtendsLookAhead) {
  const auto room = loadWalkRoom(rooms / "rmTrainstationEntrance.room.gmx");
  auto player = movementSession(room, room.spawn);
  for (int i = 0; i < 100; ++i) player.step({{0, 0}, glm::vec2(80, 0)});
  const auto target = player.position() + glm::vec2(24, 0);
  EXPECT_LT(glm::distance(player.camera().center, target), 2.0F)
      << "The camera did not settle near its look-ahead target";
  const auto follow = player.camera().center;
  for (int i = 0; i < 100; ++i) player.step({{0, 0}, glm::vec2(80, 0), true});
  EXPECT_GT(player.camera().center.x, follow.x + 45) << "Shift did not extend the camera look-ahead";
}

}
