#include "MissionBot.hpp"

#include "scene/Angles.hpp"

namespace openhotline::test {
namespace {

// One enemy with this weapon stands in front of a player who wears a mask.
class ThiefTest : public MetroTest {
protected:
  void SetUp() override {
    MetroTest::SetUp();
    if (!IsSkipped()) room = loadWalkRoom(rooms / "rmTrainstationEntrance.room");
  }

  WalkSession meet(i32 mask, EnemyState enemy, PlayerInventory inventory = {}, f32 distance = 18) const {
    const auto trial = makeCombatTrial(room, CombatTrial::Strike, WeaponKind::None);
    auto state = trial.state();
    enemy.position = enemy.spawn = trial.position() + glm::vec2(distance, 0);
    state.enemies.front() = std::move(enemy);
    WalkSession player(room, trial.position(), std::move(state), inventory);
    player.wearMask(mask);
    return player;
  }

  static EnemyState somebody(WeaponKind weapon) {
    EnemyState enemy{.kind = isGun(weapon) ? EnemyKind::Sentry : weapon == WeaponKind::None ? EnemyKind::Unarmed : EnemyKind::Stationary};
    enemy.weapon = weapon;
    enemy.ammo = magazine(weapon);
    enemy.mode = EnemyMode::Standby;
    enemy.checkDelay = 1'000;
    return enemy;
  }

  static void cutThroat(WalkSession& player) {
    player.step({.executePressed = true});
    ASSERT_TRUE(player.executing());
    EXPECT_TRUE(player.inventory().unarmed()) << "Both hands are needed";
    for (i32 tick = 0; tick < 100 && player.executing(); ++tick) player.step({});
    EXPECT_EQ(player.state().enemies.front().corpse, EnemySprite::BackThroat);
  }

  WalkRoom room;
};

TEST_F(ThiefTest, WillemKeepsTheWeaponOfHisVictim) {
  for (const auto& [weapon, ammo] : {std::pair{WeaponKind::Rifle, 20}, std::pair{WeaponKind::Shotgun, 6}, std::pair{WeaponKind::DoubleBarrel, 2},
                                     std::pair{WeaponKind::Pistol, 12}, std::pair{WeaponKind::Bat, 0}, std::pair{WeaponKind::Knife, 0}}) {
    SCOPED_TRACE(static_cast<i32>(weapon));
    auto thief = meet(willemMask, somebody(weapon), {.weapon = WeaponKind::Pipe});
    cutThroat(thief);
    EXPECT_EQ(thief.inventory().weapon, weapon);
    EXPECT_EQ(thief.inventory().ammo, ammo);
    ASSERT_EQ(thief.state().weapons.size(), 1u) << "Only his own pipe lies there";
    EXPECT_EQ(thief.state().weapons.front().kind, WeaponKind::Pipe);

    auto other = meet(richardMask, somebody(weapon));
    cutThroat(other);
    EXPECT_TRUE(other.inventory().unarmed());
    ASSERT_EQ(other.state().weapons.size(), 1u);
    EXPECT_EQ(other.state().weapons.front().kind, weapon);
  }
  auto thief = meet(willemMask, somebody(WeaponKind::None));
  cutThroat(thief);
  EXPECT_TRUE(thief.inventory().unarmed()) << "Nothing to steal";
  EXPECT_TRUE(thief.state().weapons.empty());
}

TEST_F(ThiefTest, WillemFindsAWeaponOnAnybodyWhoIdles) {
  EnemyState smoker{.kind = EnemyKind::Smoke};
  smoker.checkDelay = 1'000;
  auto thief = meet(willemMask, smoker);
  cutThroat(thief);
  EXPECT_NE(thief.inventory().weapon, WeaponKind::None);
}

TEST_F(ThiefTest, JakeKillsWithEveryThrow) {
  const auto toss = [&](i32 mask, i32 enemies) {
    auto player = meet(mask, somebody(WeaponKind::Bat), {.weapon = WeaponKind::Pipe}, 40);
    if (enemies == 2) {
      auto state = player.state();
      auto second = state.enemies.front();
      second.position.x += 34;
      state.enemies.push_back(second);
      // The room knows how many enemies it has, so the second one takes the place of another.
      state.enemies.erase(state.enemies.begin() + 1);
      player = WalkSession(room, player.position(), std::move(state), {.weapon = WeaponKind::Pipe});
      player.wearMask(mask);
    }
    for (i32 tick = 0; tick < 60; ++tick) {
      player.step({.look = glm::vec2(60, 0), .secondaryPressed = tick == 0, .secondaryHeld = tick == 0, .secondaryReleased = tick == 1});
    }
    return player;
  };
  const auto plain = toss(richardMask, 1);
  EXPECT_TRUE(plain.state().enemies.front().knockedOut);
  const auto deadly = toss(jakeMask, 1);
  EXPECT_EQ(deadly.state().enemies.front().corpse, EnemySprite::BackBlunt);
  EXPECT_EQ(deadly.score().summary(0).kills.defeated, 1);
  EXPECT_EQ(deadly.score().summary(0).kills.points, 300);

  const auto both = toss(jakeMask, 2);
  EXPECT_TRUE(both.state().enemies[0].corpse);
  EXPECT_TRUE(both.state().enemies[1].corpse) << "The pipe flies on";
}

TEST_F(ThiefTest, BothMasksHaveTheirPictures) {
  for (const auto& [mask, cover] : {std::pair{willemMask, "sprMonkeyMask_"}, std::pair{jakeMask, "sprCobraMask_"}}) {
    const auto& frames = room.maskSlipCovers[static_cast<usize>(mask)];
    ASSERT_EQ(frames.size(), 4u);
    EXPECT_TRUE(frames.front().texture.filename().string().starts_with(cover));
    EXPECT_LT(static_cast<usize>(mask), room.masks.size());
  }
}

class SaunaTest : public MetroTest {
protected:
  void SetUp() override {
    MetroTest::SetUp();
    if (IsSkipped()) return;
    middle = loadWalkRoom(rooms / "rmHouse4Middle.room");
    left = loadWalkRoom(rooms / "rmHouse4Left.room");
    right = loadWalkRoom(rooms / "rmHouse4Right.room");
    upstairs = loadWalkRoom(rooms / "rmHouse4Upstairs.room");
  }

