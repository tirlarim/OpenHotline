#include "MissionBot.hpp"

namespace openhotline::test {
namespace {

TEST_F(MetroTest, RamiFindsAThirdMoreInEveryGun) {
  const auto room = loadWalkRoom(rooms / "rmTrainstationEntrance.room");
  const auto take = [&](i32 mask) {
    const auto trial = makeCombatTrial(room, CombatTrial::Pickup, WeaponKind::Rifle);
    auto state = trial.state();
    state.weapons = {{WeaponKind::Rifle, trial.position() + glm::vec2(10, 0), 0, 0, 0, 1, 1, 24}};
    WalkSession player(room, trial.position(), std::move(state));
    player.wearMask(mask);
    player.step({.secondaryReleased = true});
    return player;
  };
  EXPECT_EQ(take(richardMask).inventory().ammo, 24);
  auto rami = take(ramiMask);
  ASSERT_EQ(rami.inventory().weapon, WeaponKind::Rifle);
  EXPECT_EQ(rami.inventory().ammo, 32);
  EXPECT_FALSE(room.maskSlipCovers[ramiMask].empty());

  // The same gun does not fill up again.
  rami.step({.secondaryReleased = true});
  ASSERT_TRUE(rami.inventory().unarmed());
  for (i32 tick = 0; tick < 200; ++tick) rami.step({});
  ASSERT_EQ(rami.state().weapons.size(), 1u);
  auto state = rami.state();
  WalkSession again(room, state.weapons.front().position, std::move(state));
  again.wearMask(ramiMask);
  again.step({.secondaryReleased = true});
  EXPECT_EQ(again.inventory().ammo, 32);
}

}
}
