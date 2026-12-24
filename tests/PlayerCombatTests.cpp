#include "TestSupport.hpp"
#include "scene/Angles.hpp"
#include "scene/EnemyRules.hpp"

namespace oh::test {
namespace {

constexpr std::array meleeWeapons{WeaponKind::None, WeaponKind::Club, WeaponKind::Pipe, WeaponKind::Bat, WeaponKind::Knife};

TEST_F(GameTest, PlayerMeleeHitsAndRespectsCooldown) {
  const auto room = loadRoom(rooms / "rmTrainstationEntrance.room");
  constexpr PlayerInput attack{.attackPressed = true};
  constexpr std::array reloadSteps{20, 19, 22, 25, 10};
  for (usize index = 0; index < meleeWeapons.size(); ++index) {
    const auto weapon = meleeWeapons[index];
    SCOPED_TRACE(static_cast<i32>(weapon));
    auto player = makeCombatTrial(room, CombatTrial::Strike, weapon);
    const auto entry = player;
    EXPECT_FALSE(overlaps(room, player.position())) << "The combat trial starts inside a wall";
    player.step(attack);
    const auto& enemy = player.state().enemies.front();
    EXPECT_TRUE(player.attacking());
    EXPECT_EQ(player.reload(), reloadSteps[index]) << "Wrong GMX cooldown on attack";
    EXPECT_TRUE(player.state().weapons.size() == 1 && player.state().weapons.front().kind == WeaponKind::Club)
        << "A struck enemy did not drop its weapon";
    EXPECT_TRUE(weapon == WeaponKind::None ? enemy.knockedOut && !enemy.corpse : enemy.corpse.has_value())
        << "Fists must stun and an armed strike must kill";
    EXPECT_EQ(player.score().summary(0).kills.points, weapon == WeaponKind::None ? 0 : 200);
    // Nobody hunts the player, so the factor is 1.
    EXPECT_EQ(player.score().summary(0).boldness, weapon == WeaponKind::None ? 200 + 400 : 200);
    EXPECT_TRUE(bodySprite(player).starts_with("sprPAttack"))
        << "The player attack sprite was not drawn";
    player.step(attack);
    EXPECT_EQ(player.state().weapons.size(), 1u) << "A repeated hit duplicated an enemy weapon";
    if (weapon != WeaponKind::None) {
      const RoomSession returned(room, entry.position(), player.state(), player.inventory());
      EXPECT_TRUE(returned.state().enemies.front().corpse == enemy.corpse &&
          returned.inventory().weapon == weapon)
          << "Death or inventory was lost in the room snapshot";
      std::vector<SpriteDraw> sprites;
      returned.appendEnemyDraws(sprites);
      EXPECT_TRUE(std::ranges::any_of(sprites, [](const auto& draw) { return draw.depth == 2; }))
          << "The slain enemy has no corpse at the GMX depth";
    }
  }
}

TEST_F(GameTest, PlayerExecutesKnockedOutEnemies) {
  const auto room = loadRoom(rooms / "rmTrainstationEntrance.room");
  constexpr PlayerInput execute{.executePressed = true};
  for (const auto weapon : meleeWeapons) {
    SCOPED_TRACE(static_cast<i32>(weapon));
    auto finish = makeCombatTrial(room, CombatTrial::Execution, weapon);
    finish.step(execute);
    EXPECT_TRUE(finish.executing() && finish.state().enemies.front().executing) << "Space did not begin an execution";
    const auto position = finish.position();
    EXPECT_FALSE(finish.stairsContact()) << "Room travel was available during an execution";
    for (i32 tick = 0; tick < 150 && finish.executing(); ++tick) {
      PlayerInput input;
      input.movement = {0, 1};
      input.attackPressed = tick % 16 == 0;
      finish.step(input);
      EXPECT_TRUE(glm::distance(finish.position(), position) < 0.1F) << "A player could move during an execution";
      if (tick == 0) {
        std::vector<SpriteDraw> sprites;
        finish.appendPlayerDraws(sprites);
        ASSERT_FALSE(sprites.empty());
        EXPECT_EQ(sprites.back().depth, 0) << "The execution sprites are not drawn at the GMX depth";
      }
    }
    EXPECT_TRUE(!finish.executing() && finish.state().enemies.front().corpse.has_value())
        << "Execution did not leave a body";
    EXPECT_TRUE(finish.inventory().weapon == weapon && finish.reload() > 0)
        << "Execution lost the player's weapon or cooldown";
  }
}

TEST_F(GameTest, BulletsPassAPlayerWhoExecutesSomebody) {
  const auto room = loadRoom(rooms / "rmTrainstationEntrance.room");
  // The same room with a bullet that comes from the right and reaches the place after so many steps.
  const auto shootAt = [&](const RoomSession& session, glm::vec2 place, i32 steps) {
    constexpr f32 distance = 48;
    auto state = session.state();
    const auto muzzle = place + glm::vec2(distance, 0);
    state.bullets.push_back({muzzle, muzzle, muzzle, 180, distance / static_cast<f32>(steps), true});
    return RoomSession(room, session.position(), std::move(state), session.inventory());
  };
  const auto finish = [](RoomSession& player) {
    i32 steps = 0;
    for (; steps < 150 && (steps == 0 || player.executing()); ++steps) player.step({.attackPressed = steps % 16 == 1, .executePressed = steps == 0});
    return steps;
  };
  // Not every bullet kills, but each one leaves a wound.
  const auto hit = [](const RoomSession& player) { return player.dead() || player.wounds() > 0; };

  constexpr std::array trials{std::pair{CombatTrial::Execution, WeaponKind::None}, std::pair{CombatTrial::Execution, WeaponKind::Bat},
                              std::pair{CombatTrial::Execution, WeaponKind::Knife}, std::pair{CombatTrial::Strike, WeaponKind::None}};
  for (const auto [trial, weapon] : trials) {
    const bool throat = trial == CombatTrial::Strike;
    for (u32 seed = 1; seed <= 6; ++seed) {
      SCOPED_TRACE(testing::Message() << (throat ? "throat" : "floor") << ", weapon " << static_cast<i32>(weapon) << ", seed " << seed);
      const auto initial = makeCombatTrial(room, trial, weapon);
      auto state = initial.state();
      state.random.seed(seed);
      if (throat) state.enemies.front().position = initial.position() + glm::vec2(18, 0);
      const RoomSession start(room, initial.position(), std::move(state), initial.inventory());
      auto rehearsal = start;
      const auto length = finish(rehearsal);
      ASSERT_FALSE(rehearsal.executing());
      ASSERT_TRUE(rehearsal.state().enemies.front().corpse);
      const auto place = rehearsal.position();

      // It passes him and flies on.
      auto passed = shootAt(start, place, length / 2);
      EXPECT_EQ(finish(passed), length);
      EXPECT_FALSE(hit(passed));
      ASSERT_EQ(passed.state().bullets.size(), 1u);
      EXPECT_LT(passed.state().bullets.front().position.x, place.x - 32);

      // This one is in the middle of him when the execution ends.
      auto late = shootAt(start, place, length);
      EXPECT_EQ(finish(late), length);
      EXPECT_FALSE(hit(late));
      EXPECT_EQ(late.state().bullets.size(), 1u);
      late.step({});
      EXPECT_TRUE(hit(late)) << "The execution is over";
      EXPECT_TRUE(late.state().bullets.empty());

      // The first bullet again, but he only stands there.
      auto idle = shootAt(start, start.position(), length / 2);
      for (i32 step = 0; step < length; ++step) idle.step({});
      EXPECT_TRUE(hit(idle));
      EXPECT_TRUE(idle.state().bullets.empty());
    }
  }
}

TEST_F(GameTest, PlayerMeleeAndExecutionsRespectDirectionAndWalls) {
  const auto room = loadRoom(rooms / "rmTrainstationEntrance.room");
  PlayerInput attack{.attackPressed = true};
  constexpr PlayerInput execute{.executePressed = true};
  auto miss = makeCombatTrial(room, CombatTrial::Strike, WeaponKind::Bat);
  attack.look = glm::vec2(-80, 0);
  miss.step(attack);
  EXPECT_TRUE(!miss.state().enemies.front().corpse && miss.state().weapons.empty()) << "A backwards attack hit the enemy";
  attack.look.reset();

  auto blockedRoom = room;
  blockedRoom.obstacles.push_back({310, 270, 314, 290});
  blockedRoom.rebuildCollisions();
  auto blocked = makeCombatTrial(blockedRoom, CombatTrial::Strike, WeaponKind::Bat);
  blocked.step(attack);
  EXPECT_FALSE(blocked.state().enemies.front().corpse) << "A melee strike passed through a solid wall";
  auto blockedFinish = makeCombatTrial(blockedRoom, CombatTrial::Execution, WeaponKind::None);
  blockedFinish.step(execute);
  EXPECT_FALSE(blockedFinish.executing()) << "An execution passed through a solid wall";
}

TEST_F(GameTest, PlayerPicksUpExchangesAndDropsWeapons) {
  const auto room = loadRoom(rooms / "rmTrainstationEntrance.room");
  constexpr PlayerInput use{.secondaryReleased = true};
  auto pickup = makeCombatTrial(room, CombatTrial::Pickup, WeaponKind::Pipe);
  pickup.step(use);
  EXPECT_TRUE(pickup.inventory().weapon == WeaponKind::Pipe && pickup.inventory().ammo == 24 &&
      pickup.state().weapons.empty())
      << "Pickup did not transfer the weapon and ammo";
  pickup.step(use);
  EXPECT_TRUE(pickup.inventory().weapon == WeaponKind::None && pickup.state().weapons.size() == 1 &&
      pickup.state().weapons.front().ammo == 24 && pickup.state().weapons.front().speed > 0)
      << "Throw did not transfer the held weapon into a moving object";

  auto exchange = makeCombatTrial(room, CombatTrial::Pickup, WeaponKind::Pipe);
  exchange = RoomSession(room, exchange.position(), exchange.state(), {WeaponKind::Club, 8});
  exchange.step(use);
  EXPECT_TRUE(exchange.inventory().weapon == WeaponKind::Pipe && exchange.state().weapons.size() == 1 &&
      exchange.state().weapons.front().kind == WeaponKind::Club &&
      exchange.state().weapons.front().ammo == 8)
      << "Swapping weapons lost an item or ammo";

  auto drop = makeCombatTrial(room, CombatTrial::Throw, WeaponKind::Bat);
  PlayerInput hold;
  hold.secondaryHeld = true;
  for (i32 i = 0; i < 19; ++i) drop.step(hold);
  EXPECT_EQ(drop.inventory().weapon, WeaponKind::Bat) << "Long press dropped too early";
  drop.step(hold);
  EXPECT_TRUE(drop.inventory().weapon == WeaponKind::None && drop.state().weapons.size() == 1 &&
      drop.state().weapons.front().speed < 3 && drop.state().weapons.front().position.y < drop.position().y)
      << "Long press did not drop the weapon to the side";
  drop.step(use);
  EXPECT_EQ(drop.inventory().weapon, WeaponKind::None) << "Releasing a long press triggered another pickup";
}

TEST_F(GameTest, ThrownWeaponsHitEnemiesAndBounceOffWalls) {
  const auto room = loadRoom(rooms / "rmTrainstationEntrance.room");
  constexpr PlayerInput use{.secondaryReleased = true};
  auto thrown = makeCombatTrial(room, CombatTrial::Throw, WeaponKind::Bat);
  thrown.step(use);
  for (i32 i = 0; i < 15 && !thrown.state().enemies.front().knockedOut; ++i) thrown.step({});
  EXPECT_TRUE(thrown.state().enemies.front().knockedOut && thrown.state().weapons.size() == 2)
      << "The thrown bat did not knock out and disarm the enemy";

  auto blockedRoom = room;
  blockedRoom.obstacles.push_back({349, 265, 353, 295});
  blockedRoom.rebuildCollisions();
  auto blockedThrow = makeCombatTrial(blockedRoom, CombatTrial::Throw, WeaponKind::Bat);
  blockedThrow.step(use);
  for (i32 i = 0; i < 15; ++i) blockedThrow.step({});
  EXPECT_TRUE(!blockedThrow.state().enemies.front().knockedOut && blockedThrow.state().weapons.size() == 1 &&
      blockedThrow.state().weapons.front().position.x < 349)
      << "The weapon passed through a wall";

  auto knifeTrial = makeCombatTrial(room, CombatTrial::Throw, WeaponKind::Knife);
  knifeTrial.step(use);
  for (i32 i = 0; i < 15; ++i) knifeTrial.step({});
  const auto& victim = knifeTrial.state().enemies.front();
  EXPECT_TRUE(victim.knockedOut || victim.corpse) << "A thrown knife missed its target";
  EXPECT_EQ(knifeTrial.state().weapons.size(), victim.corpse ? 1u : 2u) << "Thrown knife impact duplicated a weapon";
}

TEST_F(GameTest, DeathDropsHeldWeaponAndRetryRestoresIt) {
  const auto room = loadRoom(rooms / "rmTrainstationEntrance.room");
  auto attackOnPlayer = makeAiTrial(room, AiTrial::MeleeAttack);
  auto armedPlayer = RoomSession(room, attackOnPlayer.position(), attackOnPlayer.state(), {WeaponKind::Pipe, 12});
  const auto armedEntry = armedPlayer;
  for (i32 i = 0; i < 60 && !armedPlayer.dead(); ++i) armedPlayer.step({});
  EXPECT_TRUE(armedPlayer.dead() && armedPlayer.inventory().weapon == WeaponKind::None &&
      armedPlayer.state().weapons.size() == 1 && armedPlayer.state().weapons.front().ammo == 12)
      << "Dying while armed did not drop exactly one weapon with its ammo";
  armedPlayer = armedEntry;
  EXPECT_TRUE(!armedPlayer.dead() && armedPlayer.inventory().weapon == WeaponKind::Pipe &&
      armedPlayer.state().weapons.empty())
      << "Retry lost or duplicated the weapon";
}

TEST_F(GameTest, LockKeepsTheAimOnAnEnemy) {
  const auto room = loadRoom(rooms / "rmTutorial.room");
  auto state = RoomSession(room, room.spawn).state();
  state.story.reset();
  RoomSession player(room, {273, 190}, std::move(state), {}, 0);
  const auto& enemies = player.state().enemies;
  player.step({.look = cursorOver(player, {200, 200}), .lockPressed = true});
  EXPECT_FALSE(player.lockedEnemy()) << "Nobody stands under the cursor";
  player.step({.look = cursorOver(player, enemies[1].position + glm::vec2(12, 0)), .lockPressed = true});
  ASSERT_EQ(player.lockedEnemy(), 1u);
  EXPECT_EQ(std::ranges::count(player.state().sounds, Sound::Lock), 1);

  // The mouse points down, but the player walks sideways and keeps facing the enemy.
  for (i32 tick = 0; tick < 12; ++tick) player.step({.movement = {-1, 0}, .look = glm::vec2(0, 90)});
  const auto delta = enemies[1].position - player.position();
  const auto expected = glm::degrees(std::atan2(-delta.y, delta.x));
  EXPECT_NEAR(std::remainder(player.facing() - expected, 360.0F), 0, 0.01F);
  const auto facing = player.facing();
  player.aimAt({0, 90});
  EXPECT_FLOAT_EQ(player.facing(), facing) << "Drawing follows the lock as well";

  // The red crosshair lies on the enemy.
  std::vector<SpriteDraw> draws;
  player.appendHudDraws(draws, {480, 270}, glm::vec2(0, 90));
  const auto expectedCursor = viewOffset(player, enemies[1].position) + glm::vec2(240, 135);
  EXPECT_LT(glm::distance(draws.back().position, expectedCursor), 0.01F);
  EXPECT_EQ(draws.back().color, 0xff0000ffU);

  player.step({.look = glm::vec2(0, 90), .lockPressed = true});
  EXPECT_FALSE(player.lockedEnemy());
  EXPECT_EQ(std::ranges::count(player.state().sounds, Sound::Release), 1);
  player.step({.look = glm::vec2(0, 90)});
  EXPECT_LT(std::abs(std::remainder(player.facing() - 270, 360.0F)), 40) << "The mouse aims again";
}

TEST_F(GameTest, ButtonThatBeginsAnExecutionAlsoStrikes) {
  const auto room = loadRoom(rooms / "rmTutorial.room");
  for (const auto weapon : {WeaponKind::None, WeaponKind::Bat}) {
    auto player = overVictim(room, {260, 178}, 0, weapon);
    player.step({.executePressed = true});
    ASSERT_TRUE(player.executing());
    for (i32 tick = 0; tick < 60; ++tick) player.step({});
    EXPECT_TRUE(player.executing()) << "The man waits for the blows";
    // Whoever knows only this one button gets up again too.
    for (i32 tick = 0; tick < 200 && player.executing(); ++tick) player.step({.executePressed = tick % 16 == 0});
    EXPECT_FALSE(player.executing());
    EXPECT_TRUE(player.state().enemies.front().corpse);
  }
}

TEST_F(GameTest, GamepadLocksOnWhoeverIsNearestInThePicture) {
  const auto room = loadRoom(rooms / "rmTutorial.room");
  RoomSession player(room, {260, 178});
  const auto& enemies = player.state().enemies;
  const auto place = enemies[1].position;
  // A mouse has to point at somebody, but nobody can do that with a stick.
  const auto beside = place + glm::vec2(0, 45);
  player.step({.look = cursorOver(player, beside), .lockPressed = true});
  EXPECT_FALSE(player.lockedEnemy());
  player.step({.look = cursorOver(player, beside), .lockPressed = true, .pad = PadBrand::Xbox});
  ASSERT_TRUE(player.lockedEnemy());
  const auto locked = enemies[*player.lockedEnemy()].position;
  for (const auto& enemy : enemies) EXPECT_LE(glm::distance(locked, beside), glm::distance(enemy.position, beside) + 2);
  player.step({.look = cursorOver(player, beside), .lockPressed = true, .pad = PadBrand::Xbox});
  EXPECT_FALSE(player.lockedEnemy()) << "The next click lets him go";

  // The view is so small that it shows nobody.
  player.step({.look = cursorOver(player, beside), .lockPressed = true, .view = {4, 4}, .pad = PadBrand::Xbox});
  EXPECT_FALSE(player.lockedEnemy()) << "He does not turn to somebody whom he does not see";
}

TEST_F(GameTest, LockEndsWithItsEnemyAndIgnoresTheHobo) {
  const auto room = loadRoom(rooms / "rmTutorial.room");
  auto state = RoomSession(room, room.spawn).state();
  state.story.reset();
  RoomSession player(room, {273, 200}, std::move(state), {.weapon = WeaponKind::Shotgun, .ammo = 6}, 270);
  const auto target = player.state().enemies[2].position;
  player.step({.look = cursorOver(player, target), .lockPressed = true});
  ASSERT_EQ(player.lockedEnemy(), 2u);
  i32 released = 0;
  for (i32 tick = 0; tick < 200 && player.lockedEnemy(); ++tick) {
    player.step({.look = glm::vec2(0, -90), .attackHeld = true});
    released += static_cast<i32>(std::ranges::count(player.state().sounds, Sound::Release));
  }
  EXPECT_TRUE(player.state().enemies[2].corpse) << "The locked shots hit although the mouse points away";
  EXPECT_FALSE(player.lockedEnemy());
  EXPECT_EQ(released, 1);

  GameRun alley(rooms / "rmAlley.room");
  startTrial(alley, RunTrial::Alley);
  alley.step({.attackPressed = true});
  for (i32 tick = 0; tick < 12; ++tick) alley.step({});
  finishConversation(alley);
  const auto hobo = alley.player().state().enemies.front().position;
  alley.step({.look = cursorOver(alley.player(), hobo), .lockPressed = true});
  EXPECT_FALSE(alley.player().lockedEnemy());
}

TEST_F(GameTest, AttackWithoutAPointerGoesToTheNearestEnemyInSight) {
  const auto room = loadRoom(rooms / "rmTutorial.room");
  auto state = RoomSession(room, room.spawn).state();
  state.story.reset();
  RoomSession player(room, {273, 200}, std::move(state), {.weapon = WeaponKind::Shotgun, .ammo = 6}, 270);
  const auto& enemies = player.state().enemies;
  player.step({.movement = {-1, 0}});
  EXPECT_FALSE(player.assistedEnemy()) << "A mouse aims by itself";

  // He still looks where he walks, and the crosshair lies on the enemy that a shot would go to.
  player.step({.movement = {-1, 0}, .assist = true});
  ASSERT_TRUE(player.assistedEnemy());
  const auto target = *player.assistedEnemy();
  const auto place = enemies[target].position;
  EXPECT_TRUE(combatLineClear(room, player.state(), player.position(), place));
  for (usize index = 0; index < enemies.size(); ++index) {
    if (index == target || !lockTarget(enemies[index]) || !combatLineClear(room, player.state(), player.position(), enemies[index].position)) continue;
    EXPECT_GT(glm::distance(player.position(), enemies[index].position) + 90, glm::distance(player.position(), place)) << "Enemy " << index << " is much nearer";
  }
  EXPECT_NEAR(std::remainder(player.facing() - 180, 360.0F), 0, 0.01F);
  std::vector<SpriteDraw> draws;
  player.appendHudDraws(draws, {480, 270}, std::nullopt);
  EXPECT_LT(glm::distance(draws.back().position, viewOffset(player, place) + glm::vec2(240, 135)), 0.01F);
  EXPECT_EQ(draws.back().color, 0xffffffffU) << "Only a lock is red";

  // The shot turns him at once, so the first one already goes to the enemy. He stays turned while he walks the other way.
  player.step({.movement = {-1, 0}, .attackPressed = true, .assist = true});
  EXPECT_EQ(player.inventory().ammo, 5);
  EXPECT_NEAR(std::remainder(player.facing() - directionOf(place - player.position()), 360.0F), 0, 2.0F);
  for (i32 tick = 0; tick < 200 && !enemies[target].corpse; ++tick) player.step({.movement = {-1, 0}, .attackHeld = true, .assist = true});
  EXPECT_TRUE(enemies[target].corpse) << "The shots hit although nothing pointed at him";

  // A finger that aims counts more than the nearest enemy.
  player.step({.look = glm::vec2(0, 90), .attackHeld = true, .assist = true});
  EXPECT_LT(std::abs(std::remainder(player.facing() - 270, 360.0F)), 40);
}

TEST_F(GameTest, AttackWithoutAPointerIgnoresAnEnemyBehindAWall) {
  auto room = loadRoom(rooms / "rmTrainstationEntrance.room");
  auto open = makeCombatTrial(room, CombatTrial::Strike, WeaponKind::Bat);
  open.step({.assist = true});
  EXPECT_EQ(open.assistedEnemy(), 0u);
  room.obstacles.push_back({310, 270, 314, 290});
  room.rebuildCollisions();
  auto blocked = makeCombatTrial(room, CombatTrial::Strike, WeaponKind::Bat);
  blocked.step({.assist = true});
  EXPECT_FALSE(blocked.assistedEnemy());
}

TEST_F(GameTest, TapLocksTheAimOnTheEnemyUnderTheFinger) {
  const auto room = loadRoom(rooms / "rmTutorial.room");
  auto state = RoomSession(room, room.spawn).state();
  state.story.reset();
  RoomSession player(room, {273, 190}, std::move(state), {}, 0);
  const auto& enemies = player.state().enemies;
  // The view looks ahead of the player, so the place of a finger comes from the camera.
  for (i32 tick = 0; tick < 30; ++tick) player.step({.movement = {0, 1}, .assist = true});
  player.step({.assist = true, .tap = viewOffset(player, enemies[1].position) + glm::vec2(60, 60)});
  EXPECT_FALSE(player.lockedEnemy()) << "Nobody stands under the finger";
  player.step({.assist = true, .tap = viewOffset(player, enemies[1].position)});
  ASSERT_EQ(player.lockedEnemy(), 1u);
  EXPECT_EQ(std::ranges::count(player.state().sounds, Sound::Lock), 1);
  EXPECT_FALSE(player.assistedEnemy()) << "The lock aims now";
  player.step({.assist = true, .tap = viewOffset(player, enemies[1].position) + glm::vec2(60, 60)});
  EXPECT_EQ(player.lockedEnemy(), 1u) << "A tap beside everybody keeps the lock";
  player.step({.assist = true, .tap = viewOffset(player, enemies[1].position)});
  EXPECT_FALSE(player.lockedEnemy());
  EXPECT_EQ(std::ranges::count(player.state().sounds, Sound::Release), 1);
}

TEST_F(GameTest, SpaceKillsAnEnemyOnHisFeet) {
  const auto room = loadRoom(rooms / "rmTrainstationEntrance.room");
  for (const auto inventory : {PlayerInventory{}, PlayerInventory{.weapon = WeaponKind::Bat}, PlayerInventory{.weapon = WeaponKind::Rifle, .ammo = 9}}) {
    SCOPED_TRACE(static_cast<i32>(inventory.weapon));
    const auto trial = makeCombatTrial(room, CombatTrial::Strike, WeaponKind::None);
    auto state = trial.state();
    state.enemies.front().position = trial.position() + glm::vec2(18, 0);
    RoomSession player(room, trial.position(), std::move(state), inventory);
    player.step({.executePressed = true});
    ASSERT_TRUE(player.executing());
    EXPECT_TRUE(player.inventory().unarmed()) << "Both hands are needed";
    EXPECT_EQ(player.state().weapons.size(), inventory.weapon == WeaponKind::None ? 1u : 2u);
    EXPECT_EQ(bodySprite(player), "sprPAttackThroat_0");
    i32 ticks = 0;
    for (; ticks < 100 && player.executing(); ++ticks) player.step({});
    EXPECT_NEAR(ticks, 41, 1);
    EXPECT_EQ(player.state().enemies.front().corpse, EnemySprite::BackThroat);
    EXPECT_EQ(player.score().summary(0).kills.points, 200);
    EXPECT_TRUE(std::ranges::contains(player.score().summary(0).feats, Feat{Feat::Kind::Execution}));
  }

  // Too far away, behind a wall, or with the case in his hands.
  const auto trial = makeCombatTrial(room, CombatTrial::Strike, WeaponKind::None);
  auto far = trial.state();
  far.enemies.front().position = trial.position() + glm::vec2(40, 0);
  RoomSession reaching(room, trial.position(), far);
  reaching.step({.executePressed = true});
  EXPECT_FALSE(reaching.executing());
  auto near = trial.state();
  near.enemies.front().position = trial.position() + glm::vec2(18, 0);
  RoomSession carrier(room, trial.position(), near, {.briefcase = true});
  carrier.step({.executePressed = true});
  EXPECT_FALSE(carrier.executing());
}

TEST_F(GameTest, BodyThatFliesIntoADoorPushesItOpenAndStaysOnItsSide) {
  const auto room = loadRoom(rooms / "rmTrainstationEntrance.room");
  const auto trial = makeCombatTrial(room, CombatTrial::Strike, WeaponKind::Bat);
  bool tried = false;
  for (usize index = 0; index < room.doors.size() && !tried; ++index) {
    const auto& door = room.doors[index];
    auto state = trial.state();
    if (state.doors[index].locked(door)) continue;
    const auto bounds = enclosingBox(state.doors[index].shape(door));
    const auto middle = bounds.center();
    // From below a door that lies across, or from the right of one that stands upright, straight at it.
    const auto away = door.horizontal ? glm::vec2(0, 1) : glm::vec2(1, 0);
    auto& body = state.enemies.front();
    body.corpse = EnemySprite::BackBlunt;
    body.frame = 0;
    body.position = middle + 40.0F * away;
    body.direction = directionOf(-away);
    body.speed = 3;
    const auto geometry = room.geometry(state);
    const EnemyEnvironment world{room, geometry, state.doors};
    if (!freePosition(world, enemyShape(room, body, body.position)) || !freePosition(world, enemyShape(room, body, middle - 40.0F * away))) continue;
    tried = true;
    RoomSession session(room, trial.position(), std::move(state));
    for (i32 tick = 0; tick < 120; ++tick) session.step({});
    const auto& after = session.state().enemies.front();
    EXPECT_GT(glm::dot(after.position - middle, away), 0) << "The body stays in front of door " << index;
    EXPECT_NE(session.state().doors[index].angle, 0) << "The body pushed door " << index << " open";

    // A weapon that the player throws at the door does the same and bounces off it.
    auto thrown = trial.state();
    thrown.weapons.push_back({.kind = WeaponKind::Bat, .position = middle + 30.0F * away, .direction = directionOf(-away), .speed = 10,
                              .angle = 0, .spin = 1, .scaleY = 1, .ammo = 0});
    RoomSession thrower(room, trial.position(), std::move(thrown));
    for (i32 tick = 0; tick < 30; ++tick) thrower.step({});
    EXPECT_NE(thrower.state().doors[index].angle, 0) << "The weapon pushed door " << index << " open";
    EXPECT_GT(glm::dot(thrower.state().weapons.back().position - middle, away), 0) << "It bounces off";
  }
  EXPECT_TRUE(tried) << "A door with room on both sides";
}

TEST_F(GameTest, WoundedEnemyCrawlsUntilSomebodyEndsIt) {
  const auto room = loadRoom(rooms / "rmTrainstationEntrance.room");
  i32 crawlers = 0;
  i32 cracked = 0;
  std::optional<RoomSession> sample;
  for (u32 seed = 1; seed <= 400; ++seed) {
    const auto trial = makeCombatTrial(room, CombatTrial::Strike, WeaponKind::Bat);
    auto state = trial.state();
    state.random.seed(seed);
    RoomSession player(room, trial.position(), std::move(state), {.weapon = WeaponKind::Bat});
    for (i32 tick = 0; tick < 12; ++tick) player.step({.attackPressed = tick == 0});
    const auto corpse = player.state().enemies.front().corpse;
    ASSERT_TRUE(corpse);
    cracked += corpse == EnemySprite::BackCracked;
    if (corpse != EnemySprite::Crawl) continue;
    ++crawlers;
    if (!sample) sample = player;
  }
  // Two thirds of the blows throw him on his back, and one in eleven of those does not kill.
  EXPECT_GT(crawlers, 10);
  EXPECT_LT(crawlers, 45);
  EXPECT_GT(cracked, 1);
  ASSERT_TRUE(sample);

  auto player = *sample;
  EXPECT_EQ(player.remainingEnemies(), 0u) << "He no longer fights";
  const auto start = player.state().enemies.front().position;
  for (i32 tick = 0; tick < 100; ++tick) player.step({});
  EXPECT_GT(glm::distance(player.state().enemies.front().position, start), 10);
  EXPECT_EQ(player.state().enemies.front().corpse, EnemySprite::Crawl);

  // He turns at a wall, and his turned mask can reach into it where he lies. objECrawl has no collision event, so he
  // crawls on and gets away instead of turning on the spot for good.
  {
    std::optional<glm::vec2> place;
    for (const auto& wall : room.obstacles) {
      if (wall.right - wall.left < 32) continue;
      const glm::vec2 below{(wall.left + wall.right) * 0.5F, wall.bottom + 12};
      const CollisionBox free{below.x - 36, wall.bottom + 1, below.x + 36, wall.bottom + 60};
      if (std::ranges::none_of(room.obstacles, [&](const CollisionBox& other) {
            return other.left < free.right && free.left < other.right && other.top < free.bottom && free.top < other.bottom;
          })) {
        place = below;
        break;
      }
    }
    ASSERT_TRUE(place);
    auto state = player.state();
    auto& crawler = state.enemies.front();
    crawler.position = *place;
    crawler.direction = 90;
    RoomSession walled(room, makeCombatTrial(room, CombatTrial::Strike, WeaponKind::Bat).position(), std::move(state));
    for (i32 tick = 0; tick < 600; ++tick) walled.step({});
    EXPECT_GT(glm::distance(walled.state().enemies.front().position, *place), 10) << "He does not turn on the spot for good";
    EXPECT_GT(walled.state().enemies.front().position.y, place->y - 12) << "He does not crawl into the wall";
  }

  RoomSession hunter(room, player.state().enemies.front().position, player.state(), {.weapon = WeaponKind::Bat});
  EXPECT_TRUE(hunter.reachesCrawler()) << "The finish button lights up over him";
  hunter.step({.executePressed = true});
  ASSERT_TRUE(hunter.executing());
  EXPECT_FALSE(hunter.reachesCrawler());
  EXPECT_EQ(bodySprite(hunter), "sprPAttackSnap_1");
  for (i32 tick = 0; tick < 100 && hunter.executing(); ++tick) hunter.step({});
  EXPECT_EQ(hunter.state().enemies.front().corpse, EnemySprite::FrontSnap);
  EXPECT_TRUE(std::ranges::contains(hunter.score().summary(0).feats, Feat{Feat::Kind::MercyKill}));
  EXPECT_TRUE(hunter.inventory().unarmed());
}

// A body that touches a wall exactly is not in it, so nothing puts the player back after he has cut a throat there.
TEST_F(GameTest, PlayerStaysWhereHeHasCutAThroatBesideAWall) {
  const auto room = loadRoom(rooms / "rmApartment2Upstairs.room");
  for (i32 pixel = 0; pixel <= 8; ++pixel) {
    auto state = RoomSession(room, room.spawn).state();
    for (auto& enemy : state.enemies) enemy.active = false;
    state.weapons.clear();
    const glm::vec2 place{112 + pixel, 184};
    state.enemies.front() = spawnEnemy({EnemyKind::Unarmed, place + glm::vec2(14, 0), 0}, state.random);
    RoomSession player(room, place, std::move(state), {.weapon = WeaponKind::Bat});
    player.step({.look = glm::vec2(40, 0), .executePressed = true});
    ASSERT_TRUE(player.executing());
    const auto there = player.position();
    for (i32 tick = 0; tick < 200 && player.executing(); ++tick) player.step({.look = glm::vec2(40, 0)});
    EXPECT_EQ(player.position(), there);
  }
}

// objPlayerMouse breaks every panel that a blow touches. The boiling pot only wets it.
TEST_F(GameTest, BlowsBreakWindows) {
  const auto room = loadRoom(rooms / "rmApartment2Entrance.room");
  ASSERT_FALSE(room.glass.empty());
  for (const auto weapon : {WeaponKind::None, WeaponKind::Bat, WeaponKind::Knife, WeaponKind::Drill, WeaponKind::BoilingPot}) {
    auto state = RoomSession(room, room.spawn).state();
    for (auto& enemy : state.enemies) enemy.active = false;
    const auto& panel = room.glass.front().bounds;
    const auto out = panel.upright() ? glm::vec2(1, 0) : glm::vec2(0, 1);
    RoomSession player(room, panel.center() - 13.0F * out, std::move(state), {.weapon = weapon}, directionOf(out));
    player.step({.look = 40.0F * out});
    EXPECT_FALSE(player.state().brokenGlass.front());
    for (i32 tick = 0; tick < 20; ++tick) player.step({.look = 40.0F * out, .attackPressed = tick == 0});
    EXPECT_EQ(player.state().brokenGlass.front(), weapon != WeaponKind::BoilingPot) << static_cast<i32>(weapon);
  }
}

}
}
