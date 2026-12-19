#include "TestSupport.hpp"

#include "scene/Angles.hpp"

namespace openhotline::test {
namespace {

constexpr std::array meleeWeapons{WeaponKind::None, WeaponKind::Club, WeaponKind::Pipe, WeaponKind::Bat, WeaponKind::Knife};

TEST_F(MetroTest, PlayerMeleeHitsAndRespectsCooldown) {
  const auto room = loadWalkRoom(rooms / "rmTrainstationEntrance.room");
  constexpr WalkInput attack{.attackPressed = true};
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
    EXPECT_EQ(player.score().summary(0).boldness, weapon == WeaponKind::None ? 200 : 0);
    EXPECT_TRUE(bodySprite(player).starts_with("sprPAttack"))
        << "The player attack sprite was not drawn";
    player.step(attack);
    EXPECT_EQ(player.state().weapons.size(), 1u) << "A repeated hit duplicated an enemy weapon";
    if (weapon != WeaponKind::None) {
      const WalkSession returned(room, entry.position(), player.state(), player.inventory());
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

TEST_F(MetroTest, PlayerExecutesKnockedOutEnemies) {
  const auto room = loadWalkRoom(rooms / "rmTrainstationEntrance.room");
  constexpr WalkInput execute{.executePressed = true};
  for (const auto weapon : meleeWeapons) {
    SCOPED_TRACE(static_cast<i32>(weapon));
    auto finish = makeCombatTrial(room, CombatTrial::Execution, weapon);
    finish.step(execute);
    EXPECT_TRUE(finish.executing() && finish.state().enemies.front().executing) << "Space did not begin an execution";
    const auto position = finish.position();
    EXPECT_FALSE(finish.stairsContact()) << "Room travel was available during an execution";
    for (i32 tick = 0; tick < 150 && finish.executing(); ++tick) {
      WalkInput input;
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

TEST_F(MetroTest, PlayerMeleeAndExecutionsRespectDirectionAndWalls) {
  const auto room = loadWalkRoom(rooms / "rmTrainstationEntrance.room");
  WalkInput attack{.attackPressed = true};
  constexpr WalkInput execute{.executePressed = true};
  auto miss = makeCombatTrial(room, CombatTrial::Strike, WeaponKind::Bat);
  attack.look = glm::vec2(-80, 0);
  miss.step(attack);
  EXPECT_TRUE(!miss.state().enemies.front().corpse && miss.state().weapons.empty()) << "A backwards attack hit the enemy";
  attack.look.reset();

  auto blockedRoom = room;
  blockedRoom.obstacles.push_back({310, 270, 314, 290});
  auto blocked = makeCombatTrial(blockedRoom, CombatTrial::Strike, WeaponKind::Bat);
  blocked.step(attack);
  EXPECT_FALSE(blocked.state().enemies.front().corpse) << "A melee strike passed through a solid wall";
  auto blockedFinish = makeCombatTrial(blockedRoom, CombatTrial::Execution, WeaponKind::None);
  blockedFinish.step(execute);
  EXPECT_FALSE(blockedFinish.executing()) << "An execution passed through a solid wall";
}

TEST_F(MetroTest, PlayerPicksUpExchangesAndDropsWeapons) {
  const auto room = loadWalkRoom(rooms / "rmTrainstationEntrance.room");
  constexpr WalkInput use{.secondaryReleased = true};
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
  exchange = WalkSession(room, exchange.position(), exchange.state(), {WeaponKind::Club, 8});
  exchange.step(use);
  EXPECT_TRUE(exchange.inventory().weapon == WeaponKind::Pipe && exchange.state().weapons.size() == 1 &&
      exchange.state().weapons.front().kind == WeaponKind::Club &&
      exchange.state().weapons.front().ammo == 8)
      << "Swapping weapons lost an item or ammo";

  auto drop = makeCombatTrial(room, CombatTrial::Throw, WeaponKind::Bat);
  WalkInput hold;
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

TEST_F(MetroTest, ThrownWeaponsHitEnemiesAndBounceOffWalls) {
  const auto room = loadWalkRoom(rooms / "rmTrainstationEntrance.room");
  constexpr WalkInput use{.secondaryReleased = true};
  auto thrown = makeCombatTrial(room, CombatTrial::Throw, WeaponKind::Bat);
  thrown.step(use);
  for (i32 i = 0; i < 15 && !thrown.state().enemies.front().knockedOut; ++i) thrown.step({});
  EXPECT_TRUE(thrown.state().enemies.front().knockedOut && thrown.state().weapons.size() == 2)
      << "The thrown bat did not knock out and disarm the enemy";

  auto blockedRoom = room;
  blockedRoom.obstacles.push_back({349, 265, 353, 295});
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

TEST_F(MetroTest, DeathDropsHeldWeaponAndRetryRestoresIt) {
  const auto room = loadWalkRoom(rooms / "rmTrainstationEntrance.room");
  auto attackOnPlayer = makeAiTrial(room, AiTrial::MeleeAttack);
  auto armedPlayer = WalkSession(room, attackOnPlayer.position(), attackOnPlayer.state(), {WeaponKind::Pipe, 12});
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

TEST_F(MetroTest, LockKeepsTheAimOnAnEnemy) {
  const auto room = loadWalkRoom(rooms / "rmTutorial.room");
  auto state = WalkSession(room, room.spawn).state();
  state.story.reset();
  WalkSession player(room, {273, 190}, std::move(state), {}, 0);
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

TEST_F(MetroTest, LockEndsWithItsEnemyAndIgnoresTheHobo) {
  const auto room = loadWalkRoom(rooms / "rmTutorial.room");
  auto state = WalkSession(room, room.spawn).state();
  state.story.reset();
  WalkSession player(room, {273, 200}, std::move(state), {.weapon = WeaponKind::Shotgun, .ammo = 6}, 270);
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

  WalkRun alley(rooms / "rmAlley.room");
  startTrial(alley, RunTrial::Alley);
  alley.step({.attackPressed = true});
  for (i32 tick = 0; tick < 12; ++tick) alley.step({});
  finishConversation(alley);
  const auto hobo = alley.player().state().enemies.front().position;
  alley.step({.look = cursorOver(alley.player(), hobo), .lockPressed = true});
  EXPECT_FALSE(alley.player().lockedEnemy());
}

TEST_F(MetroTest, SpaceKillsAnEnemyOnHisFeet) {
  const auto room = loadWalkRoom(rooms / "rmTrainstationEntrance.room");
  for (const auto inventory : {PlayerInventory{}, PlayerInventory{.weapon = WeaponKind::Bat}, PlayerInventory{.weapon = WeaponKind::Rifle, .ammo = 9}}) {
    SCOPED_TRACE(static_cast<i32>(inventory.weapon));
    const auto trial = makeCombatTrial(room, CombatTrial::Strike, WeaponKind::None);
    auto state = trial.state();
    state.enemies.front().position = trial.position() + glm::vec2(18, 0);
    WalkSession player(room, trial.position(), std::move(state), inventory);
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
  WalkSession reaching(room, trial.position(), far);
  reaching.step({.executePressed = true});
  EXPECT_FALSE(reaching.executing());
  auto near = trial.state();
  near.enemies.front().position = trial.position() + glm::vec2(18, 0);
  WalkSession carrier(room, trial.position(), near, {.briefcase = true});
  carrier.step({.executePressed = true});
  EXPECT_FALSE(carrier.executing());
}

TEST_F(MetroTest, WoundedEnemyCrawlsUntilSomebodyEndsIt) {
  const auto room = loadWalkRoom(rooms / "rmTrainstationEntrance.room");
  i32 crawlers = 0;
  i32 cracked = 0;
  std::optional<WalkSession> sample;
  for (u32 seed = 1; seed <= 400; ++seed) {
    const auto trial = makeCombatTrial(room, CombatTrial::Strike, WeaponKind::Bat);
    auto state = trial.state();
    state.random.seed(seed);
    WalkSession player(room, trial.position(), std::move(state), {.weapon = WeaponKind::Bat});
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

  WalkSession hunter(room, player.state().enemies.front().position, player.state(), {.weapon = WeaponKind::Bat});
  hunter.step({.executePressed = true});
  ASSERT_TRUE(hunter.executing());
  EXPECT_EQ(bodySprite(hunter), "sprPAttackSnap_1");
  for (i32 tick = 0; tick < 100 && hunter.executing(); ++tick) hunter.step({});
  EXPECT_EQ(hunter.state().enemies.front().corpse, EnemySprite::FrontSnap);
  EXPECT_TRUE(std::ranges::contains(hunter.score().summary(0).feats, Feat{Feat::Kind::MercyKill}));
  EXPECT_TRUE(hunter.inventory().unarmed());
}

// A body that touches a wall exactly is not in it, so nothing puts the player back after he has cut a throat there.
TEST_F(MetroTest, PlayerStaysWhereHeHasCutAThroatBesideAWall) {
  const auto room = loadWalkRoom(rooms / "rmApartment2Upstairs.room");
  for (i32 pixel = 0; pixel <= 8; ++pixel) {
    auto state = WalkSession(room, room.spawn).state();
    for (auto& enemy : state.enemies) enemy.active = false;
    state.weapons.clear();
    const glm::vec2 place{112 + pixel, 184};
    state.enemies.front() = spawnEnemy({EnemyKind::Unarmed, place + glm::vec2(14, 0), 0}, state.random);
    WalkSession player(room, place, std::move(state), {.weapon = WeaponKind::Bat});
    player.step({.look = glm::vec2(40, 0), .executePressed = true});
    ASSERT_TRUE(player.executing());
    const auto there = player.position();
    for (i32 tick = 0; tick < 200 && player.executing(); ++tick) player.step({.look = glm::vec2(40, 0)});
    EXPECT_EQ(player.position(), there);
  }
}

// objPlayerMouse breaks every panel that a blow touches. The boiling pot only wets it.
TEST_F(MetroTest, BlowsBreakWindows) {
  const auto room = loadWalkRoom(rooms / "rmApartment2Entrance.room");
  ASSERT_FALSE(room.glass.empty());
  for (const auto weapon : {WeaponKind::None, WeaponKind::Bat, WeaponKind::Knife, WeaponKind::Drill, WeaponKind::BoilingPot}) {
    auto state = WalkSession(room, room.spawn).state();
    for (auto& enemy : state.enemies) enemy.active = false;
    const auto& panel = room.glass.front().bounds;
    const auto out = panel.upright() ? glm::vec2(1, 0) : glm::vec2(0, 1);
    WalkSession player(room, panel.center() - 13.0F * out, std::move(state), {.weapon = weapon}, directionOf(out));
    player.step({.look = 40.0F * out});
    EXPECT_FALSE(player.state().brokenGlass.front());
    for (i32 tick = 0; tick < 20; ++tick) player.step({.look = 40.0F * out, .attackPressed = tick == 0});
    EXPECT_EQ(player.state().brokenGlass.front(), weapon != WeaponKind::BoilingPot) << static_cast<i32>(weapon);
  }
}

}
}
