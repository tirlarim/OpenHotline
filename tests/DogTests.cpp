#include "TestSupport.hpp"

namespace oh::test {
namespace {

// A dog and the player stand in the hall of the station. Nobody else is there.
class DogTest : public GameTest {
protected:
  void SetUp() override {
    GameTest::SetUp();
    if (IsSkipped()) return;
    room = loadRoom(rooms / "rmTrainstationEntrance.room");
  }

  RoomSession meet(f32 distance, PlayerInventory inventory = {}) const {
    auto state = movementSession(room, place).state();
    state.weapons.clear();
    auto& dog = state.enemies.front();
    dog = spawnEnemy({EnemyKind::Dog, place + glm::vec2(distance, 0), 180}, state.random);
    dog.checkDelay = 0;
    dog.wounded = true;
    return {room, place, std::move(state), inventory, 0};
  }

  static const EnemyState& dogOf(const RoomSession& player) { return player.state().enemies.front(); }

  static constexpr glm::vec2 place{160, 230};
  static constexpr glm::vec2 ahead{60, 0};
  Room room;
};

TEST_F(DogTest, FollowsTheWalls) {
  auto state = meet(60).state();
  RoomSession away(room, room.spawn, std::move(state));
  away.setInvulnerable(true);
  std::set<std::pair<i32, i32>> places;
  for (i32 tick = 0; tick < 1'500; ++tick) {
    away.step({});
    const auto& dog = dogOf(away);
    ASSERT_EQ(dog.mode, EnemyMode::Patrol);
    EXPECT_FLOAT_EQ(dog.speed, 1);
    EXPECT_NEAR(std::remainder(dog.direction, 10.0F), 0, 0.01F);
    places.emplace(static_cast<i32>(dog.position.x / 32), static_cast<i32>(dog.position.y / 32));
  }
  EXPECT_GT(places.size(), 8u) << "It must not turn in circles on one spot";
}

TEST_F(DogTest, KillsWithOneBiteAndGoesOnWithItsRound) {
  auto player = meet(90, {.weapon = WeaponKind::Bat});
  bool bitten = false;
  i32 steps = 0;
  for (; steps < 120 && !player.dead(); ++steps) {
    player.step({});
    bitten |= std::ranges::contains(player.state().sounds, Sound::DogBite);
  }
  ASSERT_TRUE(player.dead());
  EXPECT_TRUE(bitten);
  EXPECT_LT(steps, 40) << "A dog does not hesitate, and it runs at 5 pixels per step";
  EXPECT_EQ(player.inventory().weapon, WeaponKind::None);
  EXPECT_EQ(player.state().weapons.size(), 1u);
  EXPECT_TRUE(bodySprite(player).empty());
  std::vector<SpriteDraw> draws;
  player.appendEnemyDraws(draws);
  EXPECT_TRUE(std::ranges::any_of(draws, [](const auto& draw) { return draw.texture.filename().string().starts_with("sprPBackEaten_"); }));

  i32 tears = 0;
  i32 meals = 0;
  for (i32 tick = 0; tick < 300; ++tick) {
    player.step({});
    tears += std::ranges::contains(player.state().sounds, Sound::DogTear);
    meals += dogOf(player).sprite() == EnemySprite::DogEat;
    if (dogOf(player).mode == EnemyMode::Eat) EXPECT_LT(glm::distance(dogOf(player).position, player.position()), 4);
  }
  EXPECT_EQ(tears, 1);
  EXPECT_GT(meals, 80);
  EXPECT_EQ(dogOf(player).mode, EnemyMode::Patrol);
}

TEST_F(DogTest, OnlyWeaponsHurtIt) {
  const auto strike = [&](WeaponKind weapon, i32 mask = richardMask) {
    auto player = meet(22, {.weapon = weapon});
    player.setInvulnerable(true);
    player.wearMask(mask);
    player.step({.look = ahead, .attackHeld = true, .attackPressed = true});
    for (i32 tick = 0; tick < 6 && !dogOf(player).corpse; ++tick) player.step({.look = ahead});
    return player;
  };
  const auto punched = strike(WeaponKind::None);
  EXPECT_FALSE(dogOf(punched).corpse);
  EXPECT_FALSE(dogOf(punched).knockedOut);
  EXPECT_EQ(dogOf(strike(WeaponKind::None, tonyMask)).corpse, EnemySprite::DogBlunt);
  const auto beaten = strike(WeaponKind::Bat);
  EXPECT_EQ(dogOf(beaten).corpse, EnemySprite::DogBlunt);
  EXPECT_EQ(beaten.score().points(), 400) << "200 points, and 200 times 1 for the boldness, because the dog has not noticed him yet";
  EXPECT_EQ(dogOf(strike(WeaponKind::Knife)).corpse, EnemySprite::DogCut);
  const auto pierced = strike(WeaponKind::Cue);
  EXPECT_EQ(dogOf(pierced).corpse, EnemySprite::DogBlunt);
  EXPECT_EQ(pierced.inventory().weapon, WeaponKind::Cue) << "A cue breaks on people only";
}

TEST_F(DogTest, BulletsKillItButThrownWeaponsPass) {
  auto shooter = meet(90, {.weapon = WeaponKind::Rifle, .ammo = 24});
  shooter.setInvulnerable(true);
  for (i32 tick = 0; tick < 10 && !dogOf(shooter).corpse; ++tick) shooter.step({.look = ahead, .attackHeld = true, .attackPressed = tick == 0});
  EXPECT_EQ(dogOf(shooter).corpse, EnemySprite::DogShot);
  EXPECT_EQ(shooter.score().points(), 520) << "100 points, 20 for the bullet, and 200 times 2 for the boldness, because the dog attacks";
  EXPECT_EQ(shooter.score().summary(0).feats, std::vector{Feat{Feat::Kind::Exposure}});

  auto thrower = meet(90, {.weapon = WeaponKind::Knife});
  thrower.setInvulnerable(true);
  thrower.step({.look = ahead, .secondaryPressed = true, .secondaryHeld = true});
  for (i32 tick = 0; tick < 30; ++tick) thrower.step({.look = ahead, .secondaryReleased = tick == 0});
  EXPECT_FALSE(dogOf(thrower).corpse);
  EXPECT_FALSE(dogOf(thrower).knockedOut);
}

TEST_F(DogTest, CannotBeGrabbed) {
  auto player = meet(18, {});
  player.setInvulnerable(true);
  player.step({.look = ahead, .executePressed = true});
  EXPECT_FALSE(player.executing());
}

TEST_F(DogTest, NoticesThePlayerOnItsWay) {
  auto state = meet(60).state();
  auto& dog = state.enemies.front();
  dog.mode = EnemyMode::Navigate;
  // The path leads away from a player in plain sight.
  dog.path = {dog.position + glm::vec2(400, 0)};
  dog.pathGoal = dog.path.front();
  dog.checkDelay = 5;
  RoomSession player(room, place, std::move(state));
  player.setInvulnerable(true);
  for (i32 tick = 0; tick < 8; ++tick) player.step({});
  EXPECT_EQ(dogOf(player).mode, EnemyMode::Charge);
}

TEST_F(DogTest, FreesAHumanShield) {
  auto state = meet(120).state();
  auto& body = state.enemies[1];
  body = spawnEnemy({EnemyKind::Unarmed, place + glm::vec2(8, 0), 0}, state.random);
  body.knockedOut = true;
  body.recovery = 600;
  RoomSession player(room, place, std::move(state), {.weapon = WeaponKind::Pistol, .ammo = 13});
  player.step({.executePressed = true});
  ASSERT_TRUE(player.shielded());
  for (i32 tick = 0; tick < 120 && !player.dead(); ++tick) player.step({});
  ASSERT_TRUE(player.dead());
  EXPECT_TRUE(player.state().enemies[1].knockedOut);
  EXPECT_FALSE(player.state().enemies[1].corpse);
}

}
}
