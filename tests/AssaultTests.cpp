#include "MissionBot.hpp"
#include "scene/Angles.hpp"
#include "scene/Home.hpp"
#include "scene/Mask.hpp"
#include "scene/Station.hpp"
#include "scene/Wardrobe.hpp"
#include "scene/WornMask.hpp"

namespace oh::test {
namespace {

// Walks straight from one point to the next one.
void walkAlong(GameRun& run, std::initializer_list<glm::vec2> points) {
  for (const auto point : points) {
    for (i32 tick = 0; tick < 400 && glm::distance(run.player().position(), point) > 4; ++tick) run.step({.movement = point - run.player().position()});
    ASSERT_LE(glm::distance(run.player().position(), point), 4) << point.x << ' ' << point.y;
  }
}

class StationTest : public GameTest {
protected:
  // Only this one is left on the floor, and he stands still.
  static RoomState alone(const Room& room, const EnemySpawn& spawn) {
    auto state = RoomSession(room, room.spawn).state();
    for (auto& enemy : state.enemies) enemy.active = false;
    state.weapons.clear();
    state.enemies.front() = spawnEnemy(spawn, state.random);
    return state;
  }

  static const EnemyState& first(const RoomSession& player) { return player.state().enemies.front(); }

  static std::vector<std::string> enemyPictures(const RoomSession& player) {
    std::vector<SpriteDraw> draws;
    player.appendEnemyDraws(draws);
    std::vector<std::string> names;
    for (const auto& draw : draws) names.push_back(draw.texture.filename().string());
    return names;
  }

  static bool shows(const RoomSession& player, std::string_view sprite) {
    return std::ranges::any_of(enemyPictures(player), [&](const std::string& name) { return name.starts_with(sprite); });
  }

  // Nobody lives on the third floor any more.
  static RoomState quiet(const Room& room) {
    auto state = RoomSession(room, room.spawn).state();
    for (auto& enemy : state.enemies) enemy.active = false;
    findScene<StationScene>(state.scenes)->prison->chief = PrisonState::Chief::Over;
    return state;
  }

