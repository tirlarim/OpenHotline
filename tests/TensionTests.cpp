#include "TestSupport.hpp"

namespace openhotline::test {
namespace {

constexpr auto entrance = "rmHouse5Downstairs.room";
constexpr auto upstairs = "rmHouse5Upstairs.room";

usize count(const WalkRoom& room, EnemyKind kind) {
  return static_cast<usize>(std::ranges::count(room.enemies, kind, &EnemySpawn::kind));
}

class BombTest : public MetroTest {
protected:
  void SetUp() override {
    MetroTest::SetUp();
    if (!IsSkipped()) room = loadWalkRoom(rooms / upstairs);
  }

  // Nobody else is upstairs.
  WalkSession at(glm::vec2 place, PlayerInventory inventory = {}, f32 facing = 0) const {
    return {room, place, movementSession(room, place).state(), inventory, facing};
  }

  // Shoots at the door in the north from the billiard room.
  WalkSession blast() const {
    auto shooter = at({144, 70}, {.weapon = WeaponKind::Shotgun, .ammo = 6}, 270);
    shooter.step({.look = glm::vec2(0, 60), .attackHeld = true, .attackPressed = true});
    for (i32 tick = 0; tick < 30 && !shooter.state().bomb; ++tick) shooter.step({.look = glm::vec2(0, 60)});
    return shooter;
  }

