#include "TestSupport.hpp"

#include "scene/Mask.hpp"

namespace openhotline::test {
namespace {

TEST_F(MetroTest, MasksBringTheRightWeaponToTheStation) {
  const auto starts = [&](const std::filesystem::path& file, i32 mask) {
    const auto room = loadWalkRoom(rooms / file);
    WalkSession player(room, room.spawn);
    player.wearMask(mask);
    player.takeStartWeapon();
    return player.inventory();
  };
  EXPECT_EQ(starts("rmPoliceHQFloor1.room", dennisMask).weapon, WeaponKind::NightStick);
  EXPECT_EQ(starts("rmOfficeEntrance.room", dennisMask).weapon, WeaponKind::Knife);
  EXPECT_EQ(starts("rmPoliceHQFloor1.room", richterMask).weapon, WeaponKind::SilencedUzi);
  EXPECT_EQ(starts("rmPoliceHQFloor1.room", richterMask).ammo, 30);
}

TEST_F(MetroTest, SilencedUziIsQuiet) {
  EXPECT_FALSE(isLoud(WeaponKind::SilencedUzi));
  EXPECT_FALSE(oneHanded(WeaponKind::SilencedUzi));
  const auto room = loadWalkRoom(rooms / "rmTrainstationEntrance.room");
  auto player = movementSession(room, {160, 230});
  WalkSession gunman(room, player.position(), player.state(), {WeaponKind::SilencedUzi, 30});
  i32 shots = 0;
  for (i32 tick = 0; tick < 30; ++tick) {
    gunman.step({.look = glm::vec2(40, 0), .attackHeld = true});
    shots += static_cast<i32>(std::ranges::count(gunman.state().sounds, Sound::Silencer));
    if (gunman.attacking()) EXPECT_TRUE(bodySprite(gunman).starts_with("sprPAttackSilencedUzi_"));
  }
  EXPECT_EQ(shots, 30 - gunman.inventory().ammo);
  EXPECT_GE(shots, 9);
}

TEST_F(MetroTest, ZackWaitsLongerForTheNextKill) {
  const auto window = [](bool patient) {
    MissionScore score;
    score.record(CombatAward::MeleeKillArmedEnemy, {0, 0}, 1);
    score.record(CombatAward::MeleeKillArmedEnemy, {0, 0}, 1);
    i32 steps = 0;
    while (score.advanceCombo(patient) == 0) ++steps;
    return steps;
  };
  EXPECT_EQ(window(false), 120);
  EXPECT_EQ(window(true), 160);
  const auto room = loadWalkRoom(rooms / "rmTrainstationEntrance.room");
  EXPECT_FALSE(room.maskSlipCovers[zackMask].empty());
}

}
}
