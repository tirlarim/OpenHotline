#include "TestSupport.hpp"

namespace oh::test {
namespace {

// One enemy kneels in the hall of the station and looks at the player.
class AmbusherTest : public GameTest {
protected:
  void SetUp() override {
    GameTest::SetUp();
    if (IsSkipped()) return;
    room = loadRoom(rooms / "rmTrainstationEntrance.room");
  }

  RoomSession meet(PlayerInventory inventory = {}, f32 distance = 90) const {
    auto state = movementSession(room, place).state();
    state.weapons.clear();
    state.enemies.front() = spawnEnemy({EnemyKind::Ambusher, place + glm::vec2(distance, 0), 170}, state.random);
    return {room, place, std::move(state), inventory, 0};
  }

  static const EnemyState& enemyOf(const RoomSession& player) { return player.state().enemies.front(); }

  static constexpr glm::vec2 place{160, 230};
  static constexpr glm::vec2 ahead{60, 0};
  Room room;
};

TEST_F(AmbusherTest, RisesShootsAndKneelsAgain) {
  auto player = meet();
  player.setInvulnerable(true);
  EXPECT_EQ(enemyOf(player).sprite(), EnemySprite::Kneel);
  i32 first = 0;
  while (first < 100 && player.state().bullets.empty()) {
    player.step({});
    ++first;
  }
  EXPECT_EQ(first, 40) << "20 steps to rise, and 20 steps to aim";
  EXPECT_EQ(enemyOf(player).sprite(), EnemySprite::KneelAim);
  i32 shots = 0;
  for (i32 tick = 0; tick < 90; ++tick) {
    player.step({});
    shots += std::ranges::contains(player.state().sounds, Sound::EnemyRifle);
  }
  EXPECT_EQ(shots, 30) << "His rifle never runs out";

  RoomSession gone(room, room.spawn, player.state());
  for (i32 tick = 0; tick < 25; ++tick) gone.step({});
  EXPECT_EQ(enemyOf(gone).sprite(), EnemySprite::Kneel);
  EXPECT_FLOAT_EQ(enemyOf(gone).direction, 170);
}

TEST_F(AmbusherTest, KillsThePlayer) {
  auto player = meet();
  for (i32 tick = 0; tick < 120 && !player.dead(); ++tick) player.step({});
  EXPECT_TRUE(player.dead());
}

TEST_F(AmbusherTest, OnlyABulletOverTheBarricadeKillsHim) {
  auto shooter = meet({.weapon = WeaponKind::Rifle, .ammo = 24});
  shooter.setInvulnerable(true);
  shooter.step({.look = ahead, .attackHeld = true, .attackPressed = true});
  for (i32 tick = 0; tick < 2; ++tick) shooter.step({.look = ahead});
  EXPECT_FALSE(enemyOf(shooter).corpse) << "He still kneels";
  for (i32 tick = 0; tick < 40 && !enemyOf(shooter).corpse; ++tick) shooter.step({.look = ahead, .attackHeld = true});
  ASSERT_TRUE(enemyOf(shooter).corpse);
  EXPECT_EQ(shooter.score().points(), 200) << "100 points, 20 for the bullet, and 80 times 1 because he does not hunt the player";
  ASSERT_EQ(shooter.state().weapons.size(), 1u);
  EXPECT_EQ(shooter.state().weapons.front().kind, WeaponKind::Rifle);
  EXPECT_EQ(shooter.state().weapons.front().ammo, 20);
  EXPECT_EQ(shooter.remainingEnemies(), 0u);

  auto fighter = meet({.weapon = WeaponKind::Bat}, 20);
  fighter.setInvulnerable(true);
  for (i32 tick = 0; tick < 90; ++tick) fighter.step({.look = ahead, .attackHeld = true});
  EXPECT_FALSE(enemyOf(fighter).corpse);
}

TEST_F(AmbusherTest, CanBeLocked) {
  auto player = meet();
  player.step({});
  player.step({.look = cursorOver(player, enemyOf(player).position), .lockPressed = true});
  EXPECT_EQ(player.lockedEnemy(), 0u);
}

}
}