  WalkRoom room;
};

TEST_F(MetroTest, BombHouseHasItsDogItsGuardsAndItsTraps) {
  const auto lower = loadWalkRoom(rooms / entrance);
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

  const auto upper = loadWalkRoom(rooms / upstairs);
  ASSERT_EQ(upper.id, RoomId::BombHouseFloor);
  EXPECT_EQ(upper.enemies.size(), 10u);
  EXPECT_EQ(count(upper, EnemyKind::Ambusher), 2u);
  EXPECT_TRUE(std::ranges::any_of(upper.enemies, [](const auto& enemy) { return enemy.kind == EnemyKind::Sentry && enemy.weapon == WeaponKind::Shotgun; }));
  EXPECT_EQ(std::ranges::count(upper.doors, true, &DoorDefinition::trapped), 2);
  EXPECT_TRUE(upper.bomb);
  ASSERT_TRUE(upper.token);
  EXPECT_EQ(upper.token->letter, chapterInfo(Chapter::Tension).letter);
}

TEST_F(BombTest, AShotAtTheDoorSetsItOffFromASafeDistance) {
  auto player = blast();
  ASSERT_TRUE(player.state().bomb);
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
  EXPECT_TRUE(player.state().bomb);
  std::vector<SpriteDraw> draws;
  player.appendEnemyDraws(draws);
  EXPECT_TRUE(std::ranges::any_of(draws, [](const auto& draw) { return draw.texture.filename().string().starts_with("sprPDeadExploded_"); }));
  const auto before = player.position();
  for (i32 tick = 0; tick < 60; ++tick) player.step({});
  EXPECT_LT(player.position().y, before.y - 20) << "The blast throws him back";
}

TEST_F(BombTest, HidesTheLetter) {
  auto state = blast().state();
  const auto letter = room.token->frames.front().position;
  WalkSession player(room, {144, 120}, std::move(state));
  for (i32 tick = 0; tick < 90 && glm::distance(player.position(), letter) > 4; ++tick) {
    player.step({.movement = player.position().y < 200 ? glm::vec2(0, 1) : letter - player.position()});
  }
  player.step({.secondaryPressed = true, .secondaryHeld = true});
  player.step({.secondaryReleased = true});
  EXPECT_TRUE(player.state().letterTaken);
}

TEST_F(MetroTest, TensionLeadsThroughTheBombToTheSecondStore) {
  const GameProgress before{.totalScore = 80'000, .chapters = {{{20'000, 10, true}, {20'000, 10, true}, {20'000, 10, true}, {20'000, 10, true}}},
                            .masks = 0b11111, .mask = tonyMask};
  WalkRun run(rooms / entrance, before);
  EXPECT_EQ(run.music(), Music::Paris2);
  const auto toward = [&](glm::vec2 target) {
    const auto& player = run.player();
    const auto path = run.room().geometry(player.state()).navigation.path(player.position(), target);
    return (path.empty() ? target : path.front()) - player.position();
  };
  const auto go = [&](glm::vec2 target, i32 steps) {
    for (i32 tick = 0; tick < steps && glm::distance(run.player().position(), target) > 6; ++tick) {
      run.setInvulnerable(true);
      run.step({.movement = toward(target)});
    }
    EXPECT_LE(glm::distance(run.player().position(), target), 6);
  };
  const auto clearFloor = [&] {
    for (i32 tick = 0; tick < 30'000; ++tick) {
      run.setInvulnerable(true);
      const auto& player = run.player();
      const EnemyState* target = nullptr;
      f32 nearest = 0;
      for (const auto& enemy : player.state().enemies) {
        if (!enemy.active || enemy.kind == EnemyKind::Ambusher || (enemy.corpse && *enemy.corpse != EnemySprite::Crawl)) continue;
        const auto path = run.room().geometry(player.state()).navigation.path(player.position(), enemy.position);
        const auto distance = static_cast<f32>(path.size()) * 1'000 + glm::distance(enemy.position, player.position());
        if (target && distance >= nearest) continue;
        target = &enemy;
        nearest = distance;
      }
      if (!target) return;
      run.step({.movement = toward(target->position), .look = cursorOver(player, target->position), .attackHeld = true,
                .attackPressed = tick % 20 == 0, .executePressed = target->knockedOut && tick % 10 == 0});
    }
    FAIL() << run.player().remainingEnemies() << " enemies are left";
  };
  walkTo(run, {0, -1}, 420);
  clearFloor();
  go({708, 310}, 3'000);
  for (i32 tick = 0; tick < 300 && run.room().id == RoomId::BombHouseEntrance; ++tick) run.step({.movement = {0, -1}});
  ASSERT_EQ(run.room().id, RoomId::BombHouseFloor);
  EXPECT_NEAR(run.player().position().x, 676, 16) << "The stairs lie 32 pixels further to the left up here";

  clearFloor();
  EXPECT_EQ(run.player().remainingEnemies(), 2u) << "The barricades protect the ambushers";
  EXPECT_FALSE(run.player().missionDone());
  go({144, 360}, 4'000);
  EXPECT_TRUE(run.player().state().bomb);
  auto state = run.player().state();
  WalkSession armed(run.room(), run.player().position(), std::move(state), {.weapon = WeaponKind::Rifle, .ammo = 24}, 0, run.player().score());
  run.setTrial(std::move(armed));
  for (const auto place : {glm::vec2{170, 450}, {170, 510}}) {
    go(place, 600);
    for (i32 tick = 0; tick < 200 && run.player().remainingEnemies() > 0; ++tick) {
      run.setInvulnerable(true);
      const auto& enemies = run.player().state().enemies;
      const auto target = std::ranges::find_if(enemies, [](const auto& enemy) { return !enemy.corpse; });
      run.step({.look = cursorOver(run.player(), target->position), .attackHeld = true});
    }
  }
  ASSERT_EQ(run.player().remainingEnemies(), 0u);
  for (i32 tick = 0; tick < 300 && !run.player().missionDone(); ++tick) run.step({});
  ASSERT_TRUE(run.player().missionDone());
  go({676, 360}, 4'000);
  for (i32 tick = 0; tick < 300 && run.room().id == RoomId::BombHouseFloor; ++tick) run.step({.movement = {0, 1}});
  ASSERT_EQ(run.room().id, RoomId::BombHouseEntrance);
  EXPECT_NEAR(run.player().position().x, 708, 16);
  EXPECT_EQ(run.player().remainingEnemies(), 0u) << "Nobody comes back to life while the player is upstairs";
  EXPECT_EQ(run.music(), Music::Static);
  go({208, 430}, 3'000);
  for (i32 tick = 0; tick < 900 && !run.results(); ++tick) run.step({.movement = {0, 1}});
  ASSERT_TRUE(run.results());
  EXPECT_EQ(run.results()->summary.chapter, Chapter::Tension);
  EXPECT_EQ(run.results()->summary.kills.defeated, 25);
  for (i32 tick = 0; tick < 6'000 && run.results(); ++tick) run.step({.attackPressed = tick % 2 == 0});
  EXPECT_EQ(run.room().id, RoomId::SecondStore);
}

TEST_F(MetroTest, MenInFrontOfTheSecondStoreKillDuringTheTalk) {
  const auto room = loadWalkRoom(rooms / "rmStore2.room");
  using Threat = StoryState::Threat;
  const auto seen = [&](const WalkSession& player, std::string_view sprite) { return !roomDraws(player, sprite).empty(); };
  i32 present = 0;
  for (u32 seed = 0; seed < 40; ++seed) {
    const WalkSession visit(room, room.spawn, std::nullopt, {}, 0, {}, seed);
    present += visit.state().story->threat == Threat::Present;
  }
  EXPECT_GT(present, 20);
  EXPECT_LT(present, 40) << "Now and then nobody is there";

  u32 seed = 0;
  while (WalkSession(room, room.spawn, std::nullopt, {}, 0, {}, seed).state().story->threat != Threat::Present) ++seed;
  WalkSession player(room, {338, 350}, std::nullopt, {}, 270, {}, seed);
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
