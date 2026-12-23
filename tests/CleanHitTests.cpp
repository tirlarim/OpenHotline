#include "MissionBot.hpp"
#include "scene/EnemyRules.hpp"
#include "scene/Ledge.hpp"
#include <fmt/format.h>

namespace oh::test {
namespace {

class HotelToolTest : public GameTest {
protected:
  void SetUp() override {
    GameTest::SetUp();
    if (!IsSkipped()) station = loadRoom(rooms / "rmTrainstationEntrance.room");
  }

  RoomSession holding(PlayerInventory inventory, CombatTrial kind) const {
    const auto trial = makeCombatTrial(station, kind, WeaponKind::None);
    return {station, trial.position(), trial.state(), inventory, trial.facing()};
  }

  Room station;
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

// They flew through every wall, so halves of bodies lay outside of the house.
TEST_F(GameTest, CutOffPiecesStayInTheirRoom) {
  const auto room = loadRoom(rooms / "rmArcadeUpstairs.room");
  auto state = RoomSession(room, room.spawn).state();
  const EnemyEnvironment world{room, room.geometry(state), state.doors};
  constexpr CollisionBox body{-8, -8, 8, 8};
  const auto ground = room.ground();
  i32 bounces = 0;
  for (f32 y = ground.top + 8; y < ground.bottom; y += 24) {
    for (f32 x = ground.left + 8; x < ground.right; x += 24) {
      const glm::vec2 place{x, y};
      if (!freePosition(world, collisionShape(body, place))) continue;
      for (f32 direction = 0; direction < 360; direction += 45) {
        EffectState effects;
        for (i32 frame = 0; frame < 3; ++frame) {
          ASSERT_TRUE(cutOff(effects, frame, place, direction));
          auto& piece = effects.stains.back();
          piece.position = piece.previous = pieceStart(world, place, piece.position);
        }
        ejectShell(effects, EffectSprite::PistolShell, place, direction);
        std::vector<glm::vec2> last(4, place);
        for (i32 tick = 0; tick < 60; ++tick) {
          const auto direct = effects.stains[0].direction;
          stepEffects(effects, room.effectArt);
          stopPieces(world, effects);
          bounces += effects.stains[0].direction != direct ? 1 : 0;
          for (usize index = 0; index < last.size(); ++index) {
            const auto now = effects.stains[index].position;
            const auto middle = (last[index] + now) * 0.5F;
            ASSERT_TRUE(clearOfWalls(world, collisionShape(CollisionBox{-1, -1, 1, 1}, now))) << place.x << ' ' << place.y << " to " << direction;
            ASSERT_TRUE(clearOfWalls(world, collisionShape(CollisionBox{-1, -1, 1, 1}, middle)));
            last[index] = now;
          }
        }
        for (usize index = 0; index < last.size(); ++index) EXPECT_EQ(effects.stains[index].speed, 0);
      }
    }
  }
  EXPECT_GT(bounces, 100);
}

TEST_F(GameTest, GeorgeLooksTwiceAsFar) {
  const auto room = loadRoom(rooms / "rmTrainstationEntrance.room");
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

class HotelTest : public GameTest {
protected:
  void SetUp() override {
    GameTest::SetUp();
    if (IsSkipped()) return;
    lower = loadRoom(rooms / "rmHotelEntrance.room");
    upper = loadRoom(rooms / "rmHotelSuite.room");
  }

  static usize count(const Room& room, EnemyKind kind) {
    return static_cast<usize>(std::ranges::count(room.enemies, kind, &EnemySpawn::kind));
  }

  // The player in a room where only one enemy is left, at this offset from him.
  static RoomSession meet(const Room& room, EnemyKind kind, glm::vec2 offset, PlayerInventory inventory) {
    auto state = RoomSession(room, room.spawn).state();
    glm::vec2 place{};
    for (auto& enemy : state.enemies) {
      enemy.active = enemy.kind == kind && place == glm::vec2(0);
      if (enemy.active) place = enemy.position;
    }
    return {room, place + offset, std::move(state), inventory};
  }

  static const EnemyState& only(const RoomSession& player) {
    return *std::ranges::find(player.state().enemies, true, &EnemyState::active);
  }

  Room lower;
  Room upper;
};

TEST_F(HotelTest, HasStaffGuestsAndGuards) {
  ASSERT_EQ(lower.id, RoomId::HotelEntrance);
  EXPECT_EQ(lower.enemies.size(), 9u);
  EXPECT_EQ(count(lower, EnemyKind::Waiter), 4u);
  EXPECT_EQ(std::ranges::count(lower.enemies, true, &EnemySpawn::tray), 2);
  EXPECT_EQ(count(lower, EnemyKind::EatingGuest), 1u);
  EXPECT_EQ(count(lower, EnemyKind::CallingGuest), 1u);
  EXPECT_EQ(lower.elevators.size(), 2u);
  EXPECT_TRUE(std::ranges::contains(lower.weapons, WeaponKind::Uzi, &WeaponDrop::kind));

  ASSERT_EQ(upper.id, RoomId::HotelSuite);
  EXPECT_EQ(upper.enemies.size(), 8u);
  EXPECT_EQ(count(upper, EnemyKind::Doorman), 2u);
  EXPECT_EQ(count(upper, EnemyKind::ToiletGuest), 1u);
  EXPECT_TRUE(std::ranges::contains(upper.weapons, WeaponKind::SubmachineGun, &WeaponDrop::kind));
  ASSERT_TRUE(upper.token);
  EXPECT_EQ(upper.token->letter, chapterInfo(Chapter::CleanHit).letter);
  EXPECT_TRUE(findArt<HotelArt>(upper.scenes)->ledge && findArt<HotelArt>(upper.scenes)->axeCase && findArt<HotelArt>(upper.scenes)->janitor);
  for (const auto& enemy : upper.enemies) {
    if (enemy.kind == EnemyKind::Doorman) EXPECT_EQ(enemy.direction, 90);
  }
}

TEST_F(HotelTest, EveryTableWithoutWeaponsHasFlowers) {
  i32 decorated = 0;
  i32 bare = 0;
  for (const auto& table : furnitureDraws(lower, "sprRestaurantTable_")) {
    SCOPED_TRACE(std::to_string(table.position.x) + ", " + std::to_string(table.position.y));
    const bool armed = std::ranges::any_of(lower.weapons, [&](const WeaponDrop& weapon) {
      const auto place = weapon.position - table.position;
      return place.x >= 0 && place.y >= 0 && place.x < static_cast<f32>(table.source.width) && place.y < static_cast<f32>(table.source.height);
    });
    EXPECT_EQ(table.texture == "sprRestaurantTable_0", armed);
    ++(armed ? bare : decorated);
  }
  EXPECT_EQ(decorated, 8);
  EXPECT_EQ(bare, 1) << "The table in the office has four guns on it";
}

TEST_F(HotelTest, WaiterDropsHisTrayAndDrawsAnUzi) {
  auto player = meet(lower, EnemyKind::Waiter, {0, 60}, {});
  player.setInvulnerable(true);
  EXPECT_EQ(only(player).sprite(), EnemySprite::WaiterBottle);
  bool heard = false;
  for (i32 tick = 0; tick < 60 && !heard; ++tick) {
    player.step({});
    heard = std::ranges::contains(player.state().sounds, Sound::Uzi);
  }
  EXPECT_TRUE(heard);
  EXPECT_EQ(only(player).sprite(), EnemySprite::WaiterGun);
  EXPECT_EQ(std::ranges::count(player.state().effects.stains, EffectSprite::Bottle, &Effect::sprite), 1);
  // A bat does not stop him, but one bullet does.
  const auto aim = [&] { return cursorOver(player, only(player).position); };
  auto fighter = meet(lower, EnemyKind::Waiter, {0, 20}, {.weapon = WeaponKind::Bat});
  fighter.setInvulnerable(true);
  for (i32 tick = 0; tick < 40; ++tick) fighter.step({.look = cursorOver(fighter, only(fighter).position), .attackPressed = tick % 10 == 0});
  EXPECT_FALSE(only(fighter).corpse);
  player = RoomSession(lower, player.position(), player.state(), {.weapon = WeaponKind::Pistol, .ammo = 13});
  player.setInvulnerable(true);
  for (i32 tick = 0; tick < 60 && !only(player).corpse; ++tick) player.step({.look = aim(), .attackPressed = tick % 12 == 0});
  EXPECT_EQ(only(player).corpse, EnemySprite::WaiterRifle);
  EXPECT_EQ(player.inventory().ammo, 12);
  EXPECT_EQ(std::ranges::count(player.state().weapons, WeaponKind::Uzi, &WeaponDrop::kind), 2);
}

TEST_F(HotelTest, GuestsGiveUpAndDieOfBullets) {
  for (const auto& [kind, offset, dead] : {std::tuple{EnemyKind::EatingGuest, glm::vec2(0, -50), EnemySprite::EatingDead},
                                           std::tuple{EnemyKind::CallingGuest, glm::vec2(60, 50), EnemySprite::CallingDead}}) {
    auto player = meet(lower, kind, offset, {.weapon = WeaponKind::Pistol, .ammo = 13});
    for (i32 tick = 0; tick < 40; ++tick) player.step({});
    EXPECT_EQ(only(player).mode, EnemyMode::Surrender);
    for (i32 tick = 0; tick < 60 && !only(player).corpse; ++tick) player.step({.look = cursorOver(player, only(player).position), .attackPressed = tick % 12 == 0});
    EXPECT_EQ(only(player).corpse, dead);
    EXPECT_EQ(player.score().summary(0).kills.defeated, 1);
  }
}

TEST_F(HotelTest, AxeFromTheCaseKillsTheGuestOnTheToilet) {
  auto state = RoomSession(upper, upper.spawn).state();
  for (auto& enemy : state.enemies) enemy.active = false;
  RoomSession finder(upper, {320, 334}, std::move(state));
  for (i32 tick = 0; tick < 30 && !findScene<HotelScene>(finder.state().scenes)->hotel.axeTaken; ++tick) finder.step({.movement = {1, 0}});
  ASSERT_TRUE(findScene<HotelScene>(finder.state().scenes)->hotel.axeTaken);
  finder.step({.secondaryPressed = true, .secondaryHeld = true});
  finder.step({.secondaryReleased = true});
  EXPECT_EQ(finder.inventory().weapon, WeaponKind::Axe);

  auto player = meet(upper, EnemyKind::ToiletGuest, {26, 0}, {.weapon = WeaponKind::Axe});
  for (i32 tick = 0; tick < 60 && !only(player).corpse; ++tick) player.step({.look = cursorOver(player, only(player).position), .attackPressed = tick % 35 == 0});
  EXPECT_EQ(only(player).corpse, EnemySprite::ToiletBeheaded);
  EXPECT_EQ(std::ranges::count(player.state().effects.stains, EffectSprite::Head, &Effect::sprite), 1);
  EXPECT_EQ(player.score().summary(0).kills.defeated, 1);
}

TEST_F(HotelTest, WindowLeadsOverTheLedgeToTheBalcony) {
  auto state = RoomSession(upper, upper.spawn).state();
  for (auto& enemy : state.enemies) enemy.active = enemy.kind == EnemyKind::ToiletGuest;
  RoomSession player(upper, {464, 272}, std::move(state), {.weapon = WeaponKind::Bat});
  player.setWounds(1);
  player.step({.attackPressed = true});
  ASSERT_TRUE(findScene<HotelScene>(player.state().scenes)->walk);
  EXPECT_TRUE(player.inventory().unarmed());
  EXPECT_TRUE(bodySprite(player).starts_with("sprPClimbWindow_"));
  for (i32 tick = 0; tick < 100; ++tick) player.step({.movement = {0, 1}});
  EXPECT_TRUE(bodySprite(player).starts_with("sprPWalkLedge_"));
  bool met = false;
  for (i32 tick = 0; tick < 600 && findScene<HotelScene>(player.state().scenes)->walk; ++tick) {
    player.step({.movement = {0, 1}, .attackPressed = player.talking() && tick % 20 == 0});
    met |= player.talking();
  }
  EXPECT_TRUE(met) << "The janitor behind the other window sees him";
  ASSERT_FALSE(findScene<HotelScene>(player.state().scenes)->walk);
  EXPECT_EQ(player.position(), glm::vec2(504, 498));
  EXPECT_EQ(player.wounds(), 0) << "He can survive a bullet again";
  player.step({.movement = {0, 1}});
  EXPECT_GT(player.position().y, 498);
  EXPECT_FALSE(player.dead());
}

TEST_F(HotelTest, ElevatorStaysShutUntilEverybodyIsDead) {
  auto state = RoomSession(lower, lower.spawn).state();
  for (auto& enemy : state.enemies) enemy.active = enemy.kind == EnemyKind::CallingGuest;
  RoomSession player(lower, {432, 120}, std::move(state));
  for (i32 tick = 0; tick < 60; ++tick) player.step({.movement = {0, -1}});
  EXPECT_GT(player.position().y, 100);
  EXPECT_FALSE(player.ride());
  state = player.state();
  for (auto& enemy : state.enemies) enemy.active = false;
  player = RoomSession(lower, player.position(), std::move(state));
  for (i32 tick = 0; tick < 200 && !player.ride(); ++tick) player.step({.movement = {0, tick < 40 ? -1.0F : 0.0F}});
  ASSERT_TRUE(player.ride());
  EXPECT_EQ(player.ride()->destination.filename(), "rmHotelSuite.room");
}

TEST_F(HotelTest, CleanHitLeadsThroughBothFloorsToTheVideoStore) {
  const GameProgress before{.totalScore = 100'000, .masks = 0b1111111, .mask = tonyMask};
  GameRun run(rooms / "rmHotelEntrance.room", before);
  EXPECT_EQ(run.music(), Music::Hotline);
  MissionBot bot(run);
  walkTo(run, {0, -1}, 330);
  auto state = run.player().state();
  run.setTrial(RoomSession(run.room(), run.player().position(), std::move(state), {.weapon = WeaponKind::Rifle, .ammo = 1'000'000}));
  bot.clearFloor();
  const auto ride = [&](glm::vec2 front, RoomId next) {
    bot.go(front);
    for (i32 tick = 0; tick < 300 && run.room().id != next; ++tick) run.step({.movement = {0, tick < 30 ? -1.0F : 0.0F}});
    ASSERT_EQ(run.room().id, next);
  };
  ride({432, 124}, RoomId::HotelSuite);
  EXPECT_LT(glm::distance(run.player().position(), glm::vec2(208, 32)), 3);
  // The door opens after a while.
  for (i32 tick = 0; tick < 140; ++tick) run.step({.movement = {0, tick > 100 ? 1.0F : 0.0F}});
  EXPECT_GT(run.player().position().y, 60);
  bot.clearFloor();
  bot.waitForTheEnd();
  ride({304, 92}, RoomId::HotelEntrance);
  EXPECT_EQ(run.player().remainingEnemies(), 0u);
  EXPECT_LT(glm::distance(run.player().position(), glm::vec2(528, 64)), 3);
  for (i32 tick = 0; tick < 140; ++tick) run.step({.movement = {0, tick > 100 ? 1.0F : 0.0F}});
  EXPECT_EQ(run.room().id, RoomId::HotelEntrance) << "The elevator does not go up again";
  bot.go({480, 330});
  bot.finish({0, 1}, Chapter::CleanHit, 17, RoomId::SecondVideoStore);
}

}
}
