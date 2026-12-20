#include "TestSupport.hpp"

#include "scene/Alley.hpp"
#include "scene/Angles.hpp"
#include "scene/Shop.hpp"
#include "scene/Subway.hpp"

namespace oh::test {
namespace {

constexpr auto entrance = "rmApartment1Entrance.room";
constexpr auto upstairs = "rmApartment1Upstairs.room";

TEST_F(MetroTest, BuildingFloorHasItsGuardsAndWeapon) {
  const auto room = loadWalkRoom(rooms / upstairs);
  ASSERT_EQ(room.id, RoomId::BuildingFloor);
  const auto count = [&](EnemyKind kind) { return std::ranges::count(room.enemies, kind, &EnemySpawn::kind); };
  EXPECT_EQ(room.enemies.size(), 6u);
  EXPECT_EQ(count(EnemyKind::Gunman), 2);
  EXPECT_EQ(count(EnemyKind::Sitting), 2);
  EXPECT_EQ(count(EnemyKind::Guard), 1);
  EXPECT_EQ(count(EnemyKind::Mobile), 1);
  ASSERT_TRUE(room.token);
  EXPECT_EQ(letterMessage(room.token->letter), "\"T\"");

  const WalkSession player(room, room.spawn);
  ASSERT_EQ(player.state().weapons.size(), 1u);
  EXPECT_EQ(player.state().weapons[0].position, glm::vec2(92, 100));
  EXPECT_EQ(player.state().weapons[0].ammo, magazine(player.state().weapons[0].kind));
  EXPECT_FALSE(player.stairsOpen());
  EXPECT_TRUE(std::ranges::all_of(player.state().enemies, [](const EnemyState& enemy) {
    return isGun(enemy.weapon) == (enemy.kind != EnemyKind::Mobile);
  }));
}

TEST_F(MetroTest, GuardWalksAlongTheWallsWithoutGettingStuck) {
  const auto room = loadWalkRoom(rooms / upstairs);
  // The player waits where nobody sees him.
  WalkSession player(room, room.spawn);
  std::vector<glm::vec2> places;
  for (i32 tick = 0; tick < 1'200; ++tick) {
    player.step({});
    const auto& enemies = player.state().enemies;
    const auto guard = std::ranges::find(enemies, EnemyKind::Guard, &EnemyState::kind);
    if (tick % 100 == 0) places.push_back(guard->position);
  }
  EXPECT_FALSE(player.dead());
  for (usize index = 1; index < places.size(); ++index) EXPECT_GT(glm::distance(places[index], places[index - 1]), 4);
}

TEST_F(MetroTest, MissionInTheBuildingLeadsToTheCarAndLeavesTheProfileAlone) {
  WalkRun run(rooms / entrance);
  EXPECT_EQ(run.music(), Music::Crystals);
  EXPECT_FALSE(run.player().carReady());
  const auto stairArrow = [](const WalkSession& player) {
    std::vector<SpriteDraw> draws;
    player.appendRoomDraws(draws, false);
    for (const auto& draw : draws) {
      const auto name = draw.texture.filename().string();
      if (name.starts_with("sprGoArrow") || name.starts_with("sprArrowGray")) return name;
    }
    return std::string{};
  };
  EXPECT_EQ(stairArrow(run.player()), "sprGoArrow_0");
  walkTo(run, {1, 0}, 152);
  walkTo(run, {0, 1}, 48);
  walkTo(run, {1, 0}, 216);
  walkTo(run, {0, 1}, 420);
  // The mission has begun, so the door to the street is closed for now.
  for (i32 tick = 0; tick < 400 && run.room().id == RoomId::BuildingEntrance; ++tick) run.step({.movement = {1, 0}});
  ASSERT_EQ(run.room().id, RoomId::BuildingFloor);

  // One last enemy lies at the feet of a player with a knife.
  auto state = run.player().state();
  for (auto& enemy : state.enemies) enemy.active = false;
  auto& last = state.enemies.front();
  last.active = last.knockedOut = true;
  last.position = {530, 420};
  last.recovery = 600;
  last.weapon = WeaponKind::None;
  run.setTrial(WalkSession(run.room(), {530, 410}, std::move(state), {.weapon = WeaponKind::Knife}));
  EXPECT_FALSE(run.player().stairsOpen());
  run.step({.executePressed = true});
  ASSERT_TRUE(run.player().executing());
  bool heard = false;
  for (i32 tick = 0; tick < 120; ++tick) {
    run.step({});
    heard |= std::ranges::contains(run.sounds(), Sound::MissionClear);
  }
  EXPECT_TRUE(heard);
  EXPECT_TRUE(run.player().missionDone());
  EXPECT_EQ(run.music(), Music::Static);
  EXPECT_EQ(stairArrow(run.player()), "sprGoArrow_2") << "The way down is new";

  for (i32 tick = 0; tick < 400 && run.room().id == RoomId::BuildingFloor; ++tick) run.step({.movement = {-1, 0}});
  ASSERT_EQ(run.room().id, RoomId::BuildingEntrance);
  EXPECT_TRUE(run.player().missionDone());
  EXPECT_EQ(stairArrow(run.player()).substr(0, 12), "sprArrowGray") << "The player knows these stairs";
  EXPECT_TRUE(run.player().carReady());
  walkTo(run, {0, -1}, 400);
  walkTo(run, {-1, 0}, 216);
  walkTo(run, {0, -1}, 48);
  walkTo(run, {-1, 0}, 148);
  const auto before = run.progress();
  for (i32 tick = 0; tick < 600 && !run.results(); ++tick) run.step({.movement = {0, -1}});
  ASSERT_TRUE(run.results());
  EXPECT_TRUE(run.results()->preview());
  for (i32 tick = 0; tick < 6'000 && run.results(); ++tick) run.step({.attackPressed = tick % 2 == 0, .executePressed = tick % 2 == 0});
  ASSERT_EQ(run.room().id, RoomId::PizzaShop);
  EXPECT_FALSE(run.results());
  EXPECT_EQ(run.progress(), before);
}

TEST_F(MetroTest, BuildingStartsWithTheChoiceOfAMask) {
  WalkRun run(rooms / entrance, {.masks = 0b11});
  run.startWithMaskMenu();
  EXPECT_TRUE(run.player().choosingMask());
}

TEST_F(MetroTest, NoTalkCountsForTheProfileAndGoesHome) {
  const GameProgress before{.totalScore = 20'000, .chapters = {{{20'000, 10, true}}}, .masks = 0b111, .mask = tonyMask};
  WalkRun run(rooms / entrance, before);
  run.setInvulnerable(true);
  // Finds the way around the walls and turns corners in their middle.
  const auto approach = [&](glm::vec2 target) {
    const auto& player = run.player();
    const auto path = run.room().geometry(player.state()).navigation.path(player.position(), target);
    const auto next = path.empty() ? target : path.front();
    return next - player.position();
  };
  walkTo(run, {1, 0}, 152);
  walkTo(run, {0, 1}, 48);
  walkTo(run, {1, 0}, 216);
  walkTo(run, {0, 1}, 420);
  for (i32 tick = 0; tick < 400 && run.room().id == RoomId::BuildingEntrance; ++tick) run.step({.movement = {1, 0}});
  ASSERT_EQ(run.room().id, RoomId::BuildingFloor);
  for (i32 tick = 0; tick < 12'000 && !run.player().missionDone(); ++tick) {
    run.setInvulnerable(true);
    const auto& player = run.player();
    const EnemyState* target = nullptr;
    for (const auto& enemy : player.state().enemies) {
      if (enemy.corpse) continue;
      if (!target || glm::distance(enemy.position, player.position()) < glm::distance(target->position, player.position())) target = &enemy;
    }
    ASSERT_TRUE(target);
    run.step({.movement = approach(target->position), .look = cursorOver(player, target->position), .attackHeld = true,
              .attackPressed = tick % 20 == 0, .executePressed = target->knockedOut && tick % 10 == 0});
  }
  ASSERT_TRUE(run.player().missionDone()) << run.player().remainingEnemies();