  static usize count(const WalkRoom& room, EnemyKind kind) {
    return static_cast<usize>(std::ranges::count(room.enemies, kind, &EnemySpawn::kind));
  }

  static bool blocked(const WalkRoom& room, glm::vec2 place) {
    return std::ranges::any_of(room.obstacles, [&](const CollisionBox& box) {
      return place.x > box.left && place.x < box.right && place.y > box.top && place.y < box.bottom;
    });
  }

  static bool moves(const WalkRoom& room, std::string_view sprite) {
    return std::ranges::any_of(room.decorations, [&](const Decoration& decoration) {
      return decoration.frameSpeed > 0 && decoration.frames.front().texture.filename().string().starts_with(sprite);
    });
  }

  WalkRoom middle;
  WalkRoom left;
  WalkRoom right;
  WalkRoom upstairs;
};

TEST_F(SaunaTest, HasItsGuardsInFourParts) {
  EXPECT_EQ(middle.enemies.size(), 13u);
  EXPECT_EQ(left.enemies.size(), 17u);
  EXPECT_EQ(right.enemies.size(), 14u);
  EXPECT_EQ(upstairs.enemies.size(), 15u);
  EXPECT_EQ(count(left, EnemyKind::Brute), 1u);
  EXPECT_EQ(count(left, EnemyKind::Dog), 1u);
  EXPECT_EQ(count(right, EnemyKind::Dog), 2u);
  EXPECT_EQ(count(upstairs, EnemyKind::Dog), 1u);
  EXPECT_EQ(middle.stairs.size(), 3u);
  for (const auto* room : {&left, &right, &upstairs}) EXPECT_EQ(room->stairs.size(), 1u);
  ASSERT_TRUE(right.token);
  EXPECT_EQ(right.token->letter, chapterInfo(Chapter::HotAndHeavy).letter);
  EXPECT_EQ(letterMessage(right.token->letter), "\"I\"");
  EXPECT_TRUE(right.navigation.path(right.spawn, right.token->frames.front().position).size() > 0);
}

TEST_F(SaunaTest, FountainsLightsAndWaterMove) {
  for (const auto* sprite : {"sprEnormousFountain_", "sprBossFountain_", "sprSaunaFountain_", "sprChineseLight_", "sprCandleTableBurning_", "sprBuddhaStatue_"}) {
    EXPECT_TRUE(moves(middle, sprite)) << sprite;
  }
  EXPECT_TRUE(moves(left, "sprChineseFishtank_"));
  EXPECT_TRUE(moves(right, "sprSolarium_"));
  EXPECT_TRUE(moves(upstairs, "sprHeater_"));
  EXPECT_TRUE(moves(upstairs, "sprFountain_"));
}

TEST_F(SaunaTest, NobodyWalksThroughTheFountainAndTheCurtains) {
  const glm::vec2 fountain{80, 512};
  EXPECT_TRUE(blocked(middle, fountain));
  EXPECT_TRUE(blocked(middle, {253, 240})) << "The curtain hangs along the wall";
  auto player = movementSession(middle, {160, 512});
  walk(player, {-1, 0}, 60);
  EXPECT_GT(player.position().x, 125);
  // Shots and glances pass over it.
  EXPECT_TRUE(combatLineClear(middle, player.state(), {28, 462}, {140, 570}));
  EXPECT_TRUE(combatLineClear(middle, player.state(), {30, 512}, {140, 512}));
}

TEST_F(SaunaTest, CornerCouchesLeaveTheMiddleOfTheRoomFree) {
  for (const auto corner : {glm::vec2{240, 176}, {240, 225}, {290, 176}, {240, 312}, {290, 312}, {470, 176}, {470, 225}, {425, 176}, {470, 312}, {425, 312}}) {
    EXPECT_TRUE(blocked(left, corner)) << corner.x << ' ' << corner.y;
  }
  for (const auto place : {glm::vec2{275, 225}, {275, 280}, {435, 225}, {435, 280}}) EXPECT_FALSE(blocked(left, place)) << place.x << ' ' << place.y;
}

TEST_F(SaunaTest, EverybodyStandsFreeAndCanBeReached) {
  for (const auto* room : {&middle, &left, &right, &upstairs}) {
    for (const auto& enemy : room->enemies) {
      SCOPED_TRACE(std::string(room->file) + " " + std::to_string(enemy.position.x) + ", " + std::to_string(enemy.position.y));
      EXPECT_FALSE(blocked(*room, enemy.position));
      EXPECT_FALSE(room->navigation.path(room->spawn, enemy.position).empty());
    }
  }
}

// The idle enemies of the other rooms have a test of their own. Here everybody walks or stands with a weapon.
TEST_F(SaunaTest, EverybodyNoticesThePlayer) {
  for (const auto* room : {&middle, &left, &right, &upstairs}) {
    for (usize index = 0; index < room->enemies.size(); ++index) {
      const auto place = room->enemies[index].position;
      SCOPED_TRACE(std::string(room->file) + " " + std::to_string(place.x) + ", " + std::to_string(place.y));
      i32 visible = 0;
      i32 noticed = 0;
      for (f32 angle = 0; angle < 360; angle += 30) {
        const auto spot = place + 40.0F * directionVector(angle);
        if (overlaps(*room, spot)) continue;
        auto state = WalkSession(*room, room->spawn).state();
        for (auto& enemy : state.enemies) enemy.active = false;
        state.enemies[index].active = true;
        if (!combatLineClear(*room, state, place, spot)) continue;
        ++visible;
        WalkSession player(*room, spot, std::move(state));
        player.setInvulnerable(true);
        bool alerted = false;
        for (i32 tick = 0; tick < 60 && !alerted; ++tick) {
          player.step({});
          alerted = player.state().enemies[index].alerted();
        }
        noticed += alerted;
      }
      EXPECT_GT(visible, 1);
      EXPECT_GE(noticed * 10, visible * 8);
    }
  }
}

TEST_F(SaunaTest, NobodyGetsStuckOnHisRound) {
  for (const auto* room : {&middle, &left, &right, &upstairs}) {
    auto state = WalkSession(*room, room->spawn).state();
    // Everybody is alone, and the dogs do not mind the player.
    state.tameDogs = true;
    WalkSession player(*room, {-500, -500}, std::move(state));
    player.setInvulnerable(true);
    std::vector<glm::vec2> before;
    for (i32 tick = 0; tick <= 3'000; ++tick) {
      if (tick % 500 == 0) {
        const auto& enemies = player.state().enemies;
        for (usize index = 0; index < before.size(); ++index) {
          const auto kind = enemies[index].kind;
          if (kind != EnemyKind::Mobile && kind != EnemyKind::Guard && kind != EnemyKind::Dog && kind != EnemyKind::Brute) continue;
          EXPECT_GT(glm::distance(enemies[index].position, before[index]), 0.5F) << room->file << " enemy " << index << " at step " << tick;
        }
        before.clear();
        for (const auto& enemy : enemies) before.push_back(enemy.position);
      }
      player.step({});
    }
  }
}

// The player cannot follow anybody over the stairs while somebody is alive, and he cannot go back through the front door.
TEST_F(SaunaTest, NobodyLeavesTheHouse) {
  for (const auto* room : {&middle, &left, &right, &upstairs}) {
    for (const auto& stairs : room->stairs) {
      const auto locked = std::ranges::count_if(room->doors, [&](const DoorDefinition& door) {
        const auto way = door.draw.position - stairs.arrow.position;
        return door.solid && glm::dot(way, stairs.direction) > 0 && glm::length(way) < 100;
      });
      EXPECT_EQ(locked, 1) << room->file << " to " << stairs.destination;
    }
    std::vector<CollisionBox> ends;
    for (const auto& stairs : room->stairs) ends.push_back(stairs.trigger);
    for (const auto& barrier : room->exitBarriers) ends.push_back(barrier.bounds);
    for (const auto& end : ends) {
      // Somebody walks straight to the way out, and somebody else falls in this direction.
      const auto center = glm::vec2(end.left + end.right, end.top + end.bottom) * 0.5F;
      const bool upright = end.upright();
      for (const auto side : {-1.0F, 1.0F}) {
        const auto out = side * (upright ? glm::vec2(1, 0) : glm::vec2(0, 1));
        for (const bool falls : {false, true}) {
          auto state = WalkSession(*room, room->spawn).state();
          for (auto& enemy : state.enemies) enemy.active = false;
          auto& enemy = state.enemies.front();
          enemy = spawnEnemy({EnemyKind::Guard, center - 22.0F * out, directionOf(out)}, state.random);
          enemy.knockedOut = falls;
          enemy.speed = falls ? 4 : 1;
          enemy.recovery = 400;
          WalkSession player(*room, {-500, -500}, std::move(state));
          for (i32 tick = 0; tick < 300; ++tick) {
            player.step({});
            const auto place = player.state().enemies.front().position;
            ASSERT_LT(glm::dot(place - center, out), 0) << room->file << ' ' << center.x << ' ' << center.y;
          }
        }
      }
    }
  }
}

TEST_F(SaunaTest, SteamFillsTheHotRoomsAndHidesNobodyFromTheEnemies) {
  ASSERT_TRUE(upstairs.steam);
  EXPECT_FALSE(middle.steam || left.steam || right.steam);
  auto player = movementSession(upstairs, {560, 60});
  std::set<std::string> clouds;
  for (i32 tick = 0; tick < 450; ++tick) {
    player.step({});
    const auto steam = roomDraws(player, "sprSaunaSteam_");
    ASSERT_EQ(steam.size(), 2u);
    for (const auto& draw : steam) {
      EXPECT_TRUE(draw.additive);
      EXPECT_EQ(draw.position, glm::vec2(392, 8));
      clouds.insert(draw.texture.filename().string());
    }
    // One cloud fades away while the next one appears, and both together are never brighter than light gray.
    EXPECT_LE((steam[0].color & 0xff) + (steam[1].color & 0xff), 0xc0u);
    EXPECT_GE((steam[0].color & 0xff) + (steam[1].color & 0xff), 0x7eu);
  }
  EXPECT_EQ(clouds.size(), 4u);
}

TEST_F(SaunaTest, ChairFloatsInItsPool) {
  auto player = movementSession(right, {430, 180});
  std::vector<glm::vec2> places;
  for (i32 tick = 0; tick < 3'000; ++tick) {
    player.step({});
    if (tick % 500 != 0) continue;
    const auto chair = roomDraws(player, "sprPoolChair_");
    ASSERT_EQ(chair.size(), 1u);
    EXPECT_GT(chair.front().position.x, 416);
    EXPECT_LT(chair.front().position.x, 455);
    EXPECT_GT(chair.front().position.y, 92);
    EXPECT_LT(chair.front().position.y, 131);
    places.push_back(chair.front().position);
  }
  EXPECT_NE(places.front(), places.back());
}

TEST_F(SaunaTest, DeadManHasTheMaskOfJake) {
  ASSERT_TRUE(left.hiddenMask);
  EXPECT_EQ(left.hiddenMask->mask, jakeMask);
  WalkRun run(rooms / "rmHouse4Left.room");
  auto state = run.player().state();
  for (auto& enemy : state.enemies) enemy.active = false;
  state.weapons.clear();
  run.setTrial(WalkSession(run.room(), {400, 78}, std::move(state)));
  const WalkInput look{.look = glm::vec2(0, -24)};
  run.step(look);
  EXPECT_EQ(roomDraws(run.player(), "sprCobraDead_1").size(), 3u) << "It jumps over its shadow near the player";
  run.step({.look = look.look, .secondaryPressed = true, .secondaryHeld = true});
  run.step({.look = look.look, .secondaryReleased = true});
  EXPECT_TRUE(run.player().state().maskTaken);
  EXPECT_EQ(run.player().hud().bannerText(), "\"Jake\"");
  EXPECT_EQ(roomDraws(run.player(), "sprCobraDead_1").size(), 0u);
  EXPECT_EQ(roomDraws(run.player(), "sprCobraDead_0").size(), 1u) << "The body stays there";
}

}
}
