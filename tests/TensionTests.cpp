#include "MissionBot.hpp"
#include "scene/Bomb.hpp"
#include "scene/Shop.hpp"

namespace oh::test {
namespace {

constexpr auto entrance = "rmHouse5Downstairs.room";
constexpr auto upstairs = "rmHouse5Upstairs.room";

usize count(const Room& room, EnemyKind kind) {
  return static_cast<usize>(std::ranges::count(room.enemies, kind, &EnemySpawn::kind));
}

class BombTest : public GameTest {
protected:
  void SetUp() override {
    GameTest::SetUp();
    if (!IsSkipped()) room = loadRoom(rooms / upstairs);
  }

  // Nobody else is upstairs.
  RoomSession at(glm::vec2 place, PlayerInventory inventory = {}, f32 facing = 0) const {
    return {room, place, movementSession(room, place).state(), inventory, facing};
  }

  // Shoots at the door in the north from the billiard room.
  RoomSession blast() const {
    auto shooter = at({144, 70}, {.weapon = WeaponKind::Shotgun, .ammo = 6}, 270);
    shooter.step({.look = glm::vec2(0, 60), .attackHeld = true, .attackPressed = true});
    for (i32 tick = 0; tick < 30 && !findScene<BombScene>(shooter.state().scenes)->blast; ++tick) shooter.step({.look = glm::vec2(0, 60)});
    return shooter;
  }