  for (i32 tick = 0; tick < 2'000 && run.room().id == RoomId::BuildingFloor; ++tick) {
    const auto position = run.player().position();
    const bool near = glm::distance(position, glm::vec2(512, 420)) < 12;
    run.step({.movement = near || (position.y > 396 && position.x > 460 && position.x < 512) ? glm::vec2(-1, 0) : approach({512, 420})});
  }
  ASSERT_EQ(run.room().id, RoomId::BuildingEntrance);
  walkTo(run, {0, -1}, 400);
  walkTo(run, {-1, 0}, 216);
  walkTo(run, {0, -1}, 48);
  walkTo(run, {-1, 0}, 148);
  for (i32 tick = 0; tick < 600 && !run.results(); ++tick) run.step({.movement = {0, -1}});
  ASSERT_TRUE(run.results());
  EXPECT_FALSE(run.results()->preview());
  const auto score = run.results()->summary.total();
  EXPECT_EQ(run.results()->summary.kills.defeated, 6);
  for (i32 tick = 0; tick < 6'000 && run.results(); ++tick) run.step({.attackPressed = tick % 2 == 0});
  ASSERT_EQ(run.room().id, RoomId::PizzaShop);
  EXPECT_TRUE(run.progress().record(Chapter::NoTalk).cleared);
  EXPECT_EQ(run.progress().record(Chapter::NoTalk).highScore, score);
  EXPECT_EQ(run.progress().record(Chapter::Metro), before.record(Chapter::Metro));
  EXPECT_EQ(run.progress().totalScore, before.totalScore + score);

  EXPECT_EQ(run.music(), Music::Daisuke);
  EXPECT_EQ(run.musicVolume(), 1);
  EXPECT_FALSE(run.player().masked());
  walkTo(run, {0, -1}, 136);
  walkTo(run, {1, 0}, 236);
  run.step({.attackPressed = true});
  ASSERT_TRUE(run.player().talking());
  finishConversation(run);
  for (i32 tick = 0; tick < 30; ++tick) run.step({});
  walkTo(run, {-1, 0}, 207);
  walkTo(run, {0, -1}, 136);
  const glm::vec2 pizza{194, 116};
  EXPECT_FALSE(findScene<ShopScene>(run.player().state().scenes)->shop.giftTaken);
  run.step({.look = cursorOver(run.player(), pizza)});
  run.step({.look = cursorOver(run.player(), pizza), .secondaryPressed = true});
  EXPECT_TRUE(findScene<ShopScene>(run.player().state().scenes)->shop.giftTaken);
  walkTo(run, {0, 1}, 230);
  walkTo(run, {1, 0}, 224);
  for (i32 tick = 0; tick < 400 && !run.drive(); ++tick) run.step({.movement = {0, 1}});
  ASSERT_TRUE(run.drive());
  for (i32 tick = 0; tick < 400 && run.drive(); ++tick) run.step({});
  EXPECT_FALSE(run.finished());
  EXPECT_EQ(run.room().id, RoomId::ThirdHome);
}

TEST_F(MetroTest, AquariumBurstsFromAShotOrAThrownWeapon) {
  const auto room = loadWalkRoom(rooms / upstairs);
  ASSERT_EQ(room.aquariums.size(), 1u);
  const auto tank = room.aquariums.front().intact.front().position;
  const auto fire = [&](PlayerInventory inventory, bool throws) {
    auto state = WalkSession(room, room.spawn).state();
    for (auto& enemy : state.enemies) enemy.active = false;
    WalkSession player(room, tank + glm::vec2(50, 0), std::move(state), inventory, 180);
    usize heard = 0;
    for (i32 tick = 0; tick < 60; ++tick) {
      WalkInput input{.look = glm::vec2(-50, 0)};
      if (throws) input.secondaryPressed = input.secondaryHeld = tick == 0, input.secondaryReleased = tick == 1;
      else input.attackPressed = tick == 0;
      player.step(input);
      heard += static_cast<usize>(std::ranges::count(player.state().sounds, Sound::Glass));
    }
    EXPECT_EQ(player.state().aquariumBursts.front().has_value(), heard == 1);
    return player.state().aquariumBursts.front().has_value();
  };
  EXPECT_FALSE(fire({}, false)) << "A fist does not reach it";
  EXPECT_TRUE(fire({.weapon = WeaponKind::Rifle, .ammo = 24}, false));
  EXPECT_TRUE(fire({.weapon = WeaponKind::Bat}, true));
}

TEST_F(MetroTest, RunWithASeedHasItsOwnLuck) {
  const auto weapons = [&](std::optional<u32> seed) {
    WalkRun run(rooms / "rmApartment1Upstairs.room", {}, seed);
    std::vector<WeaponKind> result;
    for (i32 visit = 0; visit < 6; ++visit) {
      for (const auto& weapon : run.player().state().weapons) result.push_back(weapon.kind);
      run.restartMission();
    }
    return result;
  };
  EXPECT_EQ(weapons(7), weapons(7));
  EXPECT_NE(weapons(7), weapons(8));
  const auto fixed = weapons({});
  EXPECT_EQ(fixed[0], fixed[2]) << "A run without a seed always plays out the same way";
}

TEST_F(MetroTest, EveryLowerFloorSaysWhenItIsClear) {
  for (const auto id : walkRooms) {
    // A mission with a single floor ends there with another banner.
    if (!inEntrance(id) || onOnlyFloor(id)) continue;
    SCOPED_TRACE(roomName(id));
    const auto room = loadWalkRoom(roomPath(rooms, id));
    // Nobody waits at the entrance of the second chapter.
    if (room.enemies.empty()) continue;
    auto state = WalkSession(room, room.spawn).state();
    for (auto& enemy : state.enemies) enemy.active = false;
    auto& last = state.enemies.front();
    // The player starts right at the edge of some rooms, where he cannot strike.
    const auto place = glm::max(room.spawn, glm::vec2(16));
    last = spawnEnemy({EnemyKind::Sentry, place, 0}, state.random);
    last.knockedOut = true;
    last.recovery = 600;
    WalkSession player(room, place, std::move(state), {.weapon = WeaponKind::Knife});
    player.step({});
    EXPECT_NE(player.hud().bannerText(), texts().hud->stage_clear);
    for (i32 tick = 0; tick < 200 && player.remainingEnemies() > 0; ++tick) player.step({.executePressed = tick == 0});
    ASSERT_EQ(player.remainingEnemies(), 0u);
    player.step({});
    EXPECT_EQ(player.hud().bannerText(), onOnlyFloor(id) ? texts().hud->chapter_clear : texts().hud->stage_clear);

    // The player comes back from the mission, and the floor is not cleared again.
    WalkSession back(room, room.spawn, player.state());
    back.step({});
    EXPECT_NE(back.hud().bannerText(), texts().hud->stage_clear);
  }
}

TEST_F(MetroTest, MissionWithSeveralFloorsEndsWhenAllOfThemAreClear) {
  WalkRun run(rooms / "rmHouse4Middle.room");
  const auto clear = [&](glm::vec2 place) {
    auto state = run.player().state();
    for (auto& enemy : state.enemies) enemy.active = false;
    run.setTrial(WalkSession(run.room(), place, std::move(state)));
    run.step({});
  };
  const auto take = [&](RoomId next) {
    const auto stairs = *std::ranges::find(run.room().stairs, next, [](const auto& stairway) { return roomIdOf(stairway.destination); });
    auto state = run.player().state();
    run.setTrial(WalkSession(run.room(), stairs.arrival, std::move(state)));
    for (i32 tick = 0; tick < 60 && run.room().id != next; ++tick) run.step({.movement = stairs.direction});
    ASSERT_EQ(run.room().id, next);
  };
  const auto arrows = [&] { return std::pair(roomDraws(run.player(), "sprGoArrow_").size(), roomDraws(run.player(), "sprArrowGray_").size()); };
  clear(run.room().spawn);
  EXPECT_EQ(arrows(), std::pair(usize{3}, usize{0}));
  for (const auto floor : {RoomId::SaunaRight, RoomId::SaunaLeft}) {
    take(floor);
    clear(run.player().position());
    EXPECT_FALSE(run.player().missionDone());
    EXPECT_EQ(arrows(), std::pair(usize{1}, usize{0})) << "The only way leads back through a clear floor";
    take(RoomId::SaunaEntrance);
    EXPECT_FALSE(run.player().missionDone());
  }
  EXPECT_EQ(arrows(), std::pair(usize{1}, usize{2})) << "Nothing is left to do in the two wings";
  take(RoomId::SaunaUpstairs);
  EXPECT_FALSE(run.player().missionDone());
  clear(run.player().position());
  EXPECT_TRUE(run.player().missionDone());
  EXPECT_EQ(run.player().hud().bannerText(), texts().hud->chapter_clear);
  EXPECT_EQ(arrows(), std::pair(usize{1}, usize{0}));
  take(RoomId::SaunaEntrance);
  EXPECT_TRUE(run.player().missionDone());
  EXPECT_TRUE(run.player().carReady());
}

TEST_F(MetroTest, PlayerCanTurnBackOnTheStairsAtOnce) {
  WalkRun run(rooms / "rmHouse2Upstairs.room");
  for (i32 way = 0; way < 4; ++way) {
    auto state = run.player().state();
    for (auto& enemy : state.enemies) enemy.active = false;
    const auto stairs = run.room().stairs.front();
    const auto room = run.room().id;
    // After the first time the picture is still dark.
    if (way == 0) run.setTrial(WalkSession(run.room(), stairs.arrival, std::move(state)));
    if (run.player().remainingEnemies() > 0) run.setTrial(WalkSession(run.room(), run.player().position(), std::move(state)));
    for (i32 tick = 0; tick < 60 && run.room().id == room; ++tick) run.step({.movement = stairs.direction});
    ASSERT_NE(run.room().id, room) << "way " << way;
  }
}

TEST_F(MetroTest, EveryBuildingRemembersTheDead) {
  for (const auto room : walkRooms) {
    // The restaurant and the bowling alley have only one floor.
    if (!inEntrance(room) || room == RoomId::NoodleShop || onOnlyFloor(room)) continue;
    SCOPED_TRACE(roomName(room));
    WalkRun run(roomPath(rooms, room));
    const auto clear = [&] {
      auto state = run.player().state();
      for (auto& enemy : state.enemies) enemy.corpse = EnemySprite::BackBlunt;
      const auto& stairs = run.room().stairs;
      const auto place = stairs.empty() ? run.room().elevators.front().floor.position : stairs.front().arrival;
      run.setTrial(WalkSession(run.room(), place, std::move(state)));
      return stairs.empty() ? glm::vec2(0) : stairs.front().direction;
    };
    const auto climb = [&](glm::vec2 direction) {
      const auto floor = run.room().id;
      for (i32 tick = 0; tick < 300 && run.room().id == floor; ++tick) run.step({.movement = direction});
      ASSERT_NE(run.room().id, floor);
    };
    // The house with four floors, the telephone company, the mansion and the buildings with more than two floors have their own tests.
    if (chapterOf(room) == Chapter::Neighbors || chapterOf(room) == Chapter::Assault || chapterOf(room) == Chapter::Showdown || chapterOf(room) == Chapter::PrankCall || !chapterInfo(chapterOf(room)).floors.empty()) continue;
    climb(clear());
    ASSERT_TRUE(onUpperFloor(run.room().id) || onOtherFloor(run.room().id) || run.room().id == RoomId::DenFloor);
    EXPECT_GT(run.player().remainingEnemies(), 0u);
    climb(clear());
    ASSERT_EQ(run.room().id, room);
    EXPECT_EQ(run.player().remainingEnemies(), 0u);
    EXPECT_TRUE(std::ranges::all_of(run.player().state().enemies, [](const auto& enemy) { return enemy.corpse.has_value(); }));
  }
}

// The player cannot follow anybody over the stairs while somebody is alive, and he cannot go back through the front door.
TEST_F(MetroTest, NobodyLeavesAHouseBehindThePlayer) {
  for (const auto id : walkRooms) {
    const auto room = loadWalkRoom(roomPath(rooms, id));
    if (findArt<AlleyArt>(room.scenes) || room.enemies.empty() || findArt<SubwayArt>(room.scenes)) continue;
    const auto leaves = [&](const CollisionBox& end, glm::vec2 out, glm::vec2 place, bool falls) {
      auto state = WalkSession(room, room.spawn).state();
      for (auto& enemy : state.enemies) enemy.active = false;
      auto& enemy = state.enemies.front();
      enemy = spawnEnemy({EnemyKind::Guard, end.center() - 22.0F * out, directionOf(out)}, state.random);
      enemy.knockedOut = falls;
      enemy.speed = falls ? 4 : 1;
      enemy.recovery = 400;
      WalkSession player(room, place, std::move(state));
      for (i32 tick = 0; tick < 200; ++tick) {
        player.step({});
        if (glm::dot(player.state().enemies.front().position - end.center(), out) >= 0) return true;
      }
      return false;
    };
    for (const auto& stairs : room.stairs) {
      for (const bool falls : {false, true}) EXPECT_FALSE(leaves(stairs.trigger, stairs.direction, {-500, -500}, falls)) << room.file << " to " << stairs.destination;
    }
    for (const auto& barrier : room.exitBarriers) {
      const auto out = static_cast<f32>(barrier.exit) * (barrier.sideways ? glm::vec2(1, 0) : glm::vec2(0, 1));
      for (const bool falls : {false, true}) {
        EXPECT_FALSE(leaves(barrier.bounds, out, -5'000.0F * out, falls)) << room.file;
        EXPECT_TRUE(leaves(barrier.bounds, out, 5'000.0F * out, falls)) << room.file << ": the way is open as long as the player is outside";
      }
    }
  }
}

// Whoever is in front of the house when the player goes in must not keep him there for ever.
TEST_F(MetroTest, PlayerGoesBackToAnEnemyInFrontOfTheHouse) {
  i32 houses = 0;
  for (const auto id : walkRooms) {
    const auto room = loadWalkRoom(roomPath(rooms, id));
    if (findArt<AlleyArt>(room.scenes) || room.enemies.empty() || room.exitBarriers.empty()) continue;
    SCOPED_TRACE(room.file);
    ++houses;
    ASSERT_TRUE(room.street);
    EXPECT_TRUE(room.street->contains(room.spawn));
    EXPECT_TRUE(std::ranges::none_of(room.enemies, [&](const EnemySpawn& enemy) { return room.street->contains(enemy.position); }));
    const auto& barrier = room.exitBarriers.front();
    const auto out = static_cast<f32>(barrier.exit) * (barrier.sideways ? glm::vec2(1, 0) : glm::vec2(0, 1));
    for (const bool outside : {false, true}) {
      auto state = WalkSession(room, room.spawn).state();
      for (auto& enemy : state.enemies) enemy.corpse = EnemySprite::BackBlunt;
      if (outside) {
        state.enemies.front() = spawnEnemy({EnemyKind::Unarmed, room.spawn, 0}, state.random);
        state.enemies.front().knockedOut = true;
        state.enemies.front().recovery = 1'000;
      } else {
        // Somebody is alive, but not here.
        state.enemies.front().corpse.reset();
      }
      state.weapons.clear();
      WalkSession player(room, barrier.bounds.center() - 20.0F * out, std::move(state));
      player.setInvulnerable(true);
      for (i32 tick = 0; tick < 20; ++tick) player.step({.movement = out});
      EXPECT_EQ(glm::dot(player.position() - barrier.bounds.center(), out) > 0, outside);
    }
  }
  EXPECT_EQ(houses, 15);
}

}
}
