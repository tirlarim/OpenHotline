#include "MissionBot.hpp"

#include "scene/Hatch.hpp"

#include <fmt/format.h>

namespace oh::test {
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

usize count(const WalkRoom& room, EnemyKind kind) {
  return static_cast<usize>(std::ranges::count(room.enemies, kind, &EnemySpawn::kind));
}

TEST_F(MetroTest, HouseHasItsDogsAndItsGuards) {
  const auto lower = loadWalkRoom(rooms / "rmHouse2Downstairs.room");
  ASSERT_EQ(lower.id, RoomId::HouseEntrance);
  EXPECT_EQ(chapterOf(lower.id), Chapter::FullHouse);
  EXPECT_EQ(lower.enemies.size(), 13u);
  EXPECT_EQ(count(lower, EnemyKind::Dog), 2u);
  EXPECT_EQ(lower.randomWeapons.size(), 4u);
  EXPECT_TRUE(std::ranges::contains(lower.weapons, WeaponKind::Crowbar, &WeaponDrop::kind));
  ASSERT_TRUE(lower.token);
  EXPECT_EQ(lower.token->letter, chapterInfo(Chapter::FullHouse).letter);
  ASSERT_TRUE(findArt<HatchArt>(lower.scenes));

  const auto upper = loadWalkRoom(rooms / "rmHouse2Upstairs.room");
  ASSERT_EQ(upper.id, RoomId::HouseFloor);
  EXPECT_EQ(upper.enemies.size(), 12u);
  EXPECT_TRUE(std::ranges::contains(upper.weapons, WeaponKind::Pan, &WeaponDrop::kind));
  std::mt19937 random;
  const auto armed = [&](const EnemySpawn& enemy) {
    return enemy.kind == EnemyKind::Guard && spawnEnemy(enemy, random).weapon == WeaponKind::Shotgun;
  };
  EXPECT_EQ(std::ranges::count_if(upper.enemies, armed), 1);
}

class ManholeTest : public MetroTest {
protected:
  void SetUp() override {
    MetroTest::SetUp();
    if (!IsSkipped()) house = loadWalkRoom(rooms / "rmHouse2Downstairs.room");
  }

  // Walks into the manhole from the right.
  WalkSession push(WeaponKind weapon, bool done) const {
    WalkSession player(house, {590, 532}, movementSession(house, {590, 532}).state(), {.weapon = weapon}, 180);
    if (done) player.finishMission();
    for (i32 tick = 0; tick < 60; ++tick) player.step({.movement = {-1, 0}});
    return player;
  }