  static constexpr glm::vec2 corridor{276, 440};
  static constexpr glm::vec2 cellDoor{528, 209};
};

TEST_F(GameTest, FourteenthMorningBeginsInTheGownOfTheHospital) {
  EXPECT_EQ(chapterInfo(Chapter::Assault).intro, RoomId::FourteenthHomeHall);
  GameRun run(rooms / "rmSequence12.room");
  run.startMission(rooms / "rmSequence13Downstairs.room");
  EXPECT_EQ(run.music(), Music::TurfIntro);
  ASSERT_TRUE(run.player().dateFade()) << "The day begins in the hall";
  const auto street = run.player().position();
  for (i32 tick = 0; tick < 90; ++tick) run.step({.movement = {0, 1}});
  EXPECT_EQ(run.player().position(), street) << "The picture is still black";
  for (i32 tick = 0; tick < 120; ++tick) run.step({});
  EXPECT_LE(run.player().position().y, 224) << "He comes in by himself";
  EXPECT_EQ(run.player().position().x, street.x);
  EXPECT_EQ(bodySprite(run.player()).substr(0, 12), "sprPWalkHosp");
  for (i32 tick = 0; tick < 150; ++tick) run.step({});
  EXPECT_FALSE(run.player().carReady());
  walkAlong(run, {{604, 208}});
  const auto pace = [&](glm::vec2 direction) {
    for (i32 tick = 0; tick < 10; ++tick) run.step({.movement = direction});
    const auto before = run.player().position();
    run.step({.movement = direction});
    return glm::distance(run.player().position(), before);
  };
  EXPECT_FLOAT_EQ(pace({-1, 0}), 2) << "He is still weak";
  walkAlong(run, {{380, 208}, {380, 60}});
  for (i32 tick = 0; tick < 200 && run.room().id == RoomId::FourteenthHomeHall; ++tick) run.step({.movement = {1, 0}});
  ASSERT_EQ(run.room().id, RoomId::FourteenthHome);

  EXPECT_EQ(run.music(), Music::TurfIntro);
  EXPECT_FALSE(findScene<HomeScene>(run.player().state().scenes)->home.machineOn) << "Nobody has called";
  EXPECT_TRUE(roomDraws(run.player(), "sprGoArrow_").empty());
  for (i32 tick = 0; tick < 40; ++tick) run.step({});
  walkAlong(run, {{550, 60}, {550, 122}, {352, 122}});
  // The tape holds him, wherever he walks against it.
  walkAlong(run, {{330, 230}});
  std::vector<Sound> heard;
  for (i32 tick = 0; tick < 30 && !findScene<WardrobeScene>(run.player().state().scenes)->wardrobe.tearing; ++tick) run.step({.movement = {0, 1}});
  ASSERT_TRUE(findScene<WardrobeScene>(run.player().state().scenes)->wardrobe.tearing);
  EXPECT_EQ(bodySprite(run.player()).substr(0, 11), "sprPRipPoli");
  for (i32 tick = 0; tick < 100 && findScene<WardrobeScene>(run.player().state().scenes)->wardrobe.tearing; ++tick) {
    run.step({.movement = {0, 1}});
    heard.insert(heard.end(), run.sounds().begin(), run.sounds().end());
  }
  EXPECT_EQ(std::ranges::count(heard, Sound::Box), 1);
  EXPECT_FALSE(roomDraws(run.player(), "sprPoliceTapeRipped_").empty());
  walkAlong(run, {{336, 296}, {336, 340}});

  EXPECT_TRUE(roomDraws(run.player(), "sprPlayerJacket_").empty());
  const auto click = [&] {
    run.step({.look = glm::vec2(30, 4)});
    run.step({.look = glm::vec2(30, 4), .attackPressed = true});
  };
  click();
  EXPECT_FALSE(roomDraws(run.player(), "sprPlayerJacket_").empty());
  EXPECT_FALSE(roomDraws(run.player(), "sprPlayerPants_").empty());
  click();
  EXPECT_FALSE(run.player().inventory().order) << "The clothes have only just fallen out";
  for (i32 tick = 0; tick < 12; ++tick) run.step({});
  click();
  EXPECT_TRUE(run.player().inventory().order);
  EXPECT_TRUE(run.noisy());
  EXPECT_EQ(bodySprite(run.player()).substr(0, 12), "sprPWalkUnar");
  EXPECT_TRUE(roomDraws(run.player(), "sprPlayerJacket_").empty());
  EXPECT_FALSE(roomDraws(run.player(), "sprGoArrow_").empty());
  for (i32 tick = 0; tick < 12; ++tick) run.step({});
  EXPECT_FALSE(run.noisy());

  walkAlong(run, {{336, 296}, {336, 230}, {352, 122}});
  EXPECT_FLOAT_EQ(pace({1, 0}), 3) << "In his own clothes he walks as always";
  walkAlong(run, {{550, 122}, {550, 60}});
  for (i32 tick = 0; tick < 200 && run.room().id == RoomId::FourteenthHome; ++tick) run.step({.movement = {-1, 0}});
  ASSERT_EQ(run.room().id, RoomId::FourteenthHomeHall);
  EXPECT_FALSE(run.player().dateFade());
  EXPECT_EQ(bodySprite(run.player()).substr(0, 12), "sprPWalkUnar");
  EXPECT_TRUE(run.player().carReady());
  walkAlong(run, {{380, 60}, {380, 210}, {600, 210}});
  const auto& door = run.room().car->doorway;
  for (i32 tick = 0; tick < 400 && !run.chapterTitle(); ++tick) {
    const auto up = (door.top + door.bottom) * 0.5F - run.player().position().y;
    run.step({.movement = std::abs(up) > 4 && run.player().car().phase == CarPhase::Parked ? glm::vec2(0, up) : glm::vec2(1, 0)});
  }
  ASSERT_TRUE(run.chapterTitle());
  EXPECT_EQ(run.chapterTitle()->chapter(), Chapter::Assault);
  EXPECT_EQ(run.music(), Music::Knock);
  for (i32 tick = 0; tick < 2'000 && run.chapterTitle(); ++tick) run.step({});
  EXPECT_EQ(run.room().id, RoomId::PoliceEntrance);
  EXPECT_EQ(run.player().hud().title(), chapterText(Chapter::Assault).street);
}

TEST_F(StationTest, PoliceWearTheirUniformInEveryPose) {
  for (const auto id : {RoomId::PoliceEntrance, RoomId::PoliceFloor2, RoomId::PoliceFloor3}) {
    const auto room = loadRoom(roomPath(rooms, id));
    const RoomSession player(room, room.spawn);
    for (const auto& enemy : player.state().enemies) {
      const auto& weapon = enemy.weapon;
      if (enemy.kind == EnemyKind::Chief) {
        EXPECT_EQ(weapon, WeaponKind::SubmachineGun);
        continue;
      }
      EXPECT_TRUE(enemy.police);
      if (enemy.kind == EnemyKind::Brute) continue;
      const bool melee = enemy.kind == EnemyKind::Mobile || enemy.kind == EnemyKind::Stationary;
      if (melee) EXPECT_EQ(weapon, WeaponKind::NightStick);
      else EXPECT_TRUE(weapon == WeaponKind::Rifle || weapon == WeaponKind::Shotgun);
    }
    for (const auto& name : enemyPictures(player)) {
      EXPECT_TRUE(name.starts_with("sprPolice") || name.starts_with("sprPInspector") || name.starts_with("sprChief") ||
                  name.starts_with("sprEFatLegs") || name.starts_with("builtin:light")) << name;
    }
  }
}

TEST_F(StationTest, PoliceDieInTheirOwnWay) {
  const auto room = loadRoom(rooms / "rmPoliceHQFloor1.room");
  struct Case {
    PlayerInventory weapon;
    std::string_view body;
  };
  for (const auto& [weapon, body] : {Case{{WeaponKind::Rifle, 24}, "sprPolice"}, Case{{WeaponKind::NightStick}, "sprPolice"}, Case{{WeaponKind::Shotgun, 6}, "sprPolice"}}) {
    auto state = alone(room, {.kind = EnemyKind::Sentry, .position = corridor + glm::vec2(26, 0), .direction = 0, .police = true});
    state.enemies.front().checkDelay = 400;
    const auto gun = state.enemies.front().weapon;
    RoomSession player(room, corridor, std::move(state), weapon);
    for (i32 tick = 0; tick < 90 && !first(player).corpse; ++tick) player.step({.look = glm::vec2(40, 0), .attackHeld = true});
    ASSERT_TRUE(first(player).corpse);
    EXPECT_EQ(player.state().effects.flash > 0, weapon.weapon == WeaponKind::NightStick) << "The source has no flash for a shot policeman";
    EXPECT_TRUE(shows(player, body));
    EXPECT_TRUE(std::ranges::contains(player.state().weapons, gun, &WeaponDrop::kind));
    EXPECT_TRUE(std::ranges::contains(player.state().effects.stains, EffectSprite::PoliceHat, &Effect::sprite)) << "His hat falls off";
  }
}

TEST_F(StationTest, EveryBulletInAPolicemanBringsPoints) {
  const auto room = loadRoom(rooms / "rmPoliceHQFloor1.room");
  for (const auto kind : {EnemyKind::Sentry, EnemyKind::Unarmed}) {
    for (const i32 bullets : {1, 3}) {
      SCOPED_TRACE(testing::Message() << static_cast<i32>(kind) << ", bullets " << bullets);
      auto state = alone(room, {.kind = kind, .position = corridor, .direction = 0, .police = true});
      state.sureShots = true;
      // Another one hunts the player, so the factor is 2.
      state.enemies[1] = spawnEnemy({.kind = EnemyKind::Sentry, .position = corridor + glm::vec2(0, -80), .direction = 0, .police = true}, state.random);
      state.enemies[1].mode = EnemyMode::Charge;
      state.bullets.assign(static_cast<usize>(bullets), {.position = corridor, .previous = corridor, .origin = corridor, .direction = 0, .speed = 16});
      MissionScore score;
      stepBullets(room, std::nullopt, state, score);
      ASSERT_TRUE(state.enemies.front().corpse);
      const auto results = score.summary(0);
      EXPECT_EQ(results.kills.points, 100 + 20 * bullets);
      EXPECT_EQ(results.boldness, (kind == EnemyKind::Unarmed ? 40 : 80) * 2) << "Half as much for a man without a weapon";
      EXPECT_TRUE(results.feats.empty());
      EXPECT_EQ(state.effects.flash, 0);
    }
  }
}

TEST_F(StationTest, PoliceLieDownAndAreFinishedButNeverHeld) {
  const auto room = loadRoom(rooms / "rmPoliceHQFloor1.room");
  const auto knockedOut = [&] {
    auto state = alone(room, {.kind = EnemyKind::Gunman, .position = corridor + glm::vec2(8, 0), .direction = 0, .police = true});
    auto& enemy = state.enemies.front();
    enemy.knockedOut = true;
    enemy.weapon = WeaponKind::None;
    enemy.frame = 1;
    enemy.recovery = 2'000;
    return state;
  };
  struct Case {
    PlayerInventory weapon;
    std::string_view picture;
    EnemySprite body;
    WeaponKind left;
  };
  for (const auto& [weapon, picture, body, left] : {Case{{}, "sprPAttackBashPolice_", EnemySprite::PoliceBashed, WeaponKind::None},
                                                    Case{{WeaponKind::NightStick}, "sprPNightStickKill_", EnemySprite::PoliceBluntKill, WeaponKind::NightStick},
                                                    Case{{WeaponKind::Drill}, "sprPDrillKillPolice_", EnemySprite::PoliceDrilled, WeaponKind::Drill},
                                                    Case{{WeaponKind::SubmachineGun, 10}, "sprPAttackBashPolice_", EnemySprite::PoliceBashed, WeaponKind::None}}) {
    RoomSession player(room, corridor, knockedOut(), weapon);
    EXPECT_TRUE(shows(player, "sprPoliceGetUp_"));
    player.step({.executePressed = true});
    ASSERT_TRUE(player.executing()) << picture;
    EXPECT_FALSE(player.shielded());
    EXPECT_TRUE(bodySprite(player).starts_with(picture)) << bodySprite(player);
    EXPECT_TRUE(std::ranges::contains(player.state().effects.stains, EffectSprite::PoliceHat, &Effect::sprite));
    for (i32 tick = 0; tick < 600 && player.executing(); ++tick) player.step({.attackPressed = tick % 10 == 0});
    EXPECT_EQ(first(player).corpse, body);
    EXPECT_EQ(player.inventory().weapon, left);
  }

  // Nobody gets behind somebody from the police either.
  auto state = alone(room, {.kind = EnemyKind::Sentry, .position = corridor + glm::vec2(14, 0), .direction = 0, .police = true});
  state.enemies.front().checkDelay = 400;
  RoomSession player(room, corridor, std::move(state));
  player.step({.look = glm::vec2(40, 0)});
  player.step({.look = glm::vec2(40, 0), .executePressed = true});
  EXPECT_FALSE(player.executing());
}

TEST_F(StationTest, UnarmedPoliceTakeOnlyTheirOwnWeapons) {
  const auto room = loadRoom(rooms / "rmPoliceHQFloor1.room");
  const auto takes = [&](WeaponKind kind) {
    auto state = alone(room, {.kind = EnemyKind::Unarmed, .position = corridor, .direction = 0, .police = true});
    state.weapons = {{kind, corridor + glm::vec2(0, 40), 0, 0, 0, 1, 1, 6}};
    RoomSession player(room, room.spawn, std::move(state));
    for (i32 tick = 0; tick < 120; ++tick) player.step({});
    EXPECT_TRUE(shows(player, "sprPolice"));
    return first(player).weapon == kind;
  };
  EXPECT_TRUE(takes(WeaponKind::Rifle));
  EXPECT_TRUE(takes(WeaponKind::Shotgun));
  EXPECT_TRUE(takes(WeaponKind::NightStick));
  EXPECT_FALSE(takes(WeaponKind::Bat));
  EXPECT_FALSE(takes(WeaponKind::SubmachineGun));
}

TEST_F(StationTest, MetalDetectorsCallThePolice) {
  const auto room = loadRoom(rooms / "rmPoliceHQFloor1.room");
  ASSERT_EQ(findArt<StationArt>(room.scenes)->detectors.size(), 4u);
  const auto gate = findArt<StationArt>(room.scenes)->detectors.front().bounds.center();
  const auto passes = [&](PlayerInventory inventory) {
    auto state = alone(room, {.kind = EnemyKind::Sentry, .position = {100, 340}, .direction = 90, .police = true});
    state.enemies.front().checkDelay = 4'000;
    RoomSession player(room, gate + glm::vec2(26, 0), std::move(state), inventory);
    player.setInvulnerable(true);
    i32 alarms = 0;
    i32 rings = 0;
    bool called = false;
    for (i32 tick = 0; tick < 300; ++tick) {
      player.step({.movement = {tick < 20 ? -1.0F : 0.0F, 0}});
      alarms += static_cast<i32>(std::ranges::count(player.state().sounds, Sound::Alarm));
      rings += player.ringing();
      called |= first(player).mode == EnemyMode::Navigate;
      EXPECT_EQ(player.ringing(), !roomDraws(player, "sprMetalDetectorAlarm_").empty());
    }
    EXPECT_EQ(alarms, rings > 0 ? 1 : 0);
    EXPECT_EQ(called, rings > 0);
    EXPECT_TRUE(rings == 0 || (rings > 180 && rings < 240)) << rings;
    return rings > 0;
  };
  for (const auto weapon : {WeaponKind::None, WeaponKind::Bat, WeaponKind::Cue, WeaponKind::BrokenCue, WeaponKind::NightStick}) EXPECT_FALSE(passes({weapon}));
  for (const auto weapon : {WeaponKind::Rifle, WeaponKind::Shotgun, WeaponKind::Knife, WeaponKind::Drill, WeaponKind::SubmachineGun}) EXPECT_TRUE(passes({weapon}));
}

// Nobody may stand in a wall or behind a piece of furniture where he never sees the player.
TEST_F(StationTest, EverybodyAtTheStationNoticesThePlayer) {
  for (const auto id : {RoomId::PoliceEntrance, RoomId::PoliceFloor2, RoomId::PoliceFloor3}) {
    const auto room = loadRoom(roomPath(rooms, id));
    for (const auto& spawn : room.enemies) {
      if (spawn.kind == EnemyKind::Chief) continue;
      SCOPED_TRACE(fmt::format("{} at {}, {}", roomName(id), spawn.position.x, spawn.position.y));
      i32 visible = 0;
      i32 noticed = 0;
      for (f32 angle = 0; angle < 360; angle += 30) {
        const auto place = spawn.position + 40.0F * directionVector(angle);
        auto state = alone(room, spawn);
        if (findScene<StationScene>(state.scenes)->prison) findScene<StationScene>(state.scenes)->prison->chief = PrisonState::Chief::Over;
        if (overlaps(room, place) || !combatLineClear(room, state, spawn.position, place)) continue;
        ++visible;
        RoomSession player(room, place, std::move(state));
        player.setInvulnerable(true);
        bool alert = false;
        for (i32 tick = 0; tick < 90; ++tick) {
          player.step({});
          alert |= first(player).alerted();
        }
        noticed += alert;
      }
      EXPECT_GT(visible, 0);
      EXPECT_GE(noticed * 4, visible * 3) << noticed << " of " << visible;
    }
  }
}

// The desks have room for somebody between their parts.
TEST_F(StationTest, ReceptionDesksAreOpenInside) {
  const auto first = loadRoom(rooms / "rmPoliceHQFloor1.room");
  auto inside = movementSession(first, {150, 252});
  for (i32 tick = 0; tick < 80; ++tick) inside.step({{1, 0}});
  EXPECT_GT(inside.position().x, 380) << "Through both gates";
  const auto second = loadRoom(rooms / "rmPoliceHQFloor2.room");
  auto behind = movementSession(second, {320, 575});
  for (i32 tick = 0; tick < 30; ++tick) behind.step({{0, -1}});
  EXPECT_LT(behind.position().y, 562);
  EXPECT_GT(behind.position().y, 548);
}

TEST_F(StationTest, OnlyBulletsStopAnInspector) {
  const auto room = loadRoom(rooms / "rmPoliceHQFloor2.room");
  EXPECT_EQ(std::ranges::count_if(room.enemies, [](const EnemySpawn& enemy) { return enemy.kind == EnemyKind::Brute && enemy.police; }), 3);
  const auto hall = loadRoom(rooms / "rmPoliceHQFloor1.room");
  auto blow = alone(hall, {.kind = EnemyKind::Brute, .position = corridor + glm::vec2(20, 0), .direction = 180, .police = true});
  RoomSession player(hall, corridor, std::move(blow), {WeaponKind::NightStick});
  player.setInvulnerable(true);
  for (i32 tick = 0; tick < 100; ++tick) player.step({.look = glm::vec2(40, 0), .attackHeld = true});
  EXPECT_FALSE(first(player).corpse || first(player).knockedOut);

  auto shot = alone(hall, {.kind = EnemyKind::Brute, .position = corridor + glm::vec2(0, -60), .direction = 270, .police = true});
  shot.enemies.front().speed = 0;
  RoomSession gunman(hall, corridor, std::move(shot), {WeaponKind::Rifle, 1'000});
  gunman.setInvulnerable(true);
  for (i32 tick = 0; tick < 400 && !first(gunman).corpse; ++tick) {
    gunman.step({.look = first(gunman).position - gunman.position(), .attackHeld = true});
    EXPECT_TRUE(shows(gunman, "sprPInspector"));
  }
  ASSERT_TRUE(first(gunman).corpse);
  for (i32 tick = 0; tick < 200; ++tick) gunman.step({});
  EXPECT_EQ(first(gunman).corpse, EnemySprite::InspectorDead);
  EXPECT_TRUE(std::ranges::contains(gunman.state().effects.stains, EffectSprite::InspectorHat, &Effect::sprite));
  EXPECT_EQ(gunman.remainingEnemies(), 0u);
}

TEST_F(StationTest, InspectorKillsWithElectricity) {
  const auto room = loadRoom(rooms / "rmPoliceHQFloor1.room");
  RoomSession player(room, corridor, alone(room, {.kind = EnemyKind::Brute, .position = corridor + glm::vec2(0, -60), .direction = 270, .police = true}));
  bool electric = false;
  bool sparks = false;
  for (i32 tick = 0; tick < 300 && !player.dead(); ++tick) {
    player.step({});
    electric |= std::ranges::contains(player.state().sounds, Sound::Electric);
    sparks |= std::ranges::contains(player.state().effects.particles, EffectSprite::Spark, &Effect::sprite);
  }
  EXPECT_TRUE(player.dead());
  EXPECT_TRUE(electric);
  EXPECT_TRUE(sparks);
  for (i32 tick = 0; tick < 60; ++tick) player.step({});
  EXPECT_FALSE(std::ranges::contains(player.state().effects.particles, EffectSprite::SparkLight, &Effect::sprite));
}

TEST_F(StationTest, DoorsDoNotKnockAnInspectorOut) {
  const auto room = loadRoom(rooms / "rmPoliceHQFloor1.room");
  DoorState door;
  door.swingSpeed = 7;
  door.swinger = DoorState::Swinger::Player;
  const auto& definition = room.doors.front();
  const auto shape = collisionShape(room.playerMask, definition.draw.position + (definition.horizontal ? glm::vec2(16, 0) : glm::vec2(0, 16)));
  EXPECT_EQ(door.contactEnemy(definition, definition.draw.position, shape, true), DoorState::EnemyContact::Opened);
}

TEST_F(StationTest, ChiefSpeaksToHisMenBeforeTheElevatorOpens) {
  GameRun run(rooms / "rmPoliceHQFloor3.room");
  const auto place = run.player().position();
  EXPECT_EQ(place, run.room().elevators.front().floor.position);
  for (i32 tick = 0; tick < 60 && !run.player().talking(); ++tick) run.step({.movement = {-1, 0}});
  ASSERT_TRUE(run.player().talking());
  EXPECT_LT(glm::distance(run.player().position(), place), 20);
  const auto chief = [&]() -> const EnemyState& {
    return *std::ranges::find(run.player().state().enemies, EnemyKind::Chief, &EnemyState::kind);
  };
  for (i32 tick = 0; tick < 200; ++tick) {
    run.step({.movement = {-1, 0}, .attackHeld = true});
    EXPECT_FALSE(run.player().state().elevators.front().open()) << "The player must not be shot while he listens";
  }
  EXPECT_LT(std::abs(viewOffset(run.player(), chief().position).x), 240) << "The camera shows the chief";
  EXPECT_EQ(chief().mode, EnemyMode::Idle);
  // R starts in front of him again.
  run.retry();
  EXPECT_FALSE(run.player().talking());
  for (i32 tick = 0; tick < 60 && !run.player().talking(); ++tick) run.step({});
  ASSERT_TRUE(run.player().talking());
  finishConversation(run);
  EXPECT_EQ(chief().mode, EnemyMode::Idle);
  for (i32 tick = 0; tick < 20; ++tick) run.step({});
  EXPECT_EQ(chief().mode, EnemyMode::Rise);
  for (i32 tick = 0; tick < 100; ++tick) run.step({});
  EXPECT_EQ(chief().mode, EnemyMode::Patrol);
  EXPECT_EQ(static_cast<i32>(chief().frame), 16);
  EXPECT_TRUE(run.player().state().elevators.front().open());
  EXPECT_FALSE(run.player().talking());
}

TEST_F(StationTest, ChiefSpeaksOnlyOnceIfThePlayerWants) {
  GameRun run(rooms / "rmPoliceHQFloor3.room");
  rewindOpenings(run);
  for (i32 tick = 0; tick < 60 && !run.player().talking(); ++tick) run.step({});
  ASSERT_TRUE(run.player().conversation());
  run.retry();
  expectRewind(run);
  EXPECT_FALSE(run.player().state().elevators.front().open()) << "His men still have to take their places";
  for (i32 tick = 0; tick < 120; ++tick) run.step({});
  EXPECT_TRUE(run.player().state().elevators.front().open());
}

// The source makes a new player after the speech.
TEST_F(StationTest, SpeechOfTheChiefHealsThePlayer) {
  const auto room = loadRoom(rooms / "rmPoliceHQFloor3.room");
  RoomSession player(room, room.spawn);
  player.setWounds(1);
  for (i32 tick = 0; tick < 1'000 && findScene<StationScene>(player.state().scenes)->prison->chief != PrisonState::Chief::Over; ++tick) {
    EXPECT_EQ(player.wounds(), 1);
    player.step({.attackPressed = tick % 12 == 0});
  }
  EXPECT_EQ(findScene<StationScene>(player.state().scenes)->prison->chief, PrisonState::Chief::Over);
  EXPECT_EQ(player.wounds(), 0);
}

TEST_F(StationTest, ChiefFiresTwoGunsUntilHeIsFullOfBullets) {
  const auto room = loadRoom(rooms / "rmPoliceHQFloor3.room");
  constexpr glm::vec2 place{304, 420};
  auto state = quiet(room);
  auto& spawned = *std::ranges::find(state.enemies, EnemyKind::Chief, &EnemyState::kind);
  const auto index = static_cast<usize>(&spawned - state.enemies.data());
  spawned.active = true;
  spawned.mode = EnemyMode::Patrol;
  spawned.frame = 16;
  RoomSession player(room, place, state, {WeaponKind::Rifle, 1'000});
  player.setInvulnerable(true);
  i32 shots = 0;
  for (i32 tick = 0; tick < 120; ++tick) {
    player.step({.look = glm::vec2(0, -40)});
    shots += static_cast<i32>(std::ranges::count(player.state().sounds, Sound::SubmachineGun));
  }
  // He fires with one hand and then with the other one, seven shots or so each time.
  EXPECT_GT(shots, 20);
  EXPECT_LT(shots, 40);
  const auto& chief = player.state().enemies[index];
  for (i32 tick = 0; tick < 600 && !chief.corpse; ++tick) player.step({.look = glm::vec2(0, -40), .attackHeld = true});
  ASSERT_TRUE(chief.corpse);
  EXPECT_EQ(std::ranges::count(player.state().weapons, WeaponKind::SubmachineGun, &WeaponDrop::kind), 2);
  EXPECT_GE(player.score().points(), 2'000);
  EXPECT_EQ(player.score().summary(0).boldness, 0) << "He does not double his own points";
  for (i32 tick = 0; tick < 120; ++tick) player.step({});
  EXPECT_EQ(chief.corpse, EnemySprite::ChiefDead);
  EXPECT_EQ(player.remainingEnemies(), 0u);
  EXPECT_FALSE(player.stageClear()) << "The files are still there";
}

TEST_F(StationTest, CellOpensWithTheKeysWhenEverybodyIsDead) {
  const auto room = loadRoom(rooms / "rmPoliceHQFloor3.room");
  const auto tries = [&](bool keys, bool somebody) {
    auto state = quiet(room);
    findScene<StationScene>(state.scenes)->prison->keysTaken = keys;
    if (somebody) state.enemies.back().active = true;
    RoomSession player(room, cellDoor, std::move(state), {WeaponKind::Rifle, 7});
    player.setInvulnerable(true);
    player.step({.look = glm::vec2(0, -30)});
    EXPECT_EQ(roomDraws(player, "sprArrow_").size(), keys && !somebody ? 1u : keys ? 0u : 1u);
    player.step({.look = glm::vec2(0, -30), .secondaryPressed = true, .secondaryHeld = true});
    player.step({.look = glm::vec2(0, -30), .secondaryReleased = true});
    return player;
  };
  EXPECT_FALSE(findScene<StationScene>(tries(false, false).state().scenes)->prison->unlocking);
  EXPECT_FALSE(findScene<StationScene>(tries(true, true).state().scenes)->prison->unlocking);
  auto player = tries(true, false);
  ASSERT_TRUE(findScene<StationScene>(player.state().scenes)->prison->unlocking);
  EXPECT_TRUE(bodySprite(player).starts_with("sprPUnlockDoor_"));
  EXPECT_TRUE(player.inventory().unarmed());
  EXPECT_EQ(player.position(), cellDoor + glm::vec2(0, 5)) << "His hand reaches the lock";
  ASSERT_EQ(player.state().weapons.size(), 1u);
  EXPECT_EQ(player.state().weapons.front().ammo, 7);
  for (i32 tick = 0; tick < 90; ++tick) player.step({.look = glm::vec2(0, -30)});
  EXPECT_FALSE(findScene<StationScene>(player.state().scenes)->prison->unlocking);
  for (i32 tick = 0; tick < 30; ++tick) player.step({.movement = {0, -1}, .look = glm::vec2(0, -30)});
  EXPECT_TRUE(player.talking()) << "The door swings open for him";
}

TEST_F(StationTest, PictureAtTheLockDoesNotTurnToTheCursor) {
  const auto room = loadRoom(rooms / "rmPoliceHQFloor3.room");
  auto state = quiet(room);
  findScene<StationScene>(state.scenes)->prison->unlocking = 0;
  RoomSession player(room, cellDoor, std::move(state), {}, 90);
  player.step({.look = glm::vec2(60, 0)});
  ASSERT_TRUE(findScene<StationScene>(player.state().scenes)->prison->unlocking);
  ASSERT_EQ(player.facing(), 90);
  // Every frame between two steps does this.
  player.aimAt({60, 0});
  EXPECT_EQ(player.facing(), 90);
}

TEST_F(StationTest, PictureOfTheStrangledPrisonerDoesNotTurnToTheCursor) {
  const auto room = loadRoom(rooms / "rmPoliceHQFloor3.room");
  auto state = quiet(room);
  findScene<StationScene>(state.scenes)->prison->phase = PrisonerPhase::Strangled;
  RoomSession player(room, cellDoor, std::move(state), {}, 90);
  player.step({.look = glm::vec2(60, 0)});
  ASSERT_EQ(findScene<StationScene>(player.state().scenes)->prison->phase, PrisonerPhase::Strangled);
  const auto facing = player.facing();
  player.aimAt(-60.0F * directionVector(facing));
  EXPECT_EQ(player.facing(), facing);
}

TEST_F(StationTest, KeysLieOnTheTable) {
  const auto room = loadRoom(rooms / "rmPoliceHQFloor3.room");
  for (const bool left : {true, false}) {
    auto state = quiet(room);
    const auto keys = findArt<StationArt>(room.scenes)->prison->keys.position;
    RoomSession player(room, keys - glm::vec2(26, 0), std::move(state), {WeaponKind::Rifle, 7});
    // The player stands beside the table and reaches over it.
    player.step({.look = glm::vec2(30, 0)});
    if (left) player.step({.look = glm::vec2(30, 0), .attackPressed = true});
    else {
      player.step({.look = glm::vec2(30, 0), .secondaryPressed = true, .secondaryHeld = true});
      player.step({.look = glm::vec2(30, 0), .secondaryReleased = true});
      EXPECT_EQ(player.inventory().weapon, WeaponKind::Rifle) << "The click is for the keys";
    }
    EXPECT_TRUE(findScene<StationScene>(player.state().scenes)->prison->keysTaken);
    EXPECT_TRUE(roomDraws(player, "sprCellKeys_").empty());
  }
}

class CellTest : public StationTest {
protected:
  std::unique_ptr<GameRun> run;

  void SetUp() override {
    StationTest::SetUp();
    if (IsSkipped()) return;
    run = std::make_unique<GameRun>(rooms / "rmPoliceHQFloor3.room");
    // The run itself starts in front of the open cell, so R comes back here.
    auto state = quiet(run->room());
    findScene<StationScene>(state.scenes)->prison->keysTaken = true;
    state.doors[findArt<StationArt>(run->room().scenes)->prison->door].unlocked = true;
    run->room().updateGeometry(state);
    run->setTrial(RoomSession(run->room(), cellDoor, std::move(state), {WeaponKind::Rifle, 100}));
  }

  const PrisonState& prison() const { return *findScene<StationScene>(run->player().state().scenes)->prison; }

  void enter() {
    for (i32 tick = 0; tick < 100 && !run->player().talking(); ++tick) run->step({.movement = {0.3F, -1}, .look = glm::vec2(0, -40)});
    ASSERT_TRUE(run->player().talking());
    EXPECT_EQ(prison().phase, PrisonerPhase::Excuses);
  }

  void listen(PrisonerPhase next) {
    for (i32 tick = 0; tick < 400 && prison().phase != next; ++tick) run->step({.attackPressed = tick % 12 == 0});
    ASSERT_EQ(prison().phase, next);
  }

  void takeFiles() {
    const auto files = findArt<StationArt>(run->room().scenes)->prison->files.position;
    MissionBot(*run).go(files + glm::vec2(4, 24));
    for (i32 tick = 0; tick < 10; ++tick) run->step({.movement = {0, -1}});
    run->step({.look = files - run->player().position()});
    run->step({.look = files - run->player().position(), .attackPressed = true});
    EXPECT_TRUE(prison().filesTaken);
  }
};

TEST_F(CellTest, PrisonerHasToBeBeatenBeforeHeTellsAboutTheFiles) {
  const auto start = prison().prisoner;
  for (i32 tick = 0; tick < 300; ++tick) run->step({});
  EXPECT_NE(prison().prisoner, start) << "He walks up and down";
  EXPECT_EQ(prison().prisoner.y, start.y);
  enter();
  EXPECT_LT(glm::distance(viewOffset(run->player(), prison().prisoner), glm::vec2(0)), 200);
  listen(PrisonerPhase::Standing);
  EXPECT_TRUE(roomDraws(run->player(), "sprArrow_").empty()) << "The files mean nothing yet";
  // He is shot only after his excuses, and then he says almost the same.
  const auto state = run->player().state();
  for (const bool shot : {false, true}) {
    SCOPED_TRACE(shot);
    run->setTrial(RoomSession(run->room(), prison().prisoner - glm::vec2(22, 0), state, shot ? PlayerInventory{WeaponKind::Rifle, 100} : PlayerInventory{}));
    run->setInvulnerable(true);
    for (i32 tick = 0; tick < 60 && prison().phase == PrisonerPhase::Standing; ++tick) run->step({.look = glm::vec2(40, 0), .attackHeld = true});
    ASSERT_EQ(prison().phase, PrisonerPhase::Falling);
    EXPECT_EQ(prison().wasShot, shot);
    for (i32 tick = 0; tick < 110 && !run->player().talking(); ++tick) run->step({.movement = {-1, 0}});
    ASSERT_TRUE(run->player().talking());
    EXPECT_LT(glm::distance(run->player().position(), prison().prisoner), 60) << "The player waits for his words";
    listen(PrisonerPhase::Lying);
    EXPECT_FALSE(roomDraws(run->player(), shot ? "sprAssassinTalkShot_" : "sprAssassinTalk_").empty());
    // The player may leave him alone.
    MissionBot(*run).go({528, 230});
    EXPECT_FALSE(run->player().missionDone());
    takeFiles();
    run->step({});
    EXPECT_TRUE(run->player().missionDone());
    EXPECT_EQ(run->player().hud().bannerText(), texts().hud->chapter_clear);
    EXPECT_EQ(prison().phase, PrisonerPhase::Lying);
    EXPECT_EQ(run->music(), Music::Static);
  }
}

TEST_F(CellTest, PlayerCanKillThePrisoner) {
  enter();
  listen(PrisonerPhase::Standing);
  auto state = run->player().state();
  findScene<StationScene>(state.scenes)->prison->phase = PrisonerPhase::Lying;
  run->setTrial(RoomSession(run->room(), prison().prisoner - glm::vec2(30, 0), std::move(state), {WeaponKind::Rifle, 5}));
  for (i32 tick = 0; tick < 40 && prison().phase == PrisonerPhase::Lying; ++tick) run->step({.movement = {1, 0}});
  ASSERT_EQ(prison().phase, PrisonerPhase::Strangled);
  EXPECT_TRUE(run->player().inventory().unarmed());
  EXPECT_TRUE(bodySprite(run->player()).starts_with("sprPStrangleAssassin_"));
  const auto place = run->player().position();
  for (i32 tick = 0; tick < 100; ++tick) run->step({.movement = {-1, 0}, .attackPressed = true});
  EXPECT_EQ(run->player().position(), place);
  for (i32 tick = 0; tick < 300 && prison().phase == PrisonerPhase::Strangled; ++tick) run->step({});
  EXPECT_EQ(prison().phase, PrisonerPhase::Dead);
  EXPECT_FALSE(roomDraws(run->player(), "sprAssassinDead_").empty());
  EXPECT_FALSE(overlaps(run->room(), run->player().position()));
  MissionBot(*run).go({528, 230});
  takeFiles();
  run->step({});
  EXPECT_TRUE(run->player().missionDone());
}

TEST_F(CellTest, RetryWorksInEveryMomentOfTheScene) {
  for (i32 moment = 0; moment < 5; ++moment) {
    SCOPED_TRACE(moment);
    enter();
    if (moment > 0) listen(PrisonerPhase::Standing);
    if (moment > 1) {
      for (i32 tick = 0; tick < 200 && prison().phase == PrisonerPhase::Standing; ++tick) {
        run->step({.movement = {0, 0}, .look = prison().prisoner - run->player().position(), .attackHeld = true});
      }
      ASSERT_EQ(prison().phase, PrisonerPhase::Falling);
    }
    if (moment > 2) listen(PrisonerPhase::Confession);
    if (moment > 3) {
      listen(PrisonerPhase::Lying);
      for (i32 tick = 0; tick < 200 && prison().phase == PrisonerPhase::Lying; ++tick) run->step({.movement = prison().prisoner - run->player().position()});
      ASSERT_EQ(prison().phase, PrisonerPhase::Strangled);
    }
    run->retry();
    EXPECT_EQ(prison().phase, PrisonerPhase::Pacing);
    EXPECT_FALSE(run->player().talking());
    EXPECT_EQ(run->player().inventory().weapon, WeaponKind::Rifle);
    EXPECT_LT(glm::distance(run->player().position(), cellDoor), 4);
  }
}

TEST_F(CellTest, BarsStopBulletsAndNothingHitsHimBeforeHisExcuses) {
  const auto prisoner = prison().prisoner;
  const auto phaseAfterShots = [&](glm::vec2 place, PrisonerPhase phase) {
    auto state = run->player().state();
    findScene<StationScene>(state.scenes)->prison->phase = phase;
    RoomSession player(run->room(), place, std::move(state), {WeaponKind::Rifle, 100});
    for (i32 tick = 0; tick < 60; ++tick) player.step({.look = prisoner - place, .attackHeld = true});
    return findScene<StationScene>(player.state().scenes)->prison->phase;
  };
  constexpr glm::vec2 corridor{572, 230};
  constexpr glm::vec2 inside{560, 152};
  EXPECT_EQ(phaseAfterShots(corridor, PrisonerPhase::Standing), PrisonerPhase::Standing);
  EXPECT_EQ(phaseAfterShots(corridor, PrisonerPhase::Pacing), PrisonerPhase::Pacing);
  EXPECT_EQ(phaseAfterShots(inside, PrisonerPhase::Standing), PrisonerPhase::Falling);
  EXPECT_EQ(phaseAfterShots(inside, PrisonerPhase::Pacing), PrisonerPhase::Excuses);
}

// The source draws his shadow at the same place as him, so nobody sees it.
TEST_F(CellTest, OnlyTheDeadPrisonerHasAShadow) {
  const auto draws = [&](PrisonerPhase phase, std::string_view sprite) {
    auto state = run->player().state();
    findScene<StationScene>(state.scenes)->prison->phase = phase;
    return roomDraws(RoomSession(run->room(), cellDoor, std::move(state)), sprite).size();
  };
  EXPECT_EQ(draws(PrisonerPhase::Pacing, "sprAssassinWalk_"), 1u);
  EXPECT_EQ(draws(PrisonerPhase::Lying, "sprAssassinTalk_"), 1u);
  EXPECT_EQ(draws(PrisonerPhase::Dead, "sprAssassinDead_"), 2u);
}

TEST_F(StationTest, StationHasTwoAquariums) {
  const auto room = loadRoom(rooms / "rmPoliceHQFloor3.room");
  ASSERT_EQ(room.aquariums.size(), 2u);
  RoomSession player(room, {180, 170}, quiet(room), {WeaponKind::Rifle, 24});
  for (i32 tick = 0; tick < 30; ++tick) player.step({.look = glm::vec2(0, -40), .attackHeld = true});
  EXPECT_NE(player.state().aquariumBursts[0].has_value(), player.state().aquariumBursts[1].has_value());
}

TEST_F(StationTest, MasksBringTheRightWeaponToTheStation) {
  const auto starts = [&](const std::filesystem::path& file, i32 mask) {
    const auto room = loadRoom(rooms / file);
    RoomSession player(room, room.spawn);
    player.wearMask(mask);
    player.takeStartWeapon();
    return player.inventory();
  };
  EXPECT_EQ(starts("rmPoliceHQFloor1.room", dennisMask).weapon, WeaponKind::NightStick);
  EXPECT_EQ(starts("rmOfficeEntrance.room", dennisMask).weapon, WeaponKind::Knife);
  EXPECT_EQ(starts("rmPoliceHQFloor1.room", richterMask).weapon, WeaponKind::SilencedUzi);
  EXPECT_EQ(starts("rmPoliceHQFloor1.room", richterMask).ammo, 30);
}

TEST_F(StationTest, RichterLiesInTheLaboratory) {
  GameRun run(rooms / "rmPoliceHQFloor3.room");
  ASSERT_EQ(run.room().hiddenMasks.size(), 1u);
  EXPECT_EQ(run.room().hiddenMasks.front().mask, richterMask);
  EXPECT_FALSE(run.room().maskSlipCovers[richterMask].empty());
  const auto mask = run.room().hiddenMasks.front().head.position;
  // As close as the table lets him.
  RoomSession player(run.room(), mask + glm::vec2(0, 60), quiet(run.room()));
  for (i32 tick = 0; tick < 60; ++tick) player.step({.movement = {0, -1}, .look = glm::vec2(0, -30)});
  player.step({.look = glm::vec2(0, -30), .secondaryPressed = true, .secondaryHeld = true});
  player.step({.look = glm::vec2(0, -30), .secondaryReleased = true});
  EXPECT_TRUE(player.state().masksTaken.test(richterMask));
}

TEST_F(GameTest, SilencedUziIsQuiet) {
  EXPECT_FALSE(isLoud(WeaponKind::SilencedUzi));
  EXPECT_FALSE(oneHanded(WeaponKind::SilencedUzi));
  const auto room = loadRoom(rooms / "rmTrainstationEntrance.room");
  auto player = movementSession(room, {160, 230});
  RoomSession gunman(room, player.position(), player.state(), {WeaponKind::SilencedUzi, 30});
  i32 shots = 0;
  for (i32 tick = 0; tick < 30; ++tick) {
    gunman.step({.look = glm::vec2(40, 0), .attackHeld = true});
    shots += static_cast<i32>(std::ranges::count(gunman.state().sounds, Sound::Silencer));
    if (gunman.attacking()) EXPECT_TRUE(bodySprite(gunman).starts_with("sprPAttackSilencedUzi_"));
  }
  EXPECT_EQ(shots, 30 - gunman.inventory().ammo);
  EXPECT_GE(shots, 9);
}

TEST_F(GameTest, ZackWaitsLongerForTheNextKill) {
  const auto window = [](f32 tick) {
    MissionScore score;
    score.record(CombatAward::MeleeKillArmedEnemy, {0, 0}, 1);
    score.record(CombatAward::MeleeKillArmedEnemy, {0, 0}, 1);
    i32 steps = 0;
    while (score.advanceCombo(tick) == 0) ++steps;
    return steps;
  };
  Player zack{.mask = zackMask, .masked = true};
  Player richard{.mask = richardMask, .masked = true};
  EXPECT_EQ(window(comboTick(richard, false)), 120);
  EXPECT_EQ(window(comboTick(richard, true)), 120);
  EXPECT_EQ(window(comboTick(zack, false)), 160);
  // scrScoreDraw of objEffectorHouse, which counts during talks and the last fights, takes off 0.6 instead of 0.75. After
  // 200 steps the doubles of GameMaker still have a little left, as the floats here do.
  EXPECT_EQ(window(comboTick(zack, true)), 201);
  zack.masked = false;
  EXPECT_EQ(window(comboTick(zack, true)), 120) << "Only the mask on the face helps";
  const auto room = loadRoom(rooms / "rmTrainstationEntrance.room");
  EXPECT_FALSE(room.maskSlipCovers[zackMask].empty());
}

// The office of the chief has no door. The player shoots through its windows.
void clearOffice(GameRun& run) {
  MissionBot bot(run);
  for (const auto& [place, aim] : {std::pair{glm::vec2(304, 430), glm::vec2(304, 304)}, std::pair{glm::vec2(276, 430), glm::vec2(276, 300)},
                                   std::pair{glm::vec2(328, 430), glm::vec2(328, 300)}, std::pair{glm::vec2(276, 190), glm::vec2(276, 300)},
                                   std::pair{glm::vec2(328, 190), glm::vec2(328, 300)}}) {
    bot.go(place);
    for (i32 tick = 0; tick < 900; ++tick) {
      run.setInvulnerable(true);
      const EnemyState* target = nullptr;
      for (const auto& enemy : run.player().state().enemies) {
        const bool inside = enemy.position.x > 228 && enemy.position.x < 388 && enemy.position.y > 228 && enemy.position.y < 388;
        if (enemy.active && !enemy.corpse && inside && (!target || std::abs(enemy.position.x - place.x) < std::abs(target->position.x - place.x))) target = &enemy;
      }
      if (!target) return;
      run.step({.look = target->position - run.player().position(), .attackHeld = true});
    }
  }
}

TEST_F(StationTest, AssaultLeadsFromTheEntranceToTheFilesAndBack) {
  GameRun run(rooms / "rmPoliceHQFloor1.room", {.totalScore = 100'000, .masks = 0b1111111111111, .mask = tonyMask});
  EXPECT_EQ(run.music(), Music::Knock);
  EXPECT_EQ(run.room().token->letter, 3u);
  MissionBot bot(run);
  walkTo(run, {0, 1}, 60);
  bot.carry({.weapon = WeaponKind::Rifle, .ammo = 1'000'000});
  i32 kills = 0;
  const auto ride = [&](RoomId next, f32 side) {
    const auto& cabin = run.room().elevators.front().floor.position;
    bot.go(cabin + glm::vec2(side * 60, 0));
    for (i32 tick = 0; tick < 300 && run.room().id != next; ++tick) run.step({.movement = {tick < 40 ? -side : 0.0F, 0}});
    ASSERT_EQ(run.room().id, next);
  };
  for (const auto floor : {RoomId::PoliceEntrance, RoomId::PoliceFloor2}) {
    SCOPED_TRACE(roomName(floor));
    ASSERT_EQ(run.room().id, floor);
    kills += static_cast<i32>(run.room().enemies.size());
    bot.clearFloor();
    for (i32 tick = 0; tick < 60 && run.player().hud().bannerText().empty(); ++tick) run.step({});
    EXPECT_EQ(run.player().hud().bannerText(), texts().hud->stage_clear);
    EXPECT_FALSE(run.player().missionDone());
    const bool entrance = floor == RoomId::PoliceEntrance;
    ride(entrance ? RoomId::PoliceFloor2 : RoomId::PoliceFloor3, entrance ? -1.0F : 1.0F);
  }
  for (i32 tick = 0; tick < 60 && !run.player().talking(); ++tick) run.step({});
  finishConversation(run);
  for (i32 tick = 0; tick < 40; ++tick) run.step({});
  kills += static_cast<i32>(run.room().enemies.size());
  clearOffice(run);
  bot.clearFloor();
  for (i32 tick = 0; tick < 60; ++tick) run.step({});
  EXPECT_TRUE(run.player().hud().bannerText().empty()) << "Something is left to do here";
  EXPECT_FALSE(run.player().missionDone());
  EXPECT_EQ(run.music(), Music::Knock);

  const auto& prison = [&]() -> const PrisonState& { return *findScene<StationScene>(run.player().state().scenes)->prison; };
  const auto keys = findArt<StationArt>(run.room().scenes)->prison->keys.position;
  bot.go(keys + glm::vec2(-24, 4));
  run.step({.look = keys - run.player().position()});
  run.step({.look = keys - run.player().position(), .attackPressed = true});
  ASSERT_TRUE(prison().keysTaken);
  bot.go({528, 212});
  for (i32 tick = 0; tick < 20 && !prison().unlocking; ++tick) run.step({.movement = {0, -1}, .secondaryPressed = true});
  ASSERT_TRUE(prison().unlocking);
  for (i32 tick = 0; tick < 100 && prison().unlocking; ++tick) run.step({});
  for (i32 tick = 0; tick < 100 && !run.player().talking(); ++tick) run.step({.movement = {0, -1}});
  for (i32 tick = 0; tick < 4'000 && prison().phase != PrisonerPhase::Dead; ++tick) {
    run.step({.movement = run.player().talking() ? glm::vec2(0) : prison().prisoner - run.player().position(),
              .look = prison().prisoner - run.player().position(), .attackPressed = tick % 12 == 0});
  }
  ASSERT_EQ(prison().phase, PrisonerPhase::Dead);
  bot.go({528, 230});
  const auto files = findArt<StationArt>(run.room().scenes)->prison->files.position;
  bot.go(files + glm::vec2(4, 24));
  for (i32 tick = 0; tick < 10; ++tick) run.step({.movement = {0, -1}});
  run.step({.look = files - run.player().position()});
  run.step({.look = files - run.player().position(), .attackPressed = true});
  run.step({});
  EXPECT_TRUE(run.player().missionDone());
  EXPECT_EQ(run.player().hud().bannerText(), texts().hud->chapter_clear);
  EXPECT_EQ(run.player().hud().prompt(), texts().hud->go_to_car);
  ride(RoomId::PoliceEntrance, -1);
  EXPECT_TRUE(run.player().missionDone());
  EXPECT_EQ(run.player().remainingEnemies(), 0u);
  EXPECT_EQ(run.music(), Music::Static);
  for (i32 tick = 0; tick < 140; ++tick) run.step({});
  EXPECT_EQ(run.room().id, RoomId::PoliceEntrance) << "The elevator only lets him out";
  bot.go({276, 60});
  for (i32 tick = 0; tick < 900 && !run.results(); ++tick) run.step({.movement = {std::clamp(266 - run.player().position().x, -1.0F, 1.0F) * (run.player().position().y > 10 ? 0.0F : 1.0F), -1}});
  ASSERT_TRUE(run.results());
  EXPECT_EQ(run.results()->summary.chapter, Chapter::Assault);
  EXPECT_EQ(run.results()->summary.kills.defeated, kills);
  EXPECT_TRUE(run.results()->newMask() || run.trial());
  for (i32 tick = 0; tick < 6'000 && run.results(); ++tick) run.step({.attackPressed = tick % 2 == 0});
  EXPECT_EQ(run.room().id, RoomId::FifteenthHome) << "No shop lies on the way to the next morning";
}

}
}