  Room room;
};

TEST_F(GameTest, BombHouseHasItsDogItsGuardsAndItsTraps) {
  const auto lower = loadRoom(rooms / entrance);
  ASSERT_EQ(lower.id, RoomId::BombHouseEntrance);
  EXPECT_EQ(chapterOf(lower.id), Chapter::Tension);
  EXPECT_EQ(count(lower, EnemyKind::Gunman), 5u);
  EXPECT_EQ(count(lower, EnemyKind::Guard), 2u);
  EXPECT_EQ(count(lower, EnemyKind::Sentry), 1u);
  EXPECT_EQ(count(lower, EnemyKind::Stationary), 4u);
  EXPECT_EQ(count(lower, EnemyKind::Mobile), 2u);
  EXPECT_EQ(count(lower, EnemyKind::Dog), 1u);
  EXPECT_EQ(lower.randomWeapons.size(), 2u);
  ASSERT_TRUE(lower.car);
  EXPECT_EQ(lower.car->destination.filename(), "rmScore.room");

  const auto upper = loadRoom(rooms / upstairs);
  ASSERT_EQ(upper.id, RoomId::BombHouseFloor);
  EXPECT_EQ(upper.enemies.size(), 10u);
  EXPECT_EQ(count(upper, EnemyKind::Ambusher), 2u);
  EXPECT_TRUE(std::ranges::any_of(upper.enemies, [](const auto& enemy) { return enemy.kind == EnemyKind::Sentry && enemy.weapon == WeaponKind::Shotgun; }));
  EXPECT_EQ(std::ranges::count(upper.doors, true, &DoorDefinition::trapped), 2);
  EXPECT_TRUE(findArt<BombArt>(upper.scenes));
  ASSERT_TRUE(upper.token);
  EXPECT_EQ(upper.token->letter, chapterInfo(Chapter::Tension).letter);
}

// As in the project of version 1.1, which the GMX project does not follow here.
TEST_F(GameTest, BombHouseHasItsFurnitureInOrder) {
  const auto upper = loadRoom(rooms / upstairs);
  // Their creation code sets the direction by mistake, and not the angle as on the floor below. All of them stood sideways.
  const auto chairs = furnitureDraws(upper, "sprDiningChair_");
  EXPECT_EQ(chairs.size(), 8u);
  for (const auto& chair : chairs) EXPECT_EQ(chair.rotation, chair.position.y < 460 ? 270 : 90) << "Its back is away from the table";

  const auto lower = loadRoom(rooms / entrance);
  std::vector<std::pair<f32, f32>> turned;
  for (const auto& table : furnitureDraws(lower, "sprBarTable_")) {
    if (table.rotation != 0) turned.emplace_back(table.position.x, table.rotation);
  }
  std::ranges::sort(turned);
  EXPECT_EQ(turned, (std::vector{std::pair(340.0F, -90.0F), std::pair(432.0F, 90.0F)})) << "They stand on two sides of the shaft";
  // This is a repair of the GMX project. The tap was in the middle of the room, and in all other houses it is at the wall.
  const auto baths = furnitureDraws(lower, "sprJacuzzi_");
  ASSERT_EQ(baths.size(), 1u);
  EXPECT_EQ(baths.front().rotation, -90);
}

TEST_F(BombTest, AShotAtTheDoorSetsItOffFromASafeDistance) {
  auto player = blast();
  ASSERT_TRUE(findScene<BombScene>(player.state().scenes)->blast);
  EXPECT_TRUE(std::ranges::contains(player.state().sounds, Sound::Explosion));
  EXPECT_FALSE(player.dead());
  EXPECT_NEAR(player.musicVolume(), 0.1F, 0.001F);
  EXPECT_GT(player.state().effects.shake, 20);
  for (usize index = 0; index < room.doors.size(); ++index) EXPECT_EQ(player.doors()[index].destroyed, room.doors[index].trapped);
  i32 explosions = 1;
  for (i32 tick = 0; tick < 400; ++tick) {
    player.step({});
    explosions += std::ranges::contains(player.state().sounds, Sound::Explosion);
    std::vector<SpriteDraw> draws;
    player.appendRoomDraws(draws, false);
    ASSERT_FALSE(draws.empty());
  }
  EXPECT_EQ(explosions, 1);
  EXPECT_FLOAT_EQ(player.musicVolume(), 1);
  // Nothing closes the doorway any more.
  for (i32 tick = 0; tick < 60; ++tick) player.step({.movement = {0, 1}});
  EXPECT_GT(player.position().y, 200);
  EXPECT_FALSE(player.dead());
}

TEST_F(BombTest, KillsWhoeverOpensTheDoor) {
  auto player = at({144, 130}, {.weapon = WeaponKind::Bat});
  for (i32 tick = 0; tick < 40 && !player.dead(); ++tick) player.step({.movement = {0, 1}});
  ASSERT_TRUE(player.dead());
  EXPECT_TRUE(findScene<BombScene>(player.state().scenes)->blast);
  std::vector<SpriteDraw> draws;
  player.appendEnemyDraws(draws);
  EXPECT_TRUE(std::ranges::any_of(draws, [](const auto& draw) { return draw.texture.filename().string().starts_with("sprPDeadExploded_"); }));
  const auto before = player.position();
  for (i32 tick = 0; tick < 60; ++tick) player.step({});
  EXPECT_LT(player.position().y, before.y - 20) << "The blast throws him back";
}

TEST_F(BombTest, KillsWhoeverExecutesSomebodyInTheDoorway) {
  // The door in the north has its hinge at (160, 165) and reaches to x = 128. A head 28 pixels in front of the player moves
  // it. The second man lies along the wall: the player himself is out of the flames there, but the head is not.
  for (const auto& [place, direction] : {std::pair{glm::vec2(144, 140), 270.0F}, std::pair{glm::vec2(186, 152), 180.0F}}) {
    SCOPED_TRACE(place.x);
    ASSERT_FALSE(overlaps(room, place));
    auto player = overVictim(room, place, direction);
    walk(player, {0, 0}, 10);
    EXPECT_FALSE(findScene<BombScene>(player.state().scenes)->blast) << "Whoever only stands there does not touch the door";
    player.step({.executePressed = true});
    ASSERT_TRUE(player.executing());
    // The push, and then the first move.
    walk(player, {0, 0}, 2);
    EXPECT_TRUE(findScene<BombScene>(player.state().scenes)->blast);
    EXPECT_TRUE(player.dead());
    EXPECT_FALSE(player.executing());
  }

  // With the head away from the door nothing happens.
  auto player = overVictim(room, {144, 130}, 90);
  player.step({.executePressed = true});
  for (i32 tick = 0; tick < 200 && player.executing(); ++tick) player.step({.attackPressed = true});
  EXPECT_FALSE(findScene<BombScene>(player.state().scenes)->blast);
  EXPECT_FALSE(player.dead());
}

TEST_F(BombTest, HidesTheLetter) {
  auto state = blast().state();
  const auto letter = room.token->frames.front().position;
  RoomSession player(room, {144, 120}, std::move(state));
  for (i32 tick = 0; tick < 90 && glm::distance(player.position(), letter) > 4; ++tick) {
    player.step({.movement = player.position().y < 200 ? glm::vec2(0, 1) : letter - player.position()});
  }
  player.step({.secondaryPressed = true, .secondaryHeld = true});
  player.step({.secondaryReleased = true});
  EXPECT_TRUE(player.state().letterTaken);
}

TEST_F(GameTest, TensionLeadsThroughTheBombToTheSecondStore) {
  const GameProgress before{.totalScore = 80'000, .chapters = {{{20'000, 10, true}, {20'000, 10, true}, {20'000, 10, true}, {20'000, 10, true}}},
                            .masks = 0b11111, .mask = tonyMask};
  GameRun run(rooms / entrance, before);
  EXPECT_EQ(run.music(), Music::Paris2);
  MissionBot bot(run);
  walkTo(run, {0, -1}, 420);
  bot.clearFloor();
  bot.go({708, 310});
  bot.leave({0, -1}, RoomId::BombHouseFloor);
  EXPECT_NEAR(run.player().position().x, 676, 16) << "The stairs lie 32 pixels further to the left up here";

  bot.clearFloor();
  EXPECT_EQ(run.player().remainingEnemies(), 2u) << "The barricades protect the ambushers";
  EXPECT_FALSE(run.player().missionDone());
  bot.go({144, 360}, 4'000);
  EXPECT_TRUE(findScene<BombScene>(run.player().state().scenes)->blast);
  auto state = run.player().state();
  RoomSession armed(run.room(), run.player().position(), std::move(state), {.weapon = WeaponKind::Rifle, .ammo = 24}, 0, run.player().score());
  run.setTrial(std::move(armed));
  for (const auto place : {glm::vec2{170, 450}, {170, 510}}) {
    bot.go(place, 600);
    for (i32 tick = 0; tick < 200 && run.player().remainingEnemies() > 0; ++tick) {
      run.setInvulnerable(true);
      const auto& enemies = run.player().state().enemies;
      const auto target = std::ranges::find_if(enemies, [](const auto& enemy) { return !enemy.corpse; });
      run.step({.look = cursorOver(run.player(), target->position), .attackHeld = true});
    }
  }
  ASSERT_EQ(run.player().remainingEnemies(), 0u);
  bot.waitForTheEnd();
  bot.go({676, 360}, 4'000);
  bot.leave({0, 1}, RoomId::BombHouseEntrance);
  EXPECT_NEAR(run.player().position().x, 708, 16);
  EXPECT_EQ(run.player().remainingEnemies(), 0u) << "Nobody comes back to life while the player is upstairs";
  EXPECT_EQ(run.music(), Music::Static);
  bot.go({208, 430}, 3'000);
  bot.finish({0, 1}, Chapter::Tension, 25, RoomId::SecondStore);
}

TEST_F(GameTest, MenInFrontOfTheSecondStoreKillDuringTheTalk) {
  const auto room = loadRoom(rooms / "rmStore2.room");
  using Threat = ShopState::Threat;
  const auto seen = [&](const RoomSession& player, std::string_view sprite) { return !roomDraws(player, sprite).empty(); };
  i32 present = 0;
  for (u32 seed = 0; seed < 40; ++seed) {
    const RoomSession visit(room, room.spawn, std::nullopt, {}, 0, {}, seed);
    present += findScene<ShopScene>(visit.state().scenes)->shop.threat == Threat::Present;
  }
  EXPECT_GT(present, 20);
  EXPECT_LT(present, 40) << "Now and then nobody is there";

  u32 seed = 0;
  while (findScene<ShopScene>(RoomSession(room, room.spawn, std::nullopt, {}, 0, {}, seed).state().scenes)->shop.threat != Threat::Present) ++seed;
  RoomSession player(room, {338, 350}, std::nullopt, {}, 270, {}, seed);
  EXPECT_TRUE(seen(player, "sprETauntBat_"));
  EXPECT_FALSE(seen(player, "sprVictimDead_"));
  player.step({.look = glm::vec2(0, 40), .attackPressed = true});
  ASSERT_TRUE(player.talking());
  EXPECT_TRUE(seen(player, "sprETauntBat_"));
  for (i32 tick = 0; tick < 400 && player.talking(); ++tick) player.step({.attackPressed = true});
  for (i32 tick = 0; tick < 30; ++tick) player.step({});
  EXPECT_FALSE(seen(player, "sprETauntBat_"));
  EXPECT_FALSE(seen(player, "sprETauntPipe_"));
  EXPECT_TRUE(seen(player, "sprVictimDead_"));
  EXPECT_EQ(room.geometry(player.state()).obstacles.size(), room.obstacles.size() - 4) << "Only the victim still lies in the way";
}

}
}
