#include "TestSupport.hpp"
#include "scene/Angles.hpp"

namespace oh::test {
namespace {

constexpr PlayerInput fire{.attackHeld = true, .attackPressed = true};

class GunTest : public GameTest {
protected:
  void SetUp() override {
    GameTest::SetUp();
    if (!IsSkipped()) room = loadRoom(rooms / "rmTutorial.room");
  }

  // A player with a loaded shotgun who looks down from the middle room at the window.
  RoomSession shooter(glm::vec2 position, f32 facing, i32 shells = magazine(WeaponKind::Shotgun)) const {
    auto state = RoomSession(room, position).state();
    // Nobody interrupts the shots with a lesson.
    state.story.reset();
    return {room, position, std::move(state), {.weapon = WeaponKind::Shotgun, .ammo = shells}, facing};
  }

  Room room;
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
  EXPECT_TRUE(std::ranges::contains(std::array{EnemySprite::BackShotgun, EnemySprite::FrontShotgun, EnemySprite::BackVomit, EnemySprite::BackJerk}, *corpse));
  EXPECT_FALSE(player.state().enemies[0].corpse);
  EXPECT_EQ(player.score().points(), 140) << "100 points, and 40 times 1 because he has no weapon and nobody hunts the player";
}

TEST_F(GunTest, WindowStopsPeopleEvenAfterItBreaks) {
  auto player = shooter({256, 200}, 270);
  walk(player, {0, 1}, 60);
  EXPECT_LT(player.position().y, 224);
  player.step({.look = glm::vec2(0, 60), .attackHeld = true});
  for (i32 tick = 0; tick < 20; ++tick) player.step({});
  ASSERT_TRUE(player.state().brokenGlass[0] || player.state().brokenGlass[1]);
  walk(player, {0, 1}, 60);
  EXPECT_LT(player.position().y, 224) << "The frame is still there";
}

TEST_F(GunTest, ThrownWeaponBreaksTheWindowAndFliesOn) {
  auto player = shooter({273, 200}, 270);
  player.step({.look = glm::vec2(0, 60), .secondaryPressed = true, .secondaryHeld = true});
  player.step({.look = glm::vec2(0, 60), .secondaryReleased = true});
  bool heard = false;
  for (i32 tick = 0; tick < 60; ++tick) {
    player.step({});
    heard |= std::ranges::contains(player.state().sounds, Sound::Glass);
  }
  EXPECT_TRUE(heard);
  EXPECT_TRUE(player.state().brokenGlass[1]);
  EXPECT_TRUE(player.state().enemies.back().knockedOut) << "It hits the man behind the window";
}

TEST_F(GunTest, WallsAndLockedDoorsStopPellets) {
  auto wall = shooter({240, 180}, 180);
  wall.step(fire);
  for (i32 tick = 0; tick < 60; ++tick) wall.step({});
  EXPECT_TRUE(wall.state().bullets.empty());
  EXPECT_TRUE(std::ranges::none_of(wall.state().enemies, [](const EnemyState& enemy) { return enemy.corpse.has_value(); }));
  EXPECT_TRUE(std::ranges::all_of(wall.state().doors, [](const DoorState& door) { return door.angle == 0; }));
}

TEST_F(GameTest, ShotPushesADoorAwayFromTheShooter) {
  const auto station = loadRoom(rooms / "rmTrainstationEntrance.room");
  for (const bool horizontal : {true, false}) {
    SCOPED_TRACE(horizontal);
    const auto door = static_cast<usize>(std::ranges::find_if(station.doors, [&](const DoorDefinition& candidate) {
      return candidate.horizontal == horizontal && !candidate.solid;
    }) - station.doors.begin());
    ASSERT_LT(door, station.doors.size());
    const auto hinge = station.doors[door].draw.position;
    const auto middle = hinge + (horizontal ? glm::vec2(16, 0) : glm::vec2(0, 16));
    for (const f32 side : {-1.0F, 1.0F}) {
      auto state = movementSession(station, station.spawn).state();
      const auto along = horizontal ? glm::vec2(0, side) : glm::vec2(side, 0);
      const auto from = middle - along * 24.0F;
      // One bullet is too weak to open it.
      state.bullets.assign(3, {from, from, from, directionOf(along), 16});
      state.doors[door].swingSpeed = 0;
      RoomSession session(station, station.spawn, std::move(state));
      for (i32 tick = 0; tick < 4; ++tick) session.step({});
      // The free end of the door follows the bullet.
      const auto angle = glm::radians(session.doors()[door].angle);
      const auto tip = horizontal ? -std::sin(angle) : std::sin(angle);
      EXPECT_GT(tip * side, 0);
    }
  }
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

TEST_F(GameTest, ExecutionWithAGunDropsItAndUsesTheFists) {
  const auto station = loadRoom(rooms / "rmTrainstationEntrance.room");
  auto trial = makeCombatTrial(station, CombatTrial::Execution, WeaponKind::None);
  RoomSession player(station, trial.position(), trial.state(), {.weapon = WeaponKind::Shotgun, .ammo = 4});
  player.step({.executePressed = true});
  ASSERT_TRUE(player.executing());
  EXPECT_TRUE(player.inventory().unarmed());
  ASSERT_EQ(player.state().weapons.size(), 1u);
  EXPECT_EQ(player.state().weapons[0].kind, WeaponKind::Shotgun);
  EXPECT_EQ(player.state().weapons[0].ammo, 4);
  for (i32 tick = 0; tick < 150 && player.executing(); ++tick) player.step({.attackPressed = tick % 16 == 0});
  EXPECT_EQ(player.state().enemies.front().corpse, EnemySprite::BackBashed);
}

TEST_F(GunTest, RifleFiresWhileTheButtonIsHeld) {
  auto state = shooter({273, 200}, 270).state();
  RoomSession player(room, {273, 200}, std::move(state), {.weapon = WeaponKind::Rifle, .ammo = 24}, 270);
  i32 shots = 0;
  for (i32 tick = 0; tick < 40; ++tick) {
    player.step(fire);
    shots += static_cast<i32>(std::ranges::count(player.state().sounds, Sound::Rifle));
  }
  // The attack animation of two frames takes four steps.
  EXPECT_EQ(shots, 10);
  EXPECT_EQ(player.inventory().ammo, 14);
  const auto& corpse = player.state().enemies.back().corpse;
  ASSERT_TRUE(corpse);
  EXPECT_TRUE(std::ranges::contains(std::array{EnemySprite::BackRifle, EnemySprite::FrontRifle, EnemySprite::BackHeadshot}, *corpse));
}

TEST_F(GunTest, DoubleBarrelledShotgunFiresTwice) {
  auto state = shooter({273, 200}, 270).state();
  RoomSession player(room, {273, 200}, std::move(state), {.weapon = WeaponKind::DoubleBarrel, .ammo = 2}, 270);
  player.step(fire);
  EXPECT_EQ(player.state().bullets.size(), 16u);
  EXPECT_EQ(bodySprite(player), "sprPAttackDoubleBarrel1_0");
  i32 shots = 1;
  for (i32 tick = 0; tick < 40; ++tick) {
    player.step(fire);
    if (!std::ranges::contains(player.state().sounds, Sound::DoubleBarrel)) continue;
    ++shots;
    EXPECT_EQ(bodySprite(player), "sprPAttackDoubleBarrel2_0");
  }
  EXPECT_EQ(shots, 2);
  EXPECT_EQ(player.inventory().ammo, 0);
}

TEST_F(GameTest, GuardsComeToLookWhereAShotWasFired) {
  const auto lower = loadRoom(rooms / "rmTrainstationDownstairs.room");
  const auto alerted = [&](WeaponKind weapon) {
    auto state = RoomSession(lower, lower.spawn).state();
    RoomSession player(lower, lower.spawn, std::move(state), {.weapon = weapon, .ammo = 24}, 90);
    player.step(fire);
    return std::ranges::count_if(player.state().enemies, [](const EnemyState& enemy) { return enemy.mode == EnemyMode::Navigate; });
  };
  EXPECT_EQ(alerted(WeaponKind::Bat), 0);
  EXPECT_GT(alerted(WeaponKind::Rifle), 0);
  EXPECT_LE(alerted(WeaponKind::Rifle), 3);
}

// The station with one enemy on a clear line to the right of the player.
class GunmanTest : public GameTest {
protected:
  void SetUp() override {
    GameTest::SetUp();
    if (!IsSkipped()) room = loadRoom(rooms / "rmTrainstationEntrance.room");
  }

  RoomSession meet(EnemyKind kind, WeaponKind weapon, i32 ammo, f32 distance = 100, u32 seed = 1) const {
    const glm::vec2 player{160, 230};
    auto state = RoomSession(room, player).state();
    for (auto& enemy : state.enemies) enemy.active = false;
    state.random.seed(seed);
    auto& enemy = state.enemies.front();
    enemy = spawnEnemy({kind, player + glm::vec2(distance, 0), 180}, state.random);
    enemy.direction = 180;
    if (kind != EnemyKind::Sitting) {
      enemy.weapon = weapon;
      enemy.ammo = ammo;
    }
    return RoomSession(room, player, std::move(state));
  }

  Room room;
};

TEST_F(GunmanTest, EveryGunKillsThePlayer) {
  for (const auto weapon : {WeaponKind::Rifle, WeaponKind::Shotgun, WeaponKind::DoubleBarrel}) {
    SCOPED_TRACE(static_cast<i32>(weapon));
    auto player = meet(EnemyKind::Gunman, weapon, magazine(weapon));
    i32 ticks = 0;
    for (; ticks < 300 && !player.dead(); ++ticks) player.step({});
    ASSERT_TRUE(player.dead());
    EXPECT_GT(ticks, 15) << "He needs a moment to notice the player";
    EXPECT_LT(player.state().enemies.front().ammo, magazine(weapon));
    std::vector<SpriteDraw> draws;
    player.appendEnemyDraws(draws);
    const auto name = draws.back().texture.filename().string();
    EXPECT_TRUE(name.starts_with("sprPBackShotgun") || name.starts_with("sprPBackMachinegun")) << name;
    for (i32 tick = 0; tick < 200; ++tick) player.step({});
    EXPECT_FALSE(player.state().enemies.front().alerted()) << "He calms down after the player's death";
  }
}

TEST_F(GunmanTest, CrosshairStaysWhereThePlayerDied) {
  auto player = meet(EnemyKind::Gunman, WeaponKind::Shotgun, 6);
  const auto crosshair = [&](glm::vec2 mouse) {
    std::vector<SpriteDraw> draws;
    player.appendHudDraws(draws, {480, 270}, mouse);
    return draws.back().position - glm::vec2(240, 135);
  };
  for (i32 tick = 0; tick < 300 && !player.dead(); ++tick) player.step({.look = glm::vec2(0, -50)});
  ASSERT_TRUE(player.dead());
  const auto before = crosshair({0, -50});
  for (i32 tick = 0; tick < 60; ++tick) player.step({.look = glm::vec2(100, 100)});
  EXPECT_LT(glm::distance(crosshair({100, 100}), before), 0.01F);
}

TEST_F(GunmanTest, EmptyGunIsHarmless) {
  auto player = meet(EnemyKind::Gunman, WeaponKind::Rifle, 0);
  for (i32 tick = 0; tick < 300; ++tick) player.step({});
  EXPECT_FALSE(player.dead());
  EXPECT_TRUE(player.state().enemies.front().alerted());
}

TEST_F(GunmanTest, SingleBulletSometimesLeavesThePlayerAlive) {
  i32 survived = 0;
  for (u32 seed = 1; seed <= 40; ++seed) {
    auto state = meet(EnemyKind::Gunman, WeaponKind::Rifle, 0, 100, seed).state();
    state.enemies.front().active = false;
    const glm::vec2 muzzle{190, 230};
    const Bullet bullet{muzzle, muzzle, muzzle, 180, 14, true};
    state.bullets.push_back(bullet);
    RoomSession player(room, {160, 230}, state);
    for (i32 tick = 0; tick < 6; ++tick) player.step({});
    if (player.dead()) continue;
    ++survived;
  }
  EXPECT_GT(survived, 8);
  EXPECT_LT(survived, 32);
}

TEST_F(GunmanTest, SittingEnemyGetsUpWithAWeapon) {
  std::set<EnemyKind> kinds;
  for (u32 seed = 1; seed <= 12; ++seed) {
    auto player = meet(EnemyKind::Sitting, WeaponKind::None, 0, 100, seed);
    EXPECT_EQ(player.state().enemies.front().sprite(), EnemySprite::Sit);
    for (i32 tick = 0; tick < 60 && player.state().enemies.front().kind == EnemyKind::Sitting; ++tick) player.step({});
    const auto& enemy = player.state().enemies.front();
    ASSERT_NE(enemy.kind, EnemyKind::Sitting);
    EXPECT_NE(enemy.weapon, WeaponKind::None);
    EXPECT_EQ(enemy.kind == EnemyKind::Gunman, isGun(enemy.weapon));
    EXPECT_TRUE(enemy.alerted());
    kinds.insert(enemy.kind);
  }
  EXPECT_EQ(kinds.size(), 2u);
}

TEST_F(GunmanTest, UnarmedEnemyTakesAGunAndTurnsIntoAGunman) {
  auto state = meet(EnemyKind::Unarmed, WeaponKind::None, 0, 150).state();
  state.weapons.push_back({WeaponKind::Shotgun, state.enemies.front().position - glm::vec2(40, 0), 0, 0, 0, 1, 1, 3});
  RoomSession player(room, {160, 230}, std::move(state));
  for (i32 tick = 0; tick < 60 && player.state().enemies.front().kind == EnemyKind::Unarmed; ++tick) player.step({});
  EXPECT_EQ(player.state().enemies.front().kind, EnemyKind::Gunman);
  EXPECT_EQ(player.state().enemies.front().weapon, WeaponKind::Shotgun);
}

TEST_F(GunmanTest, StrikeKnocksTheGunOutOfHisHands) {
  auto player = meet(EnemyKind::Guard, WeaponKind::Rifle, 20, 24);
  for (i32 tick = 0; tick < 10; ++tick) player.step({.look = cursorOver(player, player.position() + glm::vec2(40, 0)), .attackPressed = tick == 0});
  EXPECT_TRUE(player.state().enemies.front().knockedOut);
  ASSERT_EQ(player.state().weapons.size(), 1u);
  EXPECT_EQ(player.state().weapons.front().kind, WeaponKind::Rifle);
  EXPECT_EQ(player.state().weapons.front().ammo, 20);
}

TEST_F(GunmanTest, ShotsCrossFurnitureButNotWalls) {
  constexpr CollisionBox block{200, 210, 216, 250};
  room.obstacles.push_back(block);
  room.rebuildCollisions();
  auto wall = meet(EnemyKind::Gunman, WeaponKind::Shotgun, 6);
  for (i32 tick = 0; tick < 60; ++tick) wall.step({});
  EXPECT_FALSE(wall.dead());

  room.furniture.push_back(block);
  room.lowObstacles.push_back(block);
  auto sofa = meet(EnemyKind::Gunman, WeaponKind::Shotgun, 6);
  bool aimed = false;
  for (i32 tick = 0; tick < 200 && !sofa.dead(); ++tick) {
    sofa.step({});
    aimed |= sofa.state().enemies.front().mode == EnemyMode::Aim;
  }
  EXPECT_TRUE(aimed) << "He stops and fires over the sofa";
  EXPECT_TRUE(sofa.dead());
}

TEST_F(GunmanTest, EnemyShootsThroughAWindow) {
  constexpr CollisionBox pane{200, 214, 208, 246};
  room.obstacles.push_back(pane);
  room.rebuildCollisions();
  room.lowObstacles.push_back(pane);
  room.glass.push_back({.bounds = pane});
  auto player = meet(EnemyKind::Gunman, WeaponKind::Shotgun, 6);
  for (i32 tick = 0; tick < 200 && !player.dead(); ++tick) player.step({});
  EXPECT_TRUE(player.dead());
  EXPECT_TRUE(player.state().brokenGlass.front());
  const auto& stains = player.state().effects.stains;
  const auto shard = std::ranges::find(stains, EffectSprite::Shard, &Effect::sprite);
  ASSERT_NE(shard, stains.end());
  EXPECT_LE(shard->position.x, pane.left) << "The glass falls to the side of the player";
}

class ShieldTest : public GunmanTest {
protected:
  // The player looks to the right and holds an enemy. Somebody else can stand on the line with a gun.
  RoomSession hold(i32 ammo = 2, std::optional<f32> threat = {}, WeaponKind weapon = WeaponKind::None, i32 threatAmmo = 0) const {
    const glm::vec2 place{threat && *threat < 0 ? 250 : 160, 230};
    auto state = meet(EnemyKind::Gunman, WeaponKind::Rifle, 0).state();
    auto& enemy = state.enemies.front();
    enemy.position = place + glm::vec2(8, 0);
    enemy.knockedOut = true;
    enemy.weapon = WeaponKind::None;
    enemy.recovery = 600;
    if (threat) {
      auto& other = state.enemies.back();
      other = spawnEnemy({EnemyKind::Gunman, place + glm::vec2(*threat, 0), {}}, state.random);
      other.direction = *threat < 0 ? 0 : 180;
      other.weapon = weapon;
      other.ammo = threatAmmo;
    }
    RoomSession player(room, place, std::move(state), {.weapon = WeaponKind::DoubleBarrel, .ammo = ammo}, 0);
    player.step({.look = ahead, .executePressed = true});
    return player;
  }

  // Waits until the other one has no rounds left and everything has landed.
  static void standFire(RoomSession& player) {
    ASSERT_TRUE(player.shielded());
    for (i32 tick = 0; tick < 200; ++tick) player.step({.look = ahead});
    ASSERT_EQ(player.state().enemies.back().ammo, 0);
  }

  static constexpr glm::vec2 ahead{60, 0};
};

TEST_F(ShieldTest, OnlyALoadedGunTakesAShield) {
  const auto player = hold();
  ASSERT_TRUE(player.shielded());
  EXPECT_FALSE(player.executing());
  EXPECT_EQ(player.remainingEnemies(), 0u);
  EXPECT_EQ(bodySprite(player), "sprPHumanShieldDoubleBarrel_0");
  const auto empty = hold(0);
  EXPECT_FALSE(empty.shielded());
  EXPECT_TRUE(empty.executing()) << "An empty gun falls, and the fists finish him";
}

TEST_F(ShieldTest, PlayerWalksSlowlyTurnsSlowlyAndFires) {
  auto player = hold();
  const auto start = player.position();
  for (i32 tick = 0; tick < 10; ++tick) player.step({.movement = {1, 0}, .look = ahead});
  EXPECT_FLOAT_EQ(player.position().x - start.x, 20);
  const auto facing = player.facing();
  player.step({.look = glm::vec2(0, -60)});
  EXPECT_NEAR(player.facing(), facing + 6, 0.01F);
  for (i32 tick = 0; tick < 20; ++tick) player.step({.look = ahead});
  player.step({.look = ahead, .attackPressed = true});
  EXPECT_EQ(player.inventory().ammo, 1);
  EXPECT_EQ(player.state().bullets.size(), 16u);
  EXPECT_EQ(bodySprite(player), "sprPHumanShieldDoubleBarrelShoot1_0");
}

TEST_F(ShieldTest, BodyStopsBulletsFromTheFrontOnly) {
  auto player = hold(2, 70, WeaponKind::Rifle, 2);
  standFire(player);
  EXPECT_FALSE(player.dead());
  ASSERT_TRUE(player.shielded());
  const auto place = player.position();
  for (i32 tick = 0; tick < 10; ++tick) player.step({.movement = {-1, 0}, .look = ahead});
  EXPECT_EQ(player.position(), place) << "Two hits make him dead weight";

  auto torn = hold(2, 60, WeaponKind::Shotgun, 1);
  standFire(torn);
  EXPECT_FALSE(torn.dead());
  EXPECT_FALSE(torn.shielded());
  EXPECT_EQ(torn.inventory().weapon, WeaponKind::DoubleBarrel) << "The gun stays, unlike in the source";
  EXPECT_TRUE(torn.state().enemies.front().corpse);

  auto betrayed = hold(2, -70, WeaponKind::Shotgun, 1);
  standFire(betrayed);
  EXPECT_TRUE(betrayed.dead());
  EXPECT_FALSE(betrayed.shielded());
  EXPECT_TRUE(betrayed.state().enemies.front().corpse);
}

TEST_F(ShieldTest, RightButtonBreaksHisNeckAndKeepsTheGun) {
  auto player = hold();
  player.step({.look = ahead, .secondaryPressed = true, .secondaryHeld = true});
  bool heard = false;
  for (i32 tick = 0; tick < 40; ++tick) {
    player.step({.look = ahead, .secondaryReleased = tick == 35});
    heard |= std::ranges::contains(player.state().sounds, Sound::Neck);
  }
  EXPECT_TRUE(heard);
  EXPECT_FALSE(player.shielded());
  EXPECT_EQ(player.state().enemies.front().corpse, EnemySprite::BackSnapped);
  EXPECT_EQ(player.inventory().weapon, WeaponKind::DoubleBarrel);
}

}
}
