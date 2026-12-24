#include "TestSupport.hpp"

namespace oh::test {
namespace {

constexpr auto entrance = "rmApartment2Entrance.room";
constexpr auto upstairs = "rmApartment2Upstairs.room";

class OverdoseTest : public GameTest {
protected:
  // A player in a room where nobody is left.
  static RoomSession alone(const Room& room, glm::vec2 position, PlayerInventory inventory = {}, f32 facing = 0) {
    auto state = RoomSession(room, position).state();
    for (auto& enemy : state.enemies) enemy.active = false;
    state.weapons.clear();
    return {room, position, std::move(state), inventory, facing};
  }

  // Walks around the walls and turns corners in their middle.
  static void walkAround(GameRun& run, glm::vec2 target, i32 steps = 900) {
    for (i32 tick = 0; tick < steps && glm::distance(run.player().position(), target) > 6; ++tick) {
      const auto& player = run.player();
      const auto path = run.room().geometry(player.state()).navigation.path(player.position(), target);
      run.step({.movement = (path.empty() ? target : path.front()) - player.position()});
    }
  }
};

TEST_F(OverdoseTest, BothFloorsHaveTheirGuards) {
  const auto lower = loadRoom(rooms / entrance);
  const auto upper = loadRoom(rooms / upstairs);
  ASSERT_EQ(lower.id, RoomId::ClinicEntrance);
  ASSERT_EQ(upper.id, RoomId::ClinicFloor);
  EXPECT_EQ(chapterOf(upper.id), Chapter::Overdose);
  const auto count = [](const Room& room, EnemyKind kind) { return std::ranges::count(room.enemies, kind, &EnemySpawn::kind); };
  EXPECT_EQ(lower.enemies.size(), 5u);
  EXPECT_EQ(count(lower, EnemyKind::Guard), 1);
  EXPECT_EQ(count(lower, EnemyKind::Sitting), 1);
  EXPECT_EQ(count(lower, EnemyKind::Smoke), 2);
  EXPECT_EQ(upper.enemies.size(), 10u);
  EXPECT_EQ(count(upper, EnemyKind::Gunman), 3);
  EXPECT_EQ(count(upper, EnemyKind::Mobile), 4);
  EXPECT_EQ(count(upper, EnemyKind::Sentry), 2);
  EXPECT_EQ(lower.glass.size(), 2u);
  EXPECT_EQ(upper.thinWalls.size(), 19u);
  ASSERT_TRUE(upper.token);
  EXPECT_EQ(upper.token->letter, chapterInfo(Chapter::Overdose).letter);

  const RoomSession player(upper, upper.spawn);
  std::vector<WeaponKind> sentries;
  for (const auto& enemy : player.state().enemies) {
    if (enemy.kind == EnemyKind::Sentry) sentries.push_back(enemy.weapon);
  }
  EXPECT_EQ(sentries, (std::vector{WeaponKind::Pistol, WeaponKind::Rifle}));
}

TEST_F(OverdoseTest, EveryStairwayLeadsToItsCounterpart) {
  const auto lower = loadRoom(rooms / entrance);
  ASSERT_EQ(lower.stairs.size(), 2u);
  for (const auto& stairs : lower.stairs) {
    SCOPED_TRACE(stairs.direction.x);
    GameRun run(rooms / entrance);
    run.setTrial(alone(run.room(), stairs.arrow.position - stairs.direction * 40.0F));
    for (i32 tick = 0; tick < 200 && run.room().id == RoomId::ClinicEntrance; ++tick) run.step({.movement = stairs.direction});
    ASSERT_EQ(run.room().id, RoomId::ClinicFloor);
    EXPECT_FALSE(overlaps(run.room(), run.player().position()));
    EXPECT_LT(std::abs(run.player().position().x - stairs.arrow.position.x), 32);
    EXPECT_FALSE(run.player().stairsOpen()) << "The guards upstairs close both ways back";
    EXPECT_EQ(run.player().state().enemies.size(), 10u);
  }
}

TEST_F(OverdoseTest, TheFrontDoorClosesBehindThePlayer) {
  const auto room = loadRoom(rooms / entrance);
  ASSERT_EQ(room.exitBarriers.size(), 1u);
  auto player = alone(room, {240, 490});
  walk(player, {0, -1}, 60);
  EXPECT_LT(player.position().y, 440) << "The barrier lets him in";
  walk(player, {0, 1}, 90);
  EXPECT_LT(player.position().y, 456);
  player.finishMission();
  walk(player, {0, 1}, 60);
  EXPECT_GT(player.position().y, 470);
}

TEST_F(OverdoseTest, WholeMissionCountsForTheProfile) {
  const GameProgress before{.totalScore = 40'000, .chapters = {{{20'000, 10, true}, {20'000, 10, true}}}, .masks = 0b111, .mask = tonyMask};
  GameRun run(rooms / entrance, before);
  // Goes to the closest enemy with the fists of Tony until nobody is left.
  const auto clearFloor = [&] {
    for (i32 tick = 0; tick < 30'000 && run.player().remainingEnemies() > 0; ++tick) {
      run.setInvulnerable(true);
      const auto& player = run.player();
      const EnemyState* target = nullptr;
      f32 nearest = 0;
      std::vector<glm::vec2> way;
      for (const auto& enemy : player.state().enemies) {
        if (!enemy.active || (enemy.corpse && *enemy.corpse != EnemySprite::Crawl)) continue;
        auto path = run.room().geometry(player.state()).navigation.path(player.position(), enemy.position);
        const auto distance = static_cast<f32>(path.size()) * 1'000 + glm::distance(enemy.position, player.position());
        if (target && distance >= nearest) continue;
        target = &enemy;
        nearest = distance;
        way = std::move(path);
      }
      if (!target) break;
      run.step({.movement = (way.empty() ? target->position : way.front()) - player.position(), .look = cursorOver(player, target->position),
                .attackHeld = true, .attackPressed = tick % 20 == 0, .executePressed = target->knockedOut && !player.executing() && tick % 10 == 0});
    }
    EXPECT_EQ(run.player().remainingEnemies(), 0u);
  };
  walkTo(run, {-1, 0}, 240);
  walkTo(run, {0, -1}, 424);
  clearFloor();
  walkAround(run, {490, 68}, 2'000);
  for (i32 tick = 0; tick < 200 && run.room().id == RoomId::ClinicEntrance; ++tick) run.step({.movement = {1, 0}});
  ASSERT_EQ(run.room().id, RoomId::ClinicFloor);
  clearFloor();
  for (i32 tick = 0; tick < 300 && !run.player().missionDone(); ++tick) run.step({});
  ASSERT_TRUE(run.player().missionDone());
  walkAround(run, {160, 68}, 2'000);
  for (i32 tick = 0; tick < 200 && run.room().id == RoomId::ClinicFloor; ++tick) run.step({.movement = {-1, 0}});
  ASSERT_EQ(run.room().id, RoomId::ClinicEntrance);
  walkAround(run, {240, 430}, 2'000);
  walkTo(run, {0, 1}, 480);
  walkTo(run, {1, 0}, 352);
  for (i32 tick = 0; tick < 600 && !run.results(); ++tick) run.step({.movement = {0, 1}});
  ASSERT_TRUE(run.results());
  EXPECT_FALSE(run.results()->preview());
  EXPECT_EQ(run.results()->summary.kills.defeated, 15);
  const auto score = run.results()->summary.total();
  for (i32 tick = 0; tick < 6'000 && run.results(); ++tick) run.step({.attackPressed = tick % 2 == 0});
  EXPECT_EQ(run.room().id, RoomId::VideoStore);
  EXPECT_TRUE(run.progress().record(Chapter::Overdose).cleared);
  EXPECT_EQ(run.progress().record(Chapter::Overdose).highScore, score);
  EXPECT_EQ(run.progress().totalScore, before.totalScore + score);
  EXPECT_FALSE(run.finished());
}

class ThinWallTest : public OverdoseTest {
protected:
  void SetUp() override {
    OverdoseTest::SetUp();
    if (IsSkipped()) return;
    room = loadRoom(rooms / upstairs);
  }

  // A thin wall at y=320..328 is between the player and one enemy below.
  RoomSession besideWall(PlayerInventory inventory, std::optional<EnemySpawn> other = {}) const {
    auto state = alone(room, player).state();
    auto& target = state.enemies.front();
    target = spawnEnemy({EnemyKind::Sentry, victim, 0}, state.random);
    target.wounded = true;
    if (other) state.enemies[1] = spawnEnemy(*other, state.random);
    return {room, player, std::move(state), inventory, 270};
  }

  static constexpr glm::vec2 below{0, 60};
  static constexpr glm::vec2 player{214, 290};
  static constexpr glm::vec2 victim{214, 374};
  Room room;
};

TEST_F(ThinWallTest, StopsPeopleAndGlancesButNotBullets) {
  auto walker = besideWall({});
  for (i32 tick = 0; tick < 60; ++tick) walker.step({.movement = {0, 1}});
  EXPECT_LT(walker.position().y, 320);
  EXPECT_FALSE(walker.state().enemies.front().alerted()) << "He does not see the player";
  EXPECT_FALSE(combatLineClear(room, walker.state(), player, victim));

  auto shooter = besideWall({.weapon = WeaponKind::Pistol, .ammo = 13});
  shooter.step({.look = below, .attackHeld = true, .attackPressed = true});
  EXPECT_EQ(std::ranges::count(shooter.state().sounds, Sound::Silencer), 1);
  bool dust = false;
  for (i32 tick = 0; tick < 20; ++tick) {
    shooter.step({.look = below});
    dust |= std::ranges::contains(shooter.state().effects.particles, EffectSprite::Impact, &Effect::sprite);
  }
  EXPECT_TRUE(dust);
  EXPECT_TRUE(shooter.state().enemies.front().corpse);
  EXPECT_TRUE(std::ranges::contains(shooter.score().summary(0).feats, Feat{Feat::Kind::SneakyShot}));
}

TEST_F(ThinWallTest, WitnessesOfAShotThroughTheWallComeForThePlayer) {
  auto shooter = besideWall({.weapon = WeaponKind::Pistol, .ammo = 13}, EnemySpawn{EnemyKind::Sentry, {244, 384}, 0});
  shooter.step({.look = below, .attackHeld = true, .attackPressed = true});
  for (i32 tick = 0; tick < 10; ++tick) shooter.step({.look = below});
  ASSERT_TRUE(shooter.state().enemies[0].corpse);
  EXPECT_TRUE(shooter.state().enemies[1].alerted());
  EXPECT_EQ(shooter.score().summary(0).boldness, 80) << "The shot makes both of them hunt him, but its own factor is still 1";
}

TEST_F(ThinWallTest, ShotAlarmsWitnessesDuringAnExecution) {
  auto state = besideWall({}, EnemySpawn{EnemyKind::Sentry, {244, 384}, 0}).state();
  auto& body = state.enemies[2];
  body = spawnEnemy({EnemyKind::Unarmed, player + glm::vec2(8, 0), 0}, state.random);
  body.knockedOut = true;
  body.recovery = 600;
  // He has fired it right before.
  state.bullets.push_back({player, player, player, 270, 16});
  RoomSession killer(room, player, std::move(state));
  killer.step({.executePressed = true});
  EXPECT_FALSE(killer.state().enemies[1].alerted());
  for (i32 tick = 0; tick < 10; ++tick) killer.step({});
  ASSERT_TRUE(killer.executing());
  ASSERT_TRUE(killer.state().enemies[0].corpse);
  EXPECT_TRUE(killer.state().enemies[1].alerted());
}

TEST_F(ThinWallTest, ThrownWeaponsBounceOff) {
  auto thrower = besideWall({.weapon = WeaponKind::Bat});
  thrower.step({.look = below, .secondaryPressed = true, .secondaryHeld = true});
  thrower.step({.look = below, .secondaryReleased = true});
  for (i32 tick = 0; tick < 60; ++tick) thrower.step({.look = below});
  ASSERT_EQ(thrower.state().weapons.size(), 1u);
  EXPECT_LT(thrower.state().weapons.front().position.y, 320);
  EXPECT_FALSE(thrower.state().enemies.front().knockedOut);
}

TEST_F(ThinWallTest, PistolIsQuietAndHoldsAShield) {
  const auto alerted = [&](WeaponKind weapon, EnemyKind listener = EnemyKind::Guard) {
    const auto quiet = besideWall({.weapon = weapon, .ammo = magazine(weapon)});
    auto state = quiet.state();
    state.enemies.front().kind = listener;
    RoomSession shooter(room, quiet.position(), std::move(state), quiet.inventory(), quiet.facing());
    // Away from the wall, so nobody is hit.
    shooter.step({.look = glm::vec2(0, -60), .attackHeld = true, .attackPressed = true});
    EXPECT_EQ(shooter.inventory().ammo, magazine(weapon) - 1);
    return shooter.state().enemies.front().alerted();
  };
  EXPECT_TRUE(alerted(WeaponKind::Rifle));
  EXPECT_FALSE(alerted(WeaponKind::Pistol));
  EXPECT_FALSE(alerted(WeaponKind::Rifle, EnemyKind::Sentry)) << "A sentry keeps his place";

  auto state = alone(room, player).state();
  auto& body = state.enemies.front();
  body = spawnEnemy({EnemyKind::Unarmed, player + glm::vec2(8, 0), 0}, state.random);
  body.knockedOut = true;
  body.recovery = 600;
  RoomSession holder(room, player, std::move(state), {.weapon = WeaponKind::Pistol, .ammo = 13});
  holder.step({.executePressed = true});
  ASSERT_TRUE(holder.shielded());
  EXPECT_TRUE(bodySprite(holder).starts_with("sprPHumanShieldSilencer_"));
  holder.step({.attackHeld = true, .attackPressed = true});
  EXPECT_EQ(holder.inventory().ammo, 12);
  EXPECT_TRUE(bodySprite(holder).starts_with("sprPHumanShieldSilencerShoot_"));
}

TEST_F(ThinWallTest, SentryKeepsHisPlaceAndReturnsToIt) {
  auto state = alone(room, {60, 300}).state();
  auto& sentry = state.enemies.front();
  sentry = spawnEnemy({EnemyKind::Sentry, {396, 84}, 0, WeaponKind::Pistol}, state.random);
  RoomSession player(room, {60, 300}, std::move(state));
  for (i32 tick = 0; tick < 400; ++tick) player.step({});
  EXPECT_EQ(player.state().enemies.front().position, glm::vec2(396, 84));

  state = player.state();
  state.enemies.front().position = {396, 140};
  state.enemies.front().mode = EnemyMode::Search;
  RoomSession away(room, {60, 300}, std::move(state));
  for (i32 tick = 0; tick < 400; ++tick) away.step({});
  EXPECT_LT(glm::distance(away.state().enemies.front().position, glm::vec2(396, 84)), 9);
}

class PotTest : public OverdoseTest {
protected:
  void SetUp() override {
    OverdoseTest::SetUp();
    if (!IsSkipped()) room = loadRoom(rooms / upstairs);
  }

  // One enemy stands or lies to the left of the player with the pot.
  RoomSession facing(f32 distance, bool knockedOut = false, glm::vec2 cook = PotTest::cook) const {
    auto state = alone(room, cook).state();
    auto& target = state.enemies.front();
    target = spawnEnemy({EnemyKind::Sentry, cook - glm::vec2(distance, 0), 180}, state.random);
    target.checkDelay = 600;
    if (knockedOut) {
      target.knockedOut = true;
      target.recovery = 600;
      target.direction = 0;
    }
    return {room, cook, std::move(state), {.weapon = WeaponKind::BoilingPot}, 180};
  }

  static constexpr glm::vec2 cook{270, 416};
  static constexpr PlayerInput pour{.look = glm::vec2(-60, 0), .attackHeld = true, .attackPressed = true};
  Room room;
};

TEST_F(PotTest, StandsInTheKitchen) {
  const auto pot = std::ranges::find(room.weapons, WeaponKind::BoilingPot, &WeaponDrop::kind);
  ASSERT_NE(pot, room.weapons.end());
  auto player = alone(room, pot->position + glm::vec2(0, 24));
  auto state = player.state();
  state.weapons = {*pot};
  RoomSession cook(room, player.position(), std::move(state));
  bool steam = false;
  for (i32 tick = 0; tick < 60; ++tick) {
    cook.step({});
    steam |= std::ranges::contains(cook.state().effects.particles, EffectSprite::Steam, &Effect::sprite);
  }
  EXPECT_TRUE(steam);
  cook.step({.secondaryPressed = true, .secondaryHeld = true});
  cook.step({.secondaryReleased = true});
  EXPECT_EQ(cook.inventory().weapon, WeaponKind::BoilingPot);
  EXPECT_TRUE(bodySprite(cook).starts_with("sprPWalkBoilingPot_"));
}

TEST_F(PotTest, WaterScaldsAnEnemyAndLeavesTheEmptyPot) {
  auto player = facing(60);
  player.step(pour);
  EXPECT_GE(player.state().water.size(), 3u);
  bool heard = false;
  for (i32 tick = 0; tick < 30; ++tick) {
    player.step({.look = glm::vec2(-60, 0)});
    heard |= std::ranges::contains(player.state().sounds, Sound::Scald);
  }
  EXPECT_TRUE(heard);
  EXPECT_EQ(player.state().enemies.front().corpse, EnemySprite::DeadScalded);
  EXPECT_EQ(player.state().weapons.size(), 1u) << "He drops his gun";
  EXPECT_EQ(player.inventory().weapon, WeaponKind::Pot);
  EXPECT_TRUE(player.state().water.empty());
  // There is water only once.
  player.step(pour);
  EXPECT_TRUE(player.attacking());
  EXPECT_TRUE(player.state().water.empty());
}

TEST_F(PotTest, WaterFallsBeforeItReachesADistantEnemy) {
  auto player = facing(180, false, {340, 416});
  player.step(pour);
  for (i32 tick = 0; tick < 30; ++tick) player.step({.look = glm::vec2(-60, 0)});
  EXPECT_FALSE(player.state().enemies.front().corpse);
  EXPECT_TRUE(std::ranges::contains(player.state().effects.stains, EffectSprite::Puddle, &Effect::sprite));
}

TEST_F(PotTest, ExecutionPoursTheWaterOverTheFace) {
  auto player = facing(8, true);
  player.step({.executePressed = true});
  ASSERT_TRUE(player.executing());
  EXPECT_TRUE(bodySprite(player).starts_with("sprPKillBoilingPot_"));
  for (i32 tick = 0; tick < 120 && player.executing(); ++tick) player.step({});
  EXPECT_FALSE(player.executing());
  EXPECT_EQ(player.state().enemies.front().corpse, EnemySprite::DeadScalded);
  EXPECT_EQ(player.inventory().weapon, WeaponKind::Pot);
  EXPECT_TRUE(std::ranges::contains(player.score().summary(0).feats, Feat{Feat::Kind::Execution}));
}

TEST_F(PotTest, UnarmedEnemyLeavesAPotOnTheFloor) {
  auto state = alone(room, {60, 300}).state();
  state.enemies.front() = spawnEnemy({EnemyKind::Unarmed, cook, 0}, state.random);
  state.weapons = {{WeaponKind::Pot, cook - glm::vec2(30, 0), 0, 0, 0, 1, 1, 0}};
  RoomSession player(room, {60, 300}, std::move(state));
  for (i32 tick = 0; tick < 120; ++tick) player.step({});
  EXPECT_EQ(player.state().weapons.size(), 1u);
  EXPECT_EQ(player.state().enemies.front().weapon, WeaponKind::None);
}

TEST_F(OverdoseTest, DeadManInTheLivingRoomHasTheMaskOfEarl) {
  GameRun run(rooms / upstairs);
  ASSERT_EQ(run.room().hiddenMasks.size(), 1u);
  EXPECT_EQ(run.room().hiddenMasks.front().mask, earlMask);
  const auto heads = [](const RoomSession& player) {
    std::vector<SpriteDraw> draws;
    player.appendRoomDraws(draws, false);
    return std::ranges::count_if(draws, [](const SpriteDraw& draw) { return draw.texture == "sprWalrusDead_1"; });
  };
  run.setInvulnerable(true);
  EXPECT_EQ(heads(run.player()), 1);
  walkAround(run, {364, 408});
  walkTo(run, {0, -1}, 376);
  auto rasmus = run.player();
  rasmus.wearMask(rasmusMask);
  EXPECT_GT(heads(rasmus), 1) << "It floats over its shadow for an eye for secrets";
  run.step({.look = glm::vec2(0, -60), .secondaryPressed = true, .secondaryHeld = true});
  run.step({.look = glm::vec2(0, -60), .secondaryReleased = true});
  EXPECT_TRUE(std::ranges::contains(run.sounds(), Sound::Letter));
  EXPECT_TRUE(run.player().state().masksTaken.test(earlMask));
  EXPECT_EQ(heads(run.player()), 0);
  for (i32 tick = 0; tick < 30; ++tick) run.step({});
  std::vector<SpriteDraw> hud;
  run.player().appendHudDraws(hud, {480, 270}, {});
  EXPECT_GT(std::ranges::count(hud, std::filesystem::path("fntCheckpoint"), &SpriteDraw::texture), 6) << "The name of the mask with quotes";
  EXPECT_TRUE(run.progress().masks.test(earlMask));
  run.retry();
  EXPECT_TRUE(run.player().state().masksTaken.test(earlMask));
}

TEST_F(OverdoseTest, EarlSurvivesTwoBullets) {
  const auto room = loadRoom(rooms / upstairs);
  for (u32 seed = 0; seed < 20; ++seed) {
    const glm::vec2 place{270, 416};
    // The bullets arrive one after another.
    const auto survives = [&](i32 bullets) {
      auto state = alone(room, place).state();
      state.random.seed(seed);
      for (i32 index = 1; index <= bullets; ++index) {
        const auto origin = place + glm::vec2(32 * index, 0);
        state.bullets.push_back({origin, origin, origin, 180, 16, true});
      }
      RoomSession player(room, place, std::move(state));
      player.wearMask(earlMask);
      for (i32 tick = 0; tick < 12; ++tick) player.step({});
      EXPECT_TRUE(player.state().bullets.empty());
      return !player.dead();
    };
    EXPECT_TRUE(survives(2));
    EXPECT_FALSE(survives(3));
  }
}

TEST_F(OverdoseTest, AubreyFindsOnlyGuns) {
  const auto room = loadRoom(rooms / upstairs);
  for (u32 visit = 0; visit < 20; ++visit) {
    auto state = RoomSession(room, room.spawn).state();
    for (auto& weapon : state.weapons) {
      if (!weapon.untouched) continue;
      weapon.kind = static_cast<WeaponKind>(visit % 7);
      weapon.ammo = magazine(weapon.kind);
    }
    state.random.seed(visit);
    RoomSession player(room, room.spawn, std::move(state));
    player.wearMask(aubreyMask);
    i32 guns = 0;
    for (const auto& weapon : player.state().weapons) {
      if (!weapon.untouched) continue;
      ++guns;
      EXPECT_TRUE(isGun(weapon.kind));
      EXPECT_EQ(weapon.ammo, magazine(weapon.kind));
    }
    EXPECT_EQ(guns, 2);
    EXPECT_TRUE(std::ranges::contains(player.state().weapons, WeaponKind::BoilingPot, &WeaponDrop::kind)) << "Her power leaves the kitchen alone";
  }
}

TEST_F(OverdoseTest, MissionLeadsBackToTheCar) {
  GameRun run(rooms / entrance);
  EXPECT_EQ(run.music(), Music::Hotline);
  run.setTrial(alone(run.room(), run.room().spawn));
  EXPECT_FALSE(run.player().carReady());
  walkAround(run, {240, 430});
  walkAround(run, {160, 68});
  for (i32 tick = 0; tick < 200 && run.room().id == RoomId::ClinicEntrance; ++tick) run.step({.movement = {-1, 0}});
  ASSERT_EQ(run.room().id, RoomId::ClinicFloor);

  auto state = alone(run.room(), {490, 270}).state();
  auto& last = state.enemies.front();
  last = spawnEnemy({EnemyKind::Unarmed, {498, 270}, 0}, state.random);
  last.knockedOut = true;
  last.recovery = 600;
  run.setTrial(RoomSession(run.room(), {490, 270}, std::move(state), {.weapon = WeaponKind::Knife}));
  run.step({.executePressed = true});
  for (i32 tick = 0; tick < 120; ++tick) run.step({});
  ASSERT_TRUE(run.player().missionDone());
  EXPECT_EQ(run.music(), Music::Static);

  // He leaves by the other stairs.
  walkAround(run, {490, 68});
  for (i32 tick = 0; tick < 200 && run.room().id == RoomId::ClinicFloor; ++tick) run.step({.movement = {1, 0}});
  ASSERT_EQ(run.room().id, RoomId::ClinicEntrance);
  EXPECT_GT(run.player().position().x, 480);
  EXPECT_TRUE(run.player().carReady());
  walkAround(run, {240, 430});
  walkTo(run, {0, 1}, 480);
  walkTo(run, {1, 0}, 352);
  for (i32 tick = 0; tick < 600 && !run.results(); ++tick) run.step({.movement = {0, 1}});
  ASSERT_TRUE(run.results());
  EXPECT_EQ(run.results()->summary.chapter, Chapter::Overdose);
}

}
}
