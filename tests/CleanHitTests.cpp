#include "MissionBot.hpp"

#include <fmt/format.h>

namespace openhotline::test {
namespace {

class HotelToolTest : public MetroTest {
protected:
  void SetUp() override {
    MetroTest::SetUp();
    if (!IsSkipped()) station = loadWalkRoom(rooms / "rmTrainstationEntrance.room");
  }

  WalkSession holding(PlayerInventory inventory, CombatTrial kind) const {
    const auto trial = makeCombatTrial(station, kind, WeaponKind::None);
    return {station, trial.position(), trial.state(), inventory, trial.facing()};
  }

  WalkRoom station;
};

TEST_F(HotelToolTest, SubmachineGunsFireAsLongAsTheButtonIsDown) {
  struct Rate {
    WeaponKind weapon;
    std::string_view name;
    i32 steps;
    Sound sound;
  };
  for (const auto& [weapon, name, steps, sound] : {Rate{WeaponKind::Uzi, "Uzi", 2, Sound::Uzi}, Rate{WeaponKind::SubmachineGun, "MP5", 3, Sound::SubmachineGun}}) {
    SCOPED_TRACE(name);
    auto shooter = holding({.weapon = weapon, .ammo = magazine(weapon)}, CombatTrial::Pickup);
    EXPECT_TRUE(bodySprite(shooter).starts_with(fmt::format("sprPWalk{}_", name)));
    i32 shots = 0;
    for (i32 tick = 0; tick < 10 * steps; ++tick) {
      shooter.step({.attackHeld = true, .attackPressed = tick == 0});
      shots += static_cast<i32>(std::ranges::count(shooter.state().sounds, sound));
    }
    EXPECT_EQ(shots, 10);
    EXPECT_EQ(shooter.inventory().ammo, magazine(weapon) - 10);
    EXPECT_TRUE(isLoud(weapon));
    EXPECT_FALSE(enemiesUse(weapon));

    auto captor = holding({.weapon = weapon, .ammo = 5}, CombatTrial::Execution);
    captor.step({.executePressed = true});
    ASSERT_TRUE(captor.shielded());
    EXPECT_TRUE(bodySprite(captor).starts_with(fmt::format("sprPHumanShield{}_", name)));
    captor.step({.attackPressed = true});
    EXPECT_TRUE(bodySprite(captor).starts_with(fmt::format("sprPHumanShield{}Shoot_", name)));
  }
}

TEST_F(HotelToolTest, AxeCutsThroughStandingAndFallenEnemies) {
  auto fighter = holding({.weapon = WeaponKind::Axe}, CombatTrial::Strike);
  EXPECT_TRUE(bodySprite(fighter).starts_with("sprPWalkAxe_"));
  fighter.step({.attackPressed = true});
  EXPECT_TRUE(bodySprite(fighter).starts_with("sprPAttackAxe_"));
  for (i32 tick = 0; tick < 20; ++tick) fighter.step({});
  const auto& victim = fighter.state().enemies.front();
  ASSERT_EQ(victim.corpse, EnemySprite::BackSlashed);
  EXPECT_EQ(std::ranges::count(fighter.state().effects.stains, EffectSprite::Limb, &Effect::sprite), victim.frame < 3 ? 1 : 0);
  EXPECT_EQ(fighter.inventory().weapon, WeaponKind::Axe);

  auto killer = holding({.weapon = WeaponKind::Axe}, CombatTrial::Execution);
  killer.step({.executePressed = true});
  ASSERT_TRUE(killer.executing());
  EXPECT_TRUE(bodySprite(killer).starts_with("sprPAxeKill_"));
  for (i32 tick = 0; tick < 100 && killer.executing(); ++tick) killer.step({});
  EXPECT_EQ(killer.state().enemies.front().corpse, EnemySprite::Hewn);
  EXPECT_EQ(killer.score().summary(0).kills.points, 600);
}

TEST_F(MetroTest, GeorgeLooksTwiceAsFar) {
  const auto room = loadWalkRoom(rooms / "rmTrainstationEntrance.room");
  constexpr glm::vec2 mouse{80, -40};
  const auto view = [&](i32 mask, bool further) {
    auto player = movementSession(room, {160, 230});
    player.wearMask(mask);
    for (i32 tick = 0; tick < 200; ++tick) player.step({.look = mouse, .lookFurther = further});
    return player.camera().center - player.position();
  };
  EXPECT_LT(glm::distance(view(richardMask, true), mouse), 0.5F);
  EXPECT_LT(glm::distance(view(georgeMask, true), 2.0F * mouse), 0.5F);
  EXPECT_LT(glm::distance(view(georgeMask, false), view(richardMask, false)), 0.5F);
}

}
}
