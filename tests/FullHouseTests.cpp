#include "TestSupport.hpp"

#include <fmt/format.h>

namespace openhotline::test {
namespace {

class ToolTest : public MetroTest {
protected:
  void SetUp() override {
    MetroTest::SetUp();
    if (!IsSkipped()) station = loadWalkRoom(rooms / "rmTrainstationEntrance.room");
  }

  WalkSession holding(WeaponKind weapon, CombatTrial kind) const {
    const auto trial = makeCombatTrial(station, kind, WeaponKind::None);
    return {station, trial.position(), trial.state(), {.weapon = weapon}, trial.facing()};
  }

  WalkRoom station;
};

TEST_F(ToolTest, CrowbarAndPanKillLikeOtherBluntWeapons) {
  for (const auto& [weapon, name] : {std::pair{WeaponKind::Crowbar, "Crowbar"}, std::pair{WeaponKind::Pan, "Pan"}}) {
    SCOPED_TRACE(name);
    auto fighter = holding(weapon, CombatTrial::Strike);
    EXPECT_TRUE(bodySprite(fighter).starts_with(fmt::format("sprPWalk{}_", name)));
    fighter.step({.attackPressed = true});
    EXPECT_TRUE(bodySprite(fighter).starts_with(fmt::format("sprPAttack{}_", name)));
    for (i32 tick = 0; tick < 20; ++tick) fighter.step({});
    EXPECT_TRUE(fighter.state().enemies.front().corpse);
    EXPECT_EQ(fighter.inventory().weapon, weapon);

    auto killer = holding(weapon, CombatTrial::Execution);
    killer.step({.executePressed = true});
    ASSERT_TRUE(killer.executing());
    EXPECT_TRUE(bodySprite(killer).starts_with(fmt::format("sprPKill{}_", name)));
    for (i32 tick = 0; tick < 300 && killer.executing(); ++tick) killer.step({.attackPressed = tick % 10 == 0});
    EXPECT_EQ(killer.state().enemies.front().corpse, EnemySprite::BluntKill);
    EXPECT_EQ(killer.inventory().weapon, weapon);
    EXPECT_FALSE(enemiesUse(weapon));
  }
}

}
}
