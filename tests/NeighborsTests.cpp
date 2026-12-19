#include "MissionBot.hpp"

namespace openhotline::test {
namespace {

class BruteTest : public MetroTest {
protected:
  void SetUp() override {
    MetroTest::SetUp();
    if (!IsSkipped()) station = loadWalkRoom(rooms / "rmTrainstationEntrance.room");
  }

  WalkSession meet(EnemyKind kind, f32 distance, PlayerInventory inventory = {}) const {
    constexpr glm::vec2 place{160, 230};
    auto state = WalkSession(station, place).state();
    for (auto& enemy : state.enemies) enemy.active = false;
    state.weapons.clear();
    auto& enemy = state.enemies.front();
    enemy = spawnEnemy({kind, place + glm::vec2(distance, 0), 180}, state.random);
    enemy.checkDelay = 0;
    return {station, place, std::move(state), inventory};
  }

  static const EnemyState& other(const WalkSession& player) { return player.state().enemies.front(); }

  static constexpr glm::vec2 ahead{60, 0};
  WalkRoom station;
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

}
}
