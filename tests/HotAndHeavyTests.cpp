#include "MissionBot.hpp"
#include "scene/Angles.hpp"
#include "scene/Home.hpp"
#include "scene/Shop.hpp"

namespace oh::test {
namespace {

// One enemy with this weapon stands in front of a player who wears a mask.
class ThiefTest : public GameTest {
protected:
  void SetUp() override {
    GameTest::SetUp();
    if (!IsSkipped()) room = loadRoom(rooms / "rmTrainstationEntrance.room");
  }

  RoomSession meet(i32 mask, EnemyState enemy, PlayerInventory inventory = {}, f32 distance = 18) const {
    const auto trial = makeCombatTrial(room, CombatTrial::Strike, WeaponKind::None);
    auto state = trial.state();
    enemy.position = enemy.spawn = trial.position() + glm::vec2(distance, 0);
    state.enemies.front() = std::move(enemy);
    RoomSession player(room, trial.position(), std::move(state), inventory);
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

  static void cutThroat(RoomSession& player) {
    player.step({.executePressed = true});
    ASSERT_TRUE(player.executing());
    EXPECT_TRUE(player.inventory().unarmed()) << "Both hands are needed";
    for (i32 tick = 0; tick < 100 && player.executing(); ++tick) player.step({});
    EXPECT_EQ(player.state().enemies.front().corpse, EnemySprite::BackThroat);
  }

  Room room;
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
      player = RoomSession(room, player.position(), std::move(state), {.weapon = WeaponKind::Pipe});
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

TEST_F(ThiefTest, JakeLeavesAnIdleManTheWeaponOfHisRoom) {
  // scrEnemyDieMelee arms an idle man with a melee weapon at the entrance of the station and with a shotgun or a rifle
  // elsewhere. Idle men have no rounds, so in GMX that gun falls empty. The user wants it full.
  auto elsewhere = room;
  elsewhere.id = RoomId::Other;
  const auto drop = [&](const Room& place) {
    const auto trial = makeCombatTrial(room, CombatTrial::Strike, WeaponKind::None);
    auto state = trial.state();
    EnemyState smoker{.kind = EnemyKind::Smoke};
    smoker.mode = EnemyMode::Standby;
    smoker.checkDelay = 1'000;
    smoker.position = smoker.spawn = trial.position() + glm::vec2(40, 0);
    state.enemies.front() = smoker;
    RoomSession player(place, trial.position(), std::move(state), {.weapon = WeaponKind::NightStick});
    player.wearMask(jakeMask);
    for (i32 tick = 0; tick < 60; ++tick) {
      player.step({.look = glm::vec2(60, 0), .secondaryPressed = tick == 0, .secondaryHeld = tick == 0, .secondaryReleased = tick == 1});
    }
    EXPECT_TRUE(player.state().enemies.front().corpse);
    const auto left = std::ranges::find_if(player.state().weapons, [](const WeaponDrop& weapon) { return weapon.kind != WeaponKind::NightStick; });
    EXPECT_NE(left, player.state().weapons.end());
    return left == player.state().weapons.end() ? WeaponDrop{} : *left;
  };
  const auto station = drop(room);
  EXPECT_TRUE(station.kind >= WeaponKind::Club && station.kind <= WeaponKind::Knife) << static_cast<i32>(station.kind);
  const auto other = drop(elsewhere);
  EXPECT_TRUE(other.kind == WeaponKind::Shotgun || other.kind == WeaponKind::Rifle) << static_cast<i32>(other.kind);
  EXPECT_EQ(other.ammo, magazine(other.kind));
}

TEST_F(ThiefTest, BothMasksHaveTheirPictures) {
  for (const auto& [mask, cover] : {std::pair{willemMask, "sprMonkeyMask_"}, std::pair{jakeMask, "sprCobraMask_"}}) {
    const auto& frames = room.maskSlipCovers[static_cast<usize>(mask)];
    ASSERT_EQ(frames.size(), 4u);
    EXPECT_TRUE(frames.front().texture.filename().string().starts_with(cover));
    EXPECT_LT(static_cast<usize>(mask), room.masks.size());
  }
}

class SaunaTest : public GameTest {
protected:
  void SetUp() override {
    GameTest::SetUp();
    if (IsSkipped()) return;
    middle = loadRoom(rooms / "rmHouse4Middle.room");
    left = loadRoom(rooms / "rmHouse4Left.room");
    right = loadRoom(rooms / "rmHouse4Right.room");
    upstairs = loadRoom(rooms / "rmHouse4Upstairs.room");
  }

  static usize count(const Room& room, EnemyKind kind) {
    return static_cast<usize>(std::ranges::count(room.enemies, kind, &EnemySpawn::kind));
  }

  static bool blocked(const Room& room, glm::vec2 place) {
    return std::ranges::any_of(room.obstacles, [&](const CollisionBox& box) {
      return place.x > box.left && place.x < box.right && place.y > box.top && place.y < box.bottom;
    });
  }

  static bool moves(const Room& room, std::string_view sprite) {
    return std::ranges::any_of(room.decorations, [&](const Decoration& decoration) {
      return decoration.frameSpeed > 0 && decoration.frames.front().texture.filename().string().starts_with(sprite);
    });
  }

  Room middle;
  Room left;
  Room right;
  Room upstairs;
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

// The picture of the scenery ends at the edge of the room.
TEST_F(SaunaTest, WallsBelowTheRoomAreVisible) {
  for (const auto* room : {&left, &right}) {
    const auto edge = static_cast<f32>(room->scenery.camera.height);
    EXPECT_TRUE(std::ranges::none_of(room->scenery.draws, [&](const SpriteDraw& draw) { return draw.position.y >= edge; }));
    const auto walls = roomDraws(movementSession(*room, room->spawn), "sprWallBrickH_");
    EXPECT_GE(walls.size(), 7u);
    EXPECT_TRUE(std::ranges::all_of(walls, [&](const SpriteDraw& draw) { return draw.position.y == edge; }));
  }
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
        auto state = RoomSession(*room, room->spawn).state();
        for (auto& enemy : state.enemies) enemy.active = false;
        state.enemies[index].active = true;
        if (!combatLineClear(*room, state, place, spot)) continue;
        ++visible;
        RoomSession player(*room, spot, std::move(state));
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
    auto state = RoomSession(*room, room->spawn).state();
    // Everybody is alone, and the dogs do not mind the player.
    state.tameDogs = true;
    RoomSession player(*room, {-500, -500}, std::move(state));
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

// A body that turns at the edge of the pool touches it. He stood there for ever and moved his legs.
TEST_F(SaunaTest, EnemyLeavesTheEdgeOfThePool) {
  for (const f32 x : {408.0F, 424.0F, 440.0F, 456.0F}) {
    auto state = RoomSession(right, right.spawn).state();
    for (auto& enemy : state.enemies) enemy.active = false;
    auto& enemy = state.enemies.front();
    enemy = spawnEnemy({EnemyKind::Mobile, {x + 0.008F, 150.57F}, 180}, state.random);
    enemy.mode = EnemyMode::Navigate;
    enemy.checkDelay = 20;
    enemy.speed = 2;
    enemy.pathGoal = {133, 207};
    enemy.path = {{x, 168}, {496, 216}, {496, 248}};
    RoomSession player(right, enemy.pathGoal, std::move(state));
    player.setInvulnerable(true);
    for (i32 tick = 0; tick < 60; ++tick) player.step({});
    EXPECT_GT(player.state().enemies.front().position.y, 165) << x;
  }
}

// The gap between the bath and the wall is hardly wider than he is. He turned to and fro there in every step and shook.
TEST_F(SaunaTest, GunmanBehindTheBathDoesNotShake) {
  for (f32 x = 270; x <= 340; x += 10) {
    auto state = RoomSession(middle, middle.spawn).state();
    for (auto& enemy : state.enemies) enemy.active = false;
    state.enemies.front() = spawnEnemy({EnemyKind::Gunman, {x, 244}, 70}, state.random);
    RoomSession player(middle, {-500, -500}, std::move(state));
    const auto enemy = [&]() -> const EnemyState& { return player.state().enemies.front(); };
    i32 turns = 0;
    bool out = false;
    for (i32 tick = 0; tick < 3'000; ++tick) {
      const auto before = enemy().direction;
      player.step({});
      if (!out) turns += std::abs(std::remainder(enemy().direction - before, 360.0F)) > 25;
      out |= enemy().position.y > 262 || enemy().position.x > 352;
    }
    EXPECT_TRUE(out) << x;
    EXPECT_LT(turns, 60) << x;
  }
}

// Windows and pools stand between the weapons and whoever gets up without one.
TEST_F(SaunaTest, UnarmedEnemyDoesNotWalkOnTheSpot) {
  const auto seek = [&](glm::vec2 place, glm::vec2 weapon) {
    auto state = RoomSession(right, right.spawn).state();
    for (auto& enemy : state.enemies) enemy.active = false;
    state.enemies.front() = spawnEnemy({EnemyKind::Unarmed, place, 0}, state.random);
    state.weapons = {{WeaponKind::Bat, weapon, 0, 0, 0, 1, 1, 0}};
    return RoomSession(right, {-500, -500}, std::move(state));
  };
  auto window = seek({352, 180}, {300, 180});
  for (i32 tick = 0; tick < 120; ++tick) {
    window.step({});
    ASSERT_EQ(window.state().enemies.front().mode, EnemyMode::Idle) << "He does not want what lies behind the glass";
  }

  auto pool = seek({490, 110}, {435, 110});
  for (i32 tick = 0; tick < 300; ++tick) {
    const auto before = pool.state().enemies.front().position;
    pool.step({});
    const auto& enemy = pool.state().enemies.front();
    if (tick > 1 && enemy.speed > 0) ASSERT_GT(glm::distance(enemy.position, before), 0.1F) << "Nobody gets a bat out of the pool";
  }

  auto wall = seek({106, 200}, {150, 260});
  for (i32 tick = 0; tick < 100 && wall.state().enemies.front().kind == EnemyKind::Unarmed; ++tick) wall.step({});
  EXPECT_EQ(wall.state().enemies.front().weapon, WeaponKind::Bat) << "He frees himself from the wall";
}

// An enemy without a weapon flees between a sunbed and a vending machine, where the player does not fit.
TEST_F(SaunaTest, PlayerComesOutOfTheCornerAfterAnExecution) {
  auto state = RoomSession(right, right.spawn).state();
  for (auto& enemy : state.enemies) enemy.active = false;
  auto& enemy = state.enemies.front();
  enemy = spawnEnemy({EnemyKind::Unarmed, {530, 434}, 45}, state.random);
  enemy.knockedOut = true;
  enemy.recovery = 1'000;
  state.weapons.clear();
  RoomSession player(right, {512, 404}, std::move(state), {.weapon = WeaponKind::Bat});
  walk(player, {1, 1}, 60);
  const auto edge = player.position();
  EXPECT_LT(edge.y, 416) << "The gap is too narrow";
  player.step({.executePressed = true});
  ASSERT_TRUE(player.executing());
  for (i32 tick = 0; tick < 200 && player.executing(); ++tick) player.step({.attackPressed = tick % 10 == 0});
  EXPECT_EQ(player.remainingEnemies(), 0u);
  EXPECT_EQ(player.position(), edge);
  walk(player, {0, -1}, 30);
  EXPECT_LT(player.position().y, edge.y - 40) << "He is not locked in";
}

// Behind each of the stairs is a door to the street.
TEST_F(SaunaTest, DoorsBehindTheStairsAreLocked) {
  for (const auto* room : {&middle, &left, &right, &upstairs}) {
    for (const auto& stairs : room->stairs) {
      const auto locked = std::ranges::count_if(room->doors, [&](const DoorDefinition& door) {
        const auto way = door.draw.position - stairs.arrow.position;
        return door.solid && glm::dot(way, stairs.direction) > 0 && glm::length(way) < 100;
      });
      EXPECT_EQ(locked, 1) << room->file << " to " << stairs.destination;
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
  // A picture of the whole room adds the steam as well, so the rooms below it stay visible.
  const auto scene = loadGmxScene(rooms / "rmHouse4Upstairs.room", SceneView::Room);
  const auto cloud = std::ranges::find_if(scene.draws, [](const SpriteDraw& draw) { return draw.texture.filename().string().starts_with("sprSaunaSteam_"); });
  ASSERT_NE(cloud, scene.draws.end());
  EXPECT_TRUE(cloud->additive);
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
  ASSERT_EQ(left.hiddenMasks.size(), 1u);
  EXPECT_EQ(left.hiddenMasks.front().mask, jakeMask);
  GameRun run(rooms / "rmHouse4Left.room");
  auto state = run.player().state();
  for (auto& enemy : state.enemies) enemy.active = false;
  state.weapons.clear();
  run.setTrial(RoomSession(run.room(), {400, left.hiddenMasks.front().bounds.bottom + 14}, std::move(state)));
  const PlayerInput look{.look = glm::vec2(0, -24)};
  run.step({.look = look.look, .secondaryPressed = true, .secondaryHeld = true});
  run.step({.look = look.look, .secondaryReleased = true});
  EXPECT_FALSE(run.player().state().masksTaken.test(jakeMask)) << "The player has to stand on the body";
  for (i32 tick = 0; tick < 4; ++tick) run.step({.movement = {0, -1}, .look = look.look});
  EXPECT_EQ(roomDraws(run.player(), "sprCobraDead_1").size(), 3u) << "It jumps over its shadow near the player";
  run.step({.look = look.look, .secondaryPressed = true, .secondaryHeld = true});
  run.step({.look = look.look, .secondaryReleased = true});
  EXPECT_TRUE(run.player().state().masksTaken.test(jakeMask));
  EXPECT_EQ(run.player().hud().bannerText(), "\"Jake\"");
  EXPECT_EQ(roomDraws(run.player(), "sprCobraDead_1").size(), 0u);
  EXPECT_EQ(roomDraws(run.player(), "sprCobraDead_0").size(), 1u) << "The body stays there";
}

// Walks from place to place in the rooms without enemies.
bool stroll(GameRun& run, std::initializer_list<glm::vec2> places) {
  for (const auto place : places) {
    i32 tick = 0;
    for (; tick < 400 && glm::distance(run.player().position(), place) > 4; ++tick) {
      run.step({.movement = glm::normalize(place - run.player().position()), .look = cursorOver(run.player(), place)});
    }
    if (tick == 400) return false;
  }
  return true;
}

TEST_F(GameTest, EleventhMorningLeadsOverTheHallToTheSauna) {
  GameRun run(rooms / "rmSequence11.room");
  EXPECT_EQ(run.music(), Music::DeepCover);
  EXPECT_EQ(chapterOf(run.room().id), Chapter::HotAndHeavy);
  EXPECT_TRUE(findArt<HomeArt>(run.room().scenes)->papers.empty());
  ASSERT_TRUE(stroll(run, {{472, 384}, {472, 312}, {336, 296}, {265, 296}, {262, 204}, {262, 172}}));
  EXPECT_FALSE(run.player().inventory().order);
  run.step({.look = glm::vec2(0, -24)});
  run.step({.look = glm::vec2(0, -24), .attackPressed = true});
  ASSERT_TRUE(run.player().talking());
  EXPECT_TRUE(run.player().inventory().order);
  finishConversation(run);
  for (i32 tick = 0; tick < 30; ++tick) run.step({});

  // The stairs lie on the other side of the door in the corridor.
  ASSERT_TRUE(stroll(run, {{262, 204}, {265, 296}, {336, 290}, {336, 230}, {380, 200}, {384, 122}, {470, 122}, {552, 122}, {552, 62}}));
  for (i32 tick = 0; tick < 200 && run.room().id == RoomId::EleventhHome; ++tick) run.step({.movement = {-1, 0}});
  ASSERT_EQ(run.room().id, RoomId::EleventhHomeHall);
  EXPECT_TRUE(run.player().inventory().order);
  EXPECT_EQ(run.room().car->destination.filename(), "rmHouse4Middle.room");
  EXPECT_TRUE(run.player().carReady());
  ASSERT_TRUE(stroll(run, {{380, 62}, {370, 120}, {370, 208}, {520, 208}, {612, 208}, {612, 160}}));
  for (i32 tick = 0; tick < 400 && !run.chapterTitle(); ++tick) run.step({.movement = {1, 0}});
  ASSERT_TRUE(run.chapterTitle());
  EXPECT_EQ(run.chapterTitle()->chapter(), Chapter::HotAndHeavy);
  EXPECT_EQ(run.music(), Music::Hotline);
  for (i32 tick = 0; tick < 2'000 && run.chapterTitle(); ++tick) run.step({});
  EXPECT_EQ(run.room().id, RoomId::SaunaEntrance);
  EXPECT_EQ(run.player().hud().title(), chapterText(Chapter::HotAndHeavy).street);
}

class SaunaMissionTest : public SaunaTest {
protected:
  static void take(GameRun& run, MissionBot& bot, RoomId next) {
    const auto stairs = *std::ranges::find(run.room().stairs, next, [](const auto& stairway) { return roomIdOf(stairway.destination); });
    bot.go(stairs.arrival);
    bot.leave(stairs.direction, next);
  }

  // How often each of the two banners has come since the last call.
  struct Banners {
    i32 stage = 0;
    i32 chapter = 0;
  };
  static Banners wait(GameRun& run, i32 steps) {
    Banners result;
    auto before = std::string(run.player().hud().bannerText());
    for (i32 tick = 0; tick < steps; ++tick) {
      run.step({});
      const auto banner = std::string(run.player().hud().bannerText());
      result.stage += banner != before && banner == texts().hud->stage_clear;
      result.chapter += banner != before && banner == texts().hud->chapter_clear;
      before = banner;
    }
    return result;
  }
};

TEST_F(SaunaMissionTest, HotAndHeavyLeadsThroughFourPartsToTheVideoStore) {
  const GameProgress before{.totalScore = 100'000, .masks = 0b111, .mask = tonyMask};
  for (const auto& order : {std::array{RoomId::SaunaLeft, RoomId::SaunaRight, RoomId::SaunaUpstairs},
                            std::array{RoomId::SaunaUpstairs, RoomId::SaunaLeft, RoomId::SaunaRight}}) {
    GameRun run(rooms / "rmHouse4Middle.room", before);
    EXPECT_EQ(run.music(), Music::Hotline);
    MissionBot bot(run);
    walkTo(run, {0, -1}, 540);
    for (i32 tick = 0; tick < 60; ++tick) run.step({.movement = {0, 1}});
    EXPECT_LT(run.player().position().y, 580) << "The door to the street is closed now";
    bot.carry({.weapon = WeaponKind::Rifle, .ammo = 1'000'000});
    bot.clearFloor();
    EXPECT_FALSE(run.player().carReady());
    for (const auto floor : order) {
      SCOPED_TRACE(roomName(floor));
      take(run, bot, floor);
      EXPECT_GT(run.player().remainingEnemies(), 0u);
      const auto corpses = run.room().enemies.size();
      bot.clearFloor();
      const auto banners = wait(run, 60);
      EXPECT_EQ(run.player().missionDone(), floor == order.back());
      EXPECT_EQ(banners.stage + banners.chapter, 0) << "It came while the bot was still busy";
      // The floor remembers the dead and does not celebrate them again.
      take(run, bot, RoomId::SaunaEntrance);
      const auto again = wait(run, 120);
      EXPECT_EQ(again.stage + again.chapter, 0);
      EXPECT_EQ(run.player().remainingEnemies(), 0u);
      EXPECT_EQ(std::ranges::count_if(run.player().state().enemies, [](const auto& enemy) { return enemy.corpse.has_value(); }), 13);
      EXPECT_GT(corpses, 13u);
    }
    ASSERT_TRUE(run.player().missionDone());
    EXPECT_EQ(run.music(), Music::Static);
    EXPECT_TRUE(run.player().carReady());
    bot.go({176, 540});
    bot.finish({0, 1}, Chapter::HotAndHeavy, 59, RoomId::ThirdVideoStore);
  }
}

TEST_F(SaunaMissionTest, RetryOnTheLastFloorKeepsTheOthersClear) {
  GameRun run(rooms / "rmHouse4Middle.room");
  MissionBot bot(run);
  const auto clear = [&] {
    auto state = run.player().state();
    for (auto& enemy : state.enemies) enemy.corpse = EnemySprite::BackBlunt;
    run.setTrial(RoomSession(run.room(), run.player().position(), std::move(state), run.player().inventory(), 0, run.player().score()));
    run.step({});
  };
  run.setTrial(RoomSession(run.room(), {176, 500}, run.player().state()));
  clear();
  for (const auto floor : {RoomId::SaunaRight, RoomId::SaunaLeft}) {
    take(run, bot, floor);
    clear();
    take(run, bot, RoomId::SaunaEntrance);
  }
  take(run, bot, RoomId::SaunaUpstairs);
  const auto enemies = run.player().remainingEnemies();
  const auto start = run.player().position();
  EXPECT_EQ(enemies, 15u);
  for (i32 life = 0; life < 2; ++life) {
    run.setInvulnerable(false);
    // He runs into the two guards at the top of the stairs.
    for (i32 tick = 0; tick < 2'000 && !run.player().dead(); ++tick) run.step({.movement = bot.toward({80, 340})});
    ASSERT_TRUE(run.player().dead());
    EXPECT_FALSE(run.player().missionDone());
    run.retry();
    EXPECT_FALSE(run.player().dead());
    EXPECT_EQ(run.player().remainingEnemies(), enemies);
    EXPECT_EQ(run.player().position(), start);
  }
  clear();
  EXPECT_TRUE(run.player().missionDone()) << "The other three parts are still clear";
  EXPECT_EQ(run.player().hud().bannerText(), texts().hud->chapter_clear);
  take(run, bot, RoomId::SaunaEntrance);
  EXPECT_TRUE(run.player().carReady());
  // Nobody has to go to the other parts again, but everybody there is still dead.
  for (const auto floor : {RoomId::SaunaLeft, RoomId::SaunaRight}) {
    take(run, bot, floor);
    EXPECT_EQ(run.player().remainingEnemies(), 0u);
    EXPECT_TRUE(run.player().missionDone());
    take(run, bot, RoomId::SaunaEntrance);
    EXPECT_EQ(wait(run, 60).chapter, 0);
  }
}

// The player and the last enemy kill each other: the thrown bat arrives after the bullets.
TEST_F(SaunaMissionTest, DeadPlayerDoesNotClearTheMission) {
  for (const bool survives : {true, false}) {
    GameRun run(rooms / "rmHouse4Middle.room", {.mask = jakeMask});
    MissionBot bot(run);
    const auto clear = [&](glm::vec2 place) {
      auto state = run.player().state();
      for (auto& enemy : state.enemies) enemy.corpse = EnemySprite::BackBlunt;
      run.setTrial(RoomSession(run.room(), place, std::move(state)));
      run.step({});
    };
    clear({176, 500});
    for (const auto floor : {RoomId::SaunaLeft, RoomId::SaunaRight}) {
      take(run, bot, floor);
      clear(run.player().position());
      take(run, bot, RoomId::SaunaEntrance);
    }
    take(run, bot, RoomId::SaunaUpstairs);
    auto state = run.player().state();
    for (auto& enemy : state.enemies) enemy.active = false;
    state.enemies.front() = spawnEnemy({EnemyKind::Sentry, {80, 400}, 270, WeaponKind::Rifle}, state.random);
    for (const f32 side : {-2.0F, 0.0F, 2.0F}) {
      state.bullets.push_back({.position = {80 + side, 425}, .previous = {80 + side, 425}, .origin = {80, 400}, .direction = 270, .speed = 16, .hostile = true});
    }
    state.weapons.push_back({WeaponKind::Bat, {80, 428}, 90, 8, 0, 1, 1, 0});
    run.setTrial(RoomSession(run.room(), {80, 440}, std::move(state)));
    run.setInvulnerable(survives);
    const auto banners = wait(run, 60);
    EXPECT_EQ(run.player().remainingEnemies(), 0u);
    EXPECT_EQ(run.player().dead(), !survives);
    EXPECT_EQ(run.player().missionDone(), survives);
    EXPECT_EQ(banners.chapter, survives);
    EXPECT_EQ(banners.stage, 0);
    EXPECT_EQ(run.music(), survives ? Music::Static : Music::Hotline);
  }
}

TEST_F(SaunaMissionTest, WeaponsStayWhereTheyFell) {
  GameRun run(rooms / "rmHouse4Middle.room");
  MissionBot bot(run);
  auto state = run.player().state();
  for (auto& enemy : state.enemies) enemy.corpse = EnemySprite::BackBlunt;
  state.weapons.push_back({.kind = WeaponKind::Shotgun, .position = {560, 270}, .direction = 0, .speed = 0, .angle = 0, .spin = 1, .scaleY = 1, .ammo = 5});
  run.setTrial(RoomSession(run.room(), {600, 272}, std::move(state), {.weapon = WeaponKind::Bat}));
  take(run, bot, RoomId::SaunaRight);
  EXPECT_EQ(run.player().inventory().weapon, WeaponKind::Bat);
  auto wing = run.player().state();
  for (auto& enemy : wing.enemies) enemy.corpse = EnemySprite::BackBlunt;
  run.setTrial(RoomSession(run.room(), run.player().position(), std::move(wing), run.player().inventory()));
  take(run, bot, RoomId::SaunaEntrance);
  const auto& weapons = run.player().state().weapons;
  const auto gun = std::ranges::find(weapons, WeaponKind::Shotgun, &WeaponDrop::kind);
  ASSERT_NE(gun, weapons.end());
  EXPECT_EQ(gun->position, glm::vec2(560, 270));
  EXPECT_EQ(gun->ammo, 5);
}

TEST_F(GameTest, StrangerInTheVideoStoreHasNothingToGiveAway) {
  GameRun run(rooms / "rmVideoStore3.room");
  EXPECT_EQ(run.music(), Music::Daisuke);
  EXPECT_EQ(chapterOf(run.room().id), Chapter::HotAndHeavy);
  ASSERT_TRUE(findArt<ShopArt>(run.room().scenes));
  EXPECT_TRUE(findArt<ShopArt>(run.room().scenes)->gift.texture.empty());
  EXPECT_FALSE(roomDraws(run.player(), "sprAssassinVHS_").empty());
  EXPECT_EQ(roomDraws(run.player(), "sprArrow_").size(), 1u) << "It points at him";
  ASSERT_TRUE(stroll(run, {{224, 300}, {240, 280}, {240, 190}, {112, 186}, {98, 124}}));
  run.step({.attackPressed = true});
  ASSERT_TRUE(run.player().talking());
  finishConversation(run);
  for (i32 tick = 0; tick < 30; ++tick) run.step({});
  EXPECT_TRUE(roomDraws(run.player(), "sprArrow_").empty());
  EXPECT_TRUE(roomDraws(run.player(), "sprVHStapes_").empty());
  // Another click changes nothing, and he does not repeat himself.
  for (i32 tick = 0; tick < 20; ++tick) run.step({.attackPressed = tick % 2 == 0, .secondaryPressed = tick % 2 == 1});
  EXPECT_FALSE(run.player().talking());
  ASSERT_TRUE(stroll(run, {{112, 186}, {240, 190}, {240, 280}, {224, 300}, {224, 350}}));
  for (i32 tick = 0; tick < 400 && !run.drive(); ++tick) run.step({.movement = {0, 1}});
  ASSERT_TRUE(run.drive());
  for (i32 tick = 0; tick < 400 && run.drive(); ++tick) run.step({});
  EXPECT_FALSE(run.finished());
  EXPECT_EQ(run.room().id, RoomId::TwelfthHome) << "The drive home leads to Deadline";
}

TEST_F(GameTest, PlayerMayLeaveTheStrangerWithoutAWord) {
  GameRun run(rooms / "rmVideoStore3.room");
  for (i32 tick = 0; tick < 400 && !run.drive(); ++tick) run.step({.movement = {0, 1}});
  EXPECT_TRUE(run.drive());
}

}
}