  WalkRoom house;
};

TEST_F(ManholeTest, OpensOnlyForACrowbarAfterTheMission) {
  EXPECT_FALSE(findScene<HatchScene>(push(WeaponKind::Crowbar, false).state().scenes)->hatch.opening);
  EXPECT_FALSE(findScene<HatchScene>(push(WeaponKind::Bat, true).state().scenes)->hatch.opening);
  auto player = push(WeaponKind::Crowbar, true);
  ASSERT_TRUE(findScene<HatchScene>(player.state().scenes)->hatch.opening);
  EXPECT_TRUE(bodySprite(player).starts_with("sprPOpenSewer_"));
  player.aimAt({0, -60});
  EXPECT_FLOAT_EQ(player.facing(), 90) << "The mouse does not turn him between two steps";
  bool heard = false;
  for (i32 tick = 0; tick < 300 && !player.climbs(); ++tick) {
    player.step({.movement = {1, 0}, .attackHeld = true});
    heard |= std::ranges::contains(player.state().sounds, Sound::Manhole);
  }
  EXPECT_TRUE(heard);
  ASSERT_TRUE(player.climbs());
  player.aimAt({-60, 0});
  EXPECT_FLOAT_EQ(player.facing(), 0);
  EXPECT_TRUE(findScene<HatchScene>(player.state().scenes)->hatch.open);
  EXPECT_TRUE(bodySprite(player).starts_with("sprPlayerClimbDown_"));
  EXPECT_TRUE(player.inventory().unarmed());
  EXPECT_TRUE(std::ranges::contains(player.state().weapons, WeaponKind::Crowbar, &WeaponDrop::kind));
}

TEST_F(MetroTest, FullHouseLeadsThroughTheSewerToThePizzaShop) {
  const GameProgress before{.totalScore = 100'000, .chapters = {{{20'000, 10, true}, {20'000, 10, true}, {20'000, 10, true}, {20'000, 10, true}, {20'000, 10, true}}},
                            .masks = 0b111111, .mask = tonyMask};
  WalkRun run(rooms / "rmHouse2Downstairs.room", before);
  EXPECT_EQ(run.music(), Music::Crystals);
  MissionBot bot(run);
  walkTo(run, {0, 1}, 130);
  bot.clearFloor();
  bot.go({354, 100});
  walkTo(run, {0, -1}, 40);
  bot.leave({-1, 0}, RoomId::HouseFloor);
  bot.clearFloor();
  bot.waitForTheEnd();
  bot.go({258, 40});
  bot.leave({1, 0}, RoomId::HouseEntrance);
  EXPECT_EQ(run.player().remainingEnemies(), 0u);
  EXPECT_EQ(run.music(), Music::Static);

  // Out of the front door, around the house and into the sewer.
  auto state = run.player().state();
  run.setTrial(WalkSession(run.room(), run.player().position(), std::move(state), {.weapon = WeaponKind::Crowbar}, 0, run.player().score()));
  for (const auto place : {glm::vec2{112, 80}, {24, 80}, {16, 570}, {600, 570}, {600, 532}}) bot.go(place);
  for (i32 tick = 0; tick < 600 && run.room().id == RoomId::HouseEntrance; ++tick) run.step({.movement = {-1, 0}});
  ASSERT_EQ(run.room().id, RoomId::Sewer);
  EXPECT_TRUE(run.player().masked());
  EXPECT_TRUE(run.player().inventory().unarmed());
  EXPECT_EQ(run.music(), Music::Static);
  for (i32 tick = 0; tick < 60; ++tick) run.step({.movement = {1, 0}});
  EXPECT_EQ(run.room().id, RoomId::Sewer) << "The ladder waits for the man";
  walkTo(run, {-1, 0}, 148);
  for (i32 tick = 0; tick < 30 && !run.player().talking(); ++tick) run.step({.movement = {-1, 0}});
  ASSERT_TRUE(run.player().talking());
  finishConversation(run);
  for (i32 tick = 0; tick < 60; ++tick) run.step({});
  // The mask lies behind him.
  walkTo(run, {0, 1}, 66);
  walkTo(run, {-1, 0}, 88);
  const auto mask = run.room().hiddenMasks.front().head.position;
  for (i32 tick = 0; tick < 60 && glm::distance(run.player().position(), mask) > 16; ++tick) run.step({.movement = {0, -1}, .look = cursorOver(run.player(), mask)});
  run.step({.look = cursorOver(run.player(), mask), .secondaryPressed = true});
  EXPECT_TRUE(run.player().state().masksTaken.test(jonesMask));
  walkTo(run, {0, 1}, 66);
  walkTo(run, {1, 0}, 180);
  walkTo(run, {0, -1}, 48);
  for (i32 tick = 0; tick < 300 && run.room().id == RoomId::Sewer; ++tick) run.step({.movement = {1, 0}});
  ASSERT_EQ(run.room().id, RoomId::HouseEntrance);
  EXPECT_LT(glm::distance(run.player().position(), glm::vec2(580, 528)), 12);
  EXPECT_TRUE(run.player().missionDone());
  EXPECT_EQ(run.player().remainingEnemies(), 0u);
  for (const auto place : {glm::vec2{600, 570}, {16, 570}, {24, 80}, {112, 76}}) bot.go(place);
  EXPECT_EQ(run.room().id, RoomId::HouseEntrance) << "He does not climb down again";
  bot.finish({0, -1}, Chapter::FullHouse, 25, RoomId::SecondPizzaShop);
}

}
}
