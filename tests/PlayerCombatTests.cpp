#include "TestSupport.hpp"

namespace openhotline::test {
namespace {

constexpr std::array meleeWeapons{WeaponKind::None, WeaponKind::Club, WeaponKind::Pipe, WeaponKind::Bat, WeaponKind::Knife};

TEST_F(MetroTest, PlayerMeleeHitsAndRespectsCooldown) {
  const auto room = loadWalkRoom(rooms / "rmTrainstationEntrance.room.gmx");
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
    std::vector<SpriteDraw> sprites;
    player.appendPlayerDraws(sprites);
    ASSERT_FALSE(sprites.empty());
    EXPECT_TRUE(sprites.back().texture.filename().string().starts_with("sprPAttack"))
        << "The player attack sprite was not drawn";
    player.step(attack);
    EXPECT_EQ(player.state().weapons.size(), 1u) << "A repeated hit duplicated an enemy weapon";
    if (weapon != WeaponKind::None) {
      const WalkSession returned(room, entry.position(), player.state(), player.inventory());
      EXPECT_TRUE(returned.state().enemies.front().corpse == enemy.corpse &&
          returned.inventory().weapon == weapon)
          << "Death or inventory was lost in the room snapshot";
      sprites.clear();
      returned.appendEnemyDraws(sprites);
      EXPECT_TRUE(std::ranges::any_of(sprites, [](const auto& draw) { return draw.depth == 2; }))
          << "The slain enemy has no corpse at the GMX depth";
    }
  }
}

TEST_F(MetroTest, PlayerExecutesKnockedOutEnemies) {
  const auto room = loadWalkRoom(rooms / "rmTrainstationEntrance.room.gmx");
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
  const auto room = loadWalkRoom(rooms / "rmTrainstationEntrance.room.gmx");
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
  const auto room = loadWalkRoom(rooms / "rmTrainstationEntrance.room.gmx");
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
  const auto room = loadWalkRoom(rooms / "rmTrainstationEntrance.room.gmx");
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
  const auto room = loadWalkRoom(rooms / "rmTrainstationEntrance.room.gmx");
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

}
}
