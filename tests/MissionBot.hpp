#pragma once

#include "TestSupport.hpp"

namespace oh::test {

// Plays a mission in a building without dying.
class MissionBot {
public:
  explicit MissionBot(WalkRun& run) : run_(run) {}

  // Finds the way around the walls and goes straight ahead where there is none.
  glm::vec2 toward(glm::vec2 target) const {
    const auto& player = run_.player();
    const auto path = run_.room().geometry(player.state()).navigation.path(player.position(), target);
    return (path.empty() ? target : path.front()) - player.position();
  }

  void go(glm::vec2 target, i32 steps = 4'000) {
    for (i32 tick = 0; tick < steps && glm::distance(run_.player().position(), target) > 6; ++tick) {
      run_.setInvulnerable(true);
      run_.step({.movement = toward(target)});
    }
    EXPECT_LE(glm::distance(run_.player().position(), target), 6) << target.x << ' ' << target.y;
  }

  // Gets this weapon back whenever it is gone.
  void carry(PlayerInventory inventory) { loadout_ = inventory; }

  // Kills everybody on the floor. Only bullets reach the ambushers, so they stay.
  void clearFloor() {
    for (i32 tick = 0; tick < 30'000; ++tick) {
      // A new session after the last blow would swallow the banner.
      if (loadout_ && run_.player().remainingEnemies() > 0 && run_.player().inventory().unarmed() && !run_.player().executing() && !run_.player().shielded()) {
        auto state = run_.player().state();
        run_.setTrial(WalkSession(run_.room(), run_.player().position(), std::move(state), *loadout_, 0, run_.player().score()));
      }
      run_.setInvulnerable(true);
      const auto& player = run_.player();
      const EnemyState* target = nullptr;
      f32 nearest = 0;
      for (const auto& enemy : player.state().enemies) {
        if (!enemy.active || enemy.kind == EnemyKind::Ambusher || (enemy.corpse && *enemy.corpse != EnemySprite::Crawl)) continue;
        const auto path = run_.room().geometry(player.state()).navigation.path(player.position(), approach(enemy.position));
        const auto unreachable = path.empty() && glm::distance(enemy.position, player.position()) > 40 ? 1'000'000.0F : 0.0F;
        const auto distance = unreachable + static_cast<f32>(path.size()) * 1'000 + glm::distance(enemy.position, player.position());
        if (target && distance >= nearest) continue;
        target = &enemy;
        nearest = distance;
      }
      if (!target) return;
      // A shot begins in front of the player, so it cannot hit somebody who stands in the same place.
      const auto apart = player.position() - target->position;
      const bool tooClose = isGun(player.inventory().weapon) && !target->corpse && !target->knockedOut && glm::length(apart) < 8;
      run_.step({.movement = tooClose ? apart + glm::vec2(0.1F) : toward(approach(target->position)), .look = cursorOver(player, target->position), .attackHeld = true,
                 .attackPressed = tick % 20 == 0, .executePressed = target->knockedOut && tick % 10 == 0});
    }
    FAIL() << run_.player().remainingEnemies() << " enemies are left";
  }

  // Walks in one direction until the next room opens.
  void leave(glm::vec2 direction, RoomId next) {
    const auto room = run_.room().id;
    for (i32 tick = 0; tick < 300 && run_.room().id == room; ++tick) run_.step({.movement = direction});
    ASSERT_EQ(run_.room().id, next);
  }

  void waitForTheEnd() {
    for (i32 tick = 0; tick < 300 && !run_.player().missionDone(); ++tick) run_.step({});
    ASSERT_TRUE(run_.player().missionDone());
  }

  // Walks into the car and clicks through the results.
  void finish(glm::vec2 direction, Chapter chapter, i32 kills, RoomId shop) {
    for (i32 tick = 0; tick < 900 && !run_.results(); ++tick) run_.step({.movement = direction});
    ASSERT_TRUE(run_.results());
    EXPECT_EQ(run_.results()->summary.chapter, chapter);
    EXPECT_EQ(run_.results()->summary.kills.defeated, kills);
    for (i32 tick = 0; tick < 6'000 && run_.results(); ++tick) run_.step({.attackPressed = tick % 2 == 0});
    EXPECT_EQ(run_.room().id, shop);
  }

private:
  // A place to stand next to somebody who sits among the furniture.
  glm::vec2 approach(glm::vec2 target) const {
    const auto& player = run_.player();
    const auto& navigation = run_.room().geometry(player.state()).navigation;
    if (!navigation.path(player.position(), target).empty()) return target;
    for (const auto distance : {24.0F, 40.0F, 56.0F}) {
      for (const auto side : {glm::vec2(1, 0), glm::vec2(0, 1), glm::vec2(-1, 0), glm::vec2(0, -1)}) {
        const auto place = target + distance * side;
        if (!navigation.path(player.position(), place).empty()) return place;
      }
    }
    return target;
  }

  WalkRun& run_;
  std::optional<PlayerInventory> loadout_;
};

}
