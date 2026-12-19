#include "TestSupport.hpp"

namespace openhotline::test {
namespace {

constexpr WalkInput fire{.attackHeld = true, .attackPressed = true};

class GunTest : public MetroTest {
protected:
  void SetUp() override {
    MetroTest::SetUp();
    if (!IsSkipped()) room = loadWalkRoom(rooms / "rmTutorial.room.gmx");
  }

  // A player with a loaded shotgun who looks down from the middle room at the window.
  WalkSession shooter(glm::vec2 position, f32 facing, i32 shells = shotgunShells) const {
    auto state = WalkSession(room, position).state();
    // Nobody interrupts the shots with a lesson.
    state.story.reset();
    return {room, position, std::move(state), {.weapon = WeaponKind::Shotgun, .ammo = shells}, facing};
  }

  WalkRoom room;
};

TEST_F(GunTest, TutorialRoomHasItsWeaponsAndWindows) {
  ASSERT_EQ(room.weapons.size(), 2u);
  EXPECT_EQ(room.weapons[0].kind, WeaponKind::Shotgun);
  EXPECT_EQ(room.weapons[0].ammo, 6);
  EXPECT_EQ(room.weapons[1].kind, WeaponKind::Bat);
  EXPECT_EQ(room.glass.size(), 2u);
  ASSERT_EQ(room.enemies.size(), 3u);
  EXPECT_TRUE(std::ranges::all_of(room.enemies, [](const EnemySpawn& enemy) { return enemy.kind == EnemyKind::Unarmed; }));
  EXPECT_EQ(room.doors.size(), 3u);
  EXPECT_TRUE(std::ranges::all_of(room.doors, &DoorDefinition::solid));
}

TEST_F(GunTest, ShotBreaksTheWindowAndKillsBehindIt) {
  auto player = shooter({273, 200}, 270);
  auto target = player.state().enemies.size() - 1;
  ASSERT_EQ(player.state().enemies[target].position, glm::vec2(273, 334));
  player.step(fire);
  EXPECT_EQ(player.inventory().ammo, 5);
  EXPECT_EQ(std::ranges::count(player.state().sounds, Sound::Shotgun), 1);
  EXPECT_EQ(player.state().bullets.size(), 8u);
  bool glass = std::ranges::contains(player.state().sounds, Sound::Glass);
  for (i32 tick = 0; tick < 20; ++tick) {
    player.step({});
    glass |= std::ranges::contains(player.state().sounds, Sound::Glass);
  }
  EXPECT_TRUE(glass);
  EXPECT_TRUE(player.state().brokenGlass[1]);
  EXPECT_TRUE(player.state().bullets.empty());
  const auto corpse = player.state().enemies[target].corpse;
  ASSERT_TRUE(corpse);
  EXPECT_TRUE(*corpse == EnemySprite::BackShotgun || *corpse == EnemySprite::FrontShotgun);
  EXPECT_FALSE(player.state().enemies[0].corpse);
  EXPECT_EQ(player.score().points(), 140);
}

TEST_F(GunTest, WindowStopsPeopleUntilItBreaks) {
  auto player = shooter({256, 200}, 270);
  walk(player, {0, 1}, 60);
  EXPECT_LT(player.position().y, 224);
  player.step({.look = glm::vec2(0, 60), .attackHeld = true});
  for (i32 tick = 0; tick < 20; ++tick) player.step({});
  walk(player, {0, 1}, 60);
  EXPECT_GT(player.position().y, 240) << "The broken window is open";
}

TEST_F(GunTest, WallsAndLockedDoorsStopPellets) {
  auto wall = shooter({240, 180}, 180);
  wall.step(fire);
  for (i32 tick = 0; tick < 60; ++tick) wall.step({});
  EXPECT_TRUE(wall.state().bullets.empty());
  EXPECT_TRUE(std::ranges::none_of(wall.state().enemies, [](const EnemyState& enemy) { return enemy.corpse.has_value(); }));
  EXPECT_TRUE(std::ranges::all_of(wall.state().doors, [](const DoorState& door) { return door.angle == 0; }));
}

TEST_F(GunTest, EmptyGunDoesNotFire) {
  auto player = shooter({273, 200}, 270, 1);
  player.step(fire);
  for (i32 tick = 0; tick < 40; ++tick) player.step({});
  EXPECT_EQ(player.inventory().ammo, 0);
  player.step(fire);
  EXPECT_FALSE(player.attacking());
  EXPECT_TRUE(player.state().sounds.empty());
  // It still works as something to throw.
  player.step({.secondaryPressed = true, .secondaryHeld = true});
  player.step({.secondaryReleased = true});
  EXPECT_TRUE(player.inventory().unarmed());
}

TEST_F(MetroTest, ExecutionWithAGunDropsItAndUsesTheFists) {
  const auto station = loadWalkRoom(rooms / "rmTrainstationEntrance.room.gmx");
  auto trial = makeCombatTrial(station, CombatTrial::Execution, WeaponKind::None);
  WalkSession player(station, trial.position(), trial.state(), {.weapon = WeaponKind::Shotgun, .ammo = 4});
  player.step({.executePressed = true});
  ASSERT_TRUE(player.executing());
  EXPECT_TRUE(player.inventory().unarmed());
  ASSERT_EQ(player.state().weapons.size(), 1u);
  EXPECT_EQ(player.state().weapons[0].kind, WeaponKind::Shotgun);
  EXPECT_EQ(player.state().weapons[0].ammo, 4);
  for (i32 tick = 0; tick < 150 && player.executing(); ++tick) player.step({.attackPressed = tick % 16 == 0});
  EXPECT_EQ(player.state().enemies.front().corpse, EnemySprite::BackBashed);
}

}
}
