#include "TestSupport.hpp"

#include "scene/Angles.hpp"

#include <fmt/format.h>

namespace openhotline::test {
namespace {

TEST_F(MetroTest, IdleEnemiesRequireLineOfSight) {
  const auto room = loadWalkRoom(rooms / "rmTrainstationEntrance.room");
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

TEST_F(MetroTest, EntrancePursuitRoutesAroundWallAndReplans) {
  const auto room = loadWalkRoom(rooms / "rmTrainstationEntrance.room");
  auto chase = makeAiTrial(room, AiTrial::WallChase);
  bool usedPath = false;
  bool reachedHall = false;
  for (i32 tick = 0; tick < 300 && !chase.dead(); ++tick) {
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
  const auto room = loadWalkRoom(rooms / "rmTrainstationEntrance.room");
  auto attack = makeAiTrial(room, AiTrial::MeleeAttack);
  bool attacked = false;
  for (i32 tick = 0; tick < 90 && !attack.dead(); ++tick) {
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
    SCOPED_TRACE(static_cast<i32>(weapon));
    auto trial = makeAiTrial(room, AiTrial::MeleeAttack);
    auto state = trial.state();
    state.enemies.front().weapon = weapon;
    WalkSession variant(room, trial.position(), std::move(state));
    for (i32 tick = 0; tick < 90 && !variant.dead(); ++tick) variant.step({});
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
  const auto room = loadWalkRoom(rooms / "rmTrainstationEntrance.room");
  auto returning = makeAiTrial(room, AiTrial::ReturnToPost);
  bool returned = false;
  for (i32 tick = 0; tick < 330; ++tick) {
    returning.step({});
    const auto& enemy = returning.state().enemies.front();
    if (returning.dead() && enemy.mode == EnemyMode::Standby &&
        glm::distance(enemy.position, enemy.spawn) <= 4) returned = true;
  }
  EXPECT_TRUE(returned) << "Stationary enemy did not return to its post after losing its target";
}

TEST_F(MetroTest, LowerFloorPursuitAndLostTarget) {
  const auto room = loadWalkRoom(rooms / "rmTrainstationDownstairs.room");
  auto chase = makeAiTrial(room, AiTrial::WallChase);
  const auto active = [](const WalkSession& session) -> const EnemyState& {
    const auto it = std::ranges::find_if(session.state().enemies, &EnemyState::active);
    if (it == session.state().enemies.end()) throw RuntimeError("AI trial has no active enemy");
    return *it;
  };
  bool usedPath = false;
  for (i32 tick = 0; tick < 350 && !chase.dead(); ++tick) {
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
  for (i32 tick = 0; tick < 250; ++tick) {
    lost.step({});
    const auto& enemy = active(lost);
    searched |= enemy.mode == EnemyMode::Search;
    returned |= enemy.mode == EnemyMode::Standby && glm::distance(enemy.position, enemy.spawn) <= 4;
  }
  EXPECT_TRUE(searched && returned && !lost.dead())
      << "Enemy did not search and return after a locked door blocked its target";
}

TEST_F(MetroTest, MobileEnemiesPatrolWhileStationaryEnemiesHoldPost) {
  const auto room = loadWalkRoom(rooms / "rmTrainstationDownstairs.room");
  EXPECT_EQ(room.enemies.size(), 7u) << "The lower floor should have six melee enemies and a carrier";
  WalkSession session(room, {620, 470});
  const auto initial = session.state().enemies;
  walk(session, {0, 0}, 24);
  i32 moved = 0;
  for (usize index = 0; index < initial.size(); ++index) {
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

TEST_F(MetroTest, KnockedOutEnemiesStandUpWhereTheyFell) {
  for (const auto* name : {"rmTrainstationEntrance.room", "rmTrainstationDownstairs.room"}) {
    const auto room = loadWalkRoom(rooms / name);
    i32 knockouts = 0;
    for (i32 y = 1; y < room.navigation.rows(); y += 2) {
      for (i32 x = 1; x < room.navigation.columns(); x += 2) {
        for (const f32 angle : {0.0F, 90.0F, 180.0F, 270.0F}) {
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
          for (i32 tick = 0; tick < 400 && victim.knockedOut; ++tick) {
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

// One man in Full House stood with his mask in the wall. He saw nobody, and nobody saw him.
TEST_F(MetroTest, EveryIdleEnemyNoticesThePlayer) {
  i32 found = 0;
  for (const auto id : walkRooms) {
    const auto room = loadWalkRoom(roomPath(rooms, id));
    for (usize index = 0; index < room.enemies.size(); ++index) {
      const auto& spawn = room.enemies[index];
      if (spawn.kind != EnemyKind::Pee && spawn.kind != EnemyKind::Smoke && spawn.kind != EnemyKind::Sitting && spawn.kind != EnemyKind::Doorman &&
          spawn.kind != EnemyKind::Drinking && spawn.kind != EnemyKind::Phoning) continue;
      SCOPED_TRACE(fmt::format("{} at {}, {}", roomName(id), spawn.position.x, spawn.position.y));
      i32 visible = 0;
      i32 noticed = 0;
      for (f32 angle = 0; angle < 360; angle += 30) {
        const auto place = spawn.position + 34.0F * directionVector(angle);
        const auto shape = collisionShape(room.playerMask, place);
        const auto blocked = [&](const CollisionBox& box) { return overlaps(shape, box); };
        if (std::ranges::any_of(room.obstacles, blocked)) continue;
        auto state = WalkSession(room, room.spawn).state();
        for (auto& enemy : state.enemies) enemy.active = false;
        state.enemies[index].active = true;
        if (!combatLineClear(room, state, spawn.position, place)) continue;
        ++visible;
        WalkSession player(room, place, std::move(state));
        player.setInvulnerable(true);
        for (i32 tick = 0; tick < 40; ++tick) player.step({});
        const auto& enemy = player.state().enemies[index];
        if (enemy.kind != spawn.kind || enemy.mode != EnemyMode::Idle) ++noticed;
        if (enemy.kind == EnemyKind::Stationary || enemy.kind == EnemyKind::Gunman) EXPECT_NE(enemy.weapon, WeaponKind::None);
      }
      EXPECT_GT(visible, 0);
      // A body is wider than a glance, so a corner can hide the player.
      EXPECT_GE(noticed * 5, visible * 3);
      ++found;
    }
  }
  EXPECT_GT(found, 10);
}

// A sentry in Deadline stands with his mask in a table. When he lost sight of the player once, he never moved again.
TEST_F(MetroTest, SentryBesideATableFindsThePlayerAgain) {
  const auto room = loadWalkRoom(rooms / "rmOfficeFloor3.room");
  const auto sentry = static_cast<usize>(std::ranges::find(room.enemies, glm::vec2(392, 80), &EnemySpawn::position) - room.enemies.begin());
  ASSERT_LT(sentry, room.enemies.size());
  auto state = WalkSession(room, room.spawn).state();
  for (auto& enemy : state.enemies) enemy.active = false;
  state.enemies[sentry].active = true;
  constexpr glm::vec2 seen{372, 146};
  WalkSession player(room, seen, std::move(state));
  player.setInvulnerable(true);
  const auto walkTo = [&](glm::vec2 place) {
    for (i32 tick = 0; tick < 900 && glm::distance(player.position(), place) > 4; ++tick) {
      const auto path = room.geometry(player.state()).navigation.path(player.position(), place);
      player.step({.movement = (path.empty() ? place : path.front()) - player.position()});
    }
  };
  for (i32 tick = 0; tick < 300 && !player.state().enemies[sentry].alerted(); ++tick) player.step({});
  ASSERT_TRUE(player.state().enemies[sentry].alerted());
  for (i32 tick = 0; tick < 30; ++tick) player.step({});
  walkTo({449, 120});
  for (i32 tick = 0; tick < 120; ++tick) player.step({});
  walkTo(seen);
  player.setInvulnerable(false);
  for (i32 tick = 0; tick < 600 && !player.dead(); ++tick) player.step({});
  EXPECT_TRUE(player.dead()) << "He shoots at whoever stands in front of him";
}

TEST_F(MetroTest, IdleEnemiesHaveGunsOutsideOfTheMetro) {
  const auto weapons = [&](std::string_view file) {
    const auto room = loadWalkRoom(rooms / file);
    std::vector<WeaponKind> result;
    std::mt19937 random;
    for (const auto& spawn : room.enemies) {
      if (spawn.kind == EnemyKind::Pee || spawn.kind == EnemyKind::Smoke) result.push_back(spawnEnemy(spawn, random).weapon);
    }
    return result;
  };
  EXPECT_TRUE(std::ranges::all_of(weapons("rmTrainstationEntrance.room"), [](auto weapon) { return weapon == WeaponKind::None; }));
  const auto house = weapons("rmHouse2Upstairs.room");
  EXPECT_EQ(house.size(), 3u);
  EXPECT_TRUE(std::ranges::all_of(house, isGun));
}

}
}
