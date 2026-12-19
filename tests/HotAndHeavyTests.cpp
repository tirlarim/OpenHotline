#include "MissionBot.hpp"

#include "scene/Angles.hpp"

namespace openhotline::test {
namespace {

// One enemy with this weapon stands in front of a player who wears a mask.
class ThiefTest : public MetroTest {
protected:
  void SetUp() override {
    MetroTest::SetUp();
    if (!IsSkipped()) room = loadWalkRoom(rooms / "rmTrainstationEntrance.room");
  }

  WalkSession meet(i32 mask, EnemyState enemy, PlayerInventory inventory = {}, f32 distance = 18) const {
    const auto trial = makeCombatTrial(room, CombatTrial::Strike, WeaponKind::None);
    auto state = trial.state();
    enemy.position = enemy.spawn = trial.position() + glm::vec2(distance, 0);
    state.enemies.front() = std::move(enemy);
    WalkSession player(room, trial.position(), std::move(state), inventory);
    player.wearMask(mask);
    return player;
  }

  static EnemyState somebody(WeaponKind weapon) {
    EnemyState enemy{.kind = isGun(weapon) ? EnemyKind::Sentry : weapon == WeaponKind::None ? EnemyKind::Unarmed : EnemyKind::Stationary};
    enemy.weapon = weapon;
    enemy.ammo = magazine(weapon);
    enemy.mode = EnemyMode::Standby;
    enemy.checkDelay = 1'000;
    return enemy;
  }

  static void cutThroat(WalkSession& player) {
    player.step({.executePressed = true});
    ASSERT_TRUE(player.executing());
    EXPECT_TRUE(player.inventory().unarmed()) << "Both hands are needed";
    for (i32 tick = 0; tick < 100 && player.executing(); ++tick) player.step({});
    EXPECT_EQ(player.state().enemies.front().corpse, EnemySprite::BackThroat);
  }

  WalkRoom room;
};

TEST_F(ThiefTest, WillemKeepsTheWeaponOfHisVictim) {
  for (const auto& [weapon, ammo] : {std::pair{WeaponKind::Rifle, 20}, std::pair{WeaponKind::Shotgun, 6}, std::pair{WeaponKind::DoubleBarrel, 2},
                                     std::pair{WeaponKind::Pistol, 12}, std::pair{WeaponKind::Bat, 0}, std::pair{WeaponKind::Knife, 0}}) {
    SCOPED_TRACE(static_cast<i32>(weapon));
    auto thief = meet(willemMask, somebody(weapon), {.weapon = WeaponKind::Pipe});
    cutThroat(thief);
    EXPECT_EQ(thief.inventory().weapon, weapon);
    EXPECT_EQ(thief.inventory().ammo, ammo);
    ASSERT_EQ(thief.state().weapons.size(), 1u) << "Only his own pipe lies there";
    EXPECT_EQ(thief.state().weapons.front().kind, WeaponKind::Pipe);

    auto other = meet(richardMask, somebody(weapon));
    cutThroat(other);
    EXPECT_TRUE(other.inventory().unarmed());
    ASSERT_EQ(other.state().weapons.size(), 1u);
    EXPECT_EQ(other.state().weapons.front().kind, weapon);
  }
  auto thief = meet(willemMask, somebody(WeaponKind::None));
  cutThroat(thief);
  EXPECT_TRUE(thief.inventory().unarmed()) << "Nothing to steal";
  EXPECT_TRUE(thief.state().weapons.empty());
}

TEST_F(ThiefTest, WillemFindsAWeaponOnAnybodyWhoIdles) {
  EnemyState smoker{.kind = EnemyKind::Smoke};
  smoker.checkDelay = 1'000;
  auto thief = meet(willemMask, smoker);
  cutThroat(thief);
  EXPECT_NE(thief.inventory().weapon, WeaponKind::None);
}

TEST_F(ThiefTest, JakeKillsWithEveryThrow) {
  const auto toss = [&](i32 mask, i32 enemies) {
    auto player = meet(mask, somebody(WeaponKind::Bat), {.weapon = WeaponKind::Pipe}, 40);
    if (enemies == 2) {
      auto state = player.state();
      auto second = state.enemies.front();
      second.position.x += 34;
      state.enemies.push_back(second);
      // The room knows how many enemies it has, so the second one takes the place of another.
      state.enemies.erase(state.enemies.begin() + 1);
      player = WalkSession(room, player.position(), std::move(state), {.weapon = WeaponKind::Pipe});
      player.wearMask(mask);
    }
    for (i32 tick = 0; tick < 60; ++tick) {
      player.step({.look = glm::vec2(60, 0), .secondaryPressed = tick == 0, .secondaryHeld = tick == 0, .secondaryReleased = tick == 1});
    }
    return player;
  };
  const auto plain = toss(richardMask, 1);
  EXPECT_TRUE(plain.state().enemies.front().knockedOut);
  const auto deadly = toss(jakeMask, 1);
  EXPECT_EQ(deadly.state().enemies.front().corpse, EnemySprite::BackBlunt);
  EXPECT_EQ(deadly.score().summary(0).kills.defeated, 1);
  EXPECT_EQ(deadly.score().summary(0).kills.points, 300);

  const auto both = toss(jakeMask, 2);
  EXPECT_TRUE(both.state().enemies[0].corpse);
  EXPECT_TRUE(both.state().enemies[1].corpse) << "The pipe flies on";
}

TEST_F(ThiefTest, BothMasksHaveTheirPictures) {
  for (const auto& [mask, cover] : {std::pair{willemMask, "sprMonkeyMask_"}, std::pair{jakeMask, "sprCobraMask_"}}) {
    const auto& frames = room.maskSlipCovers[static_cast<usize>(mask)];
    ASSERT_EQ(frames.size(), 4u);
    EXPECT_TRUE(frames.front().texture.filename().string().starts_with(cover));
    EXPECT_LT(static_cast<usize>(mask), room.masks.size());
  }
}

}
}
