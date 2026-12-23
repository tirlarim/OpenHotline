#include "MissionBot.hpp"
#include "scene/Angles.hpp"
#include "scene/Gunfire.hpp"
#include "scene/Home.hpp"
#include "scene/Raid.hpp"
#include "scene/Shop.hpp"

namespace oh::test {
namespace {

// The den of Crackdown, which the police storm.
class CrackdownTest : public GameTest {
protected:
  void SetUp() override {
    GameTest::SetUp();
    if (IsSkipped()) return;
    upstairs = loadRoom(rooms / "rmSwatUpstairs.room");
    downstairs = loadRoom(rooms / "rmSwatDownstairs.room");
  }

  // The upper floor with the first enemies of the list. The others are not there.
  RoomSession den(usize enemies, glm::vec2 place, PlayerInventory inventory = {}) const {
    auto state = RoomSession(upstairs, place).state();
    for (usize index = enemies; index < state.enemies.size(); ++index) state.enemies[index].active = false;
    return {upstairs, place, std::move(state), inventory};
  }

  // An officer in front of the player, and nobody else. He has noticed nothing yet.
  RoomSession facing(glm::vec2 officer, glm::vec2 player, PlayerInventory inventory = {}, f32 direction = 180) const {
    auto session = den(0, player, inventory);
    session.setInvulnerable(true);
    for (i32 tick = 0; tick < 1'000 && findScene<RaidScene>(session.state().scenes)->raid.officers.size() < 9; ++tick) session.step({});
    auto state = session.state();
    auto man = findScene<RaidScene>(state.scenes)->raid.officers.front();
    man.body = {EnemyKind::Officer, officer, officer, direction, direction};
    man.body.weapon = WeaponKind::Rifle;
    man.body.ammo = 24;
    man.body.attackReload = 13;
    man.body.checkDelay = 30;
    man.body.speed = 1;
    man.body.mode = EnemyMode::Patrol;
    man.stumble.reset();
    findScene<RaidScene>(state.scenes)->raid.officers = {man};
    // The sniper is not in this fight.
    findScene<RaidScene>(state.scenes)->raid.beam.x = 100;
    findScene<RaidScene>(state.scenes)->raid.fired = true;
    return {upstairs, player, std::move(state), inventory, direction - 180};
  }

  static const RaidState& raid(const RoomSession& session) { return findScene<RaidScene>(session.state().scenes)->raid; }

  static void stepUntil(RoomSession& session, RaidPhase phase) {
    for (i32 tick = 0; tick < 600 && raid(session).phase != phase; ++tick) session.step({});
    ASSERT_EQ(raid(session).phase, phase);
  }

  static constexpr glm::vec2 corner{40, 130};

  Room upstairs;
  Room downstairs;
};

TEST_F(GameTest, RamiFindsAThirdMoreInEveryGun) {
  const auto room = loadRoom(rooms / "rmTrainstationEntrance.room");
  const auto take = [&](i32 mask) {
    const auto trial = makeCombatTrial(room, CombatTrial::Pickup, WeaponKind::Rifle);
    auto state = trial.state();
    state.weapons = {{WeaponKind::Rifle, trial.position() + glm::vec2(10, 0), 0, 0, 0, 1, 1, 24}};
    RoomSession player(room, trial.position(), std::move(state));
    player.wearMask(mask);
    player.step({.secondaryReleased = true});
    return player;
  };
  EXPECT_EQ(take(richardMask).inventory().ammo, 24);
  auto rami = take(ramiMask);
  ASSERT_EQ(rami.inventory().weapon, WeaponKind::Rifle);
  EXPECT_EQ(rami.inventory().ammo, 32);
  EXPECT_FALSE(room.maskSlipCovers[ramiMask].empty());

  // The same gun does not fill up again.
  rami.step({.secondaryReleased = true});
  ASSERT_TRUE(rami.inventory().unarmed());
  for (i32 tick = 0; tick < 200; ++tick) rami.step({});
  ASSERT_EQ(rami.state().weapons.size(), 1u);
  auto state = rami.state();
  RoomSession again(room, state.weapons.front().position, std::move(state));
  again.wearMask(ramiMask);
  again.step({.secondaryReleased = true});
  EXPECT_EQ(again.inventory().ammo, 32);
}

TEST_F(GameTest, RamiPutsAThirdMoreRoundsIntoTheGunsOfTheEnemies) {
  // The ammo patch in the alarm of objEnemy gives his gun more rounds once, as it does for every gun on the floor.
  const auto room = loadRoom(rooms / "rmTrainstationEntrance.room");
  const auto rounds = [&](i32 mask) {
    auto state = RoomSession(room, room.spawn).state();
    state.enemies.push_back(spawnEnemy({EnemyKind::Gunman, room.spawn + glm::vec2(200, 0), 0}, state.random));
    RoomSession player(room, room.spawn, std::move(state));
    const auto weapon = player.state().enemies.back().weapon;
    player.wearMask(mask);
    player.step({});
    const auto first = player.state().enemies.back().ammo;
    // Every room puts the mask on again as the player enters it.
    player.wearMask(mask);
    player.step({});
    EXPECT_EQ(player.state().enemies.back().ammo, first) << "A gun gets more only once";
    return std::pair{weapon, first};
  };
  const auto [weapon, plain] = rounds(richardMask);
  EXPECT_EQ(plain, magazine(weapon));
  const auto [same, more] = rounds(ramiMask);
  ASSERT_EQ(same, weapon);
  EXPECT_EQ(more, static_cast<i32>(std::ceil(static_cast<f32>(magazine(weapon)) * 1.33F)));
}

TEST_F(CrackdownTest, BothFloorsHaveWhatTheSourcePutsThere) {
  EXPECT_EQ(downstairs.enemies.size(), 12u);
  EXPECT_EQ(upstairs.enemies.size(), 14u);
  const auto guards = [](const EnemySpawn& spawn) { return spawn.kind == EnemyKind::Guard && spawn.weapon == WeaponKind::DoubleBarrel; };
  EXPECT_EQ(std::ranges::count_if(upstairs.enemies, guards), 1);
  ASSERT_TRUE(upstairs.token);
  EXPECT_EQ(upstairs.token->letter, chapterInfo(Chapter::Crackdown).letter);
  EXPECT_FALSE(downstairs.token);
  // The police come from a stairwell that stays black.
  for (const auto* room : {&downstairs, &upstairs}) {
    EXPECT_TRUE(std::ranges::any_of(room->decorations, [](const Decoration& decoration) {
      return decoration.frames.front().subtract && decoration.frames.front().texture.string().starts_with("sprSwatFade_");
    }));
  }
}

TEST_F(CrackdownTest, EverybodyNoticesThePlayer) {
  for (const auto* room : {&downstairs, &upstairs}) {
    for (usize index = 0; index < room->enemies.size(); ++index) {
      const auto man = room->enemies[index].position;
      SCOPED_TRACE(fmt::format("{} at {}, {}", roomName(room->id), man.x, man.y));
      i32 visible = 0;
      i32 noticed = 0;
      for (f32 angle = 0; angle < 360; angle += 30) {
        const auto place = man + 34.0F * directionVector(angle);
        const auto shape = collisionShape(room->playerMask, place);
        if (std::ranges::any_of(room->obstacles, [&](const CollisionBox& box) { return overlaps(shape, box); })) continue;
        auto state = RoomSession(*room, room->spawn).state();
        if (!combatLineClear(*room, state, man, place)) continue;
        ++visible;
        for (auto& enemy : state.enemies) enemy.active = false;
        state.enemies[index].active = true;
        RoomSession player(*room, place, std::move(state));
        player.setInvulnerable(true);
        const auto& enemy = player.state().enemies[index];
        // The police come later, and then everybody gives up.
        for (i32 tick = 0; tick < 100 && !enemy.alerted(); ++tick) player.step({});
        if (enemy.alerted()) ++noticed;
      }
      EXPECT_GT(visible, 0);
      EXPECT_GE(noticed * 5, visible * 3);
    }
  }
}

TEST_F(CrackdownTest, SirenAndPoliceComeWhenFewAreLeft) {
  auto many = den(11, corner);
  many.step({});
  EXPECT_FALSE(raid(many).siren);
  auto some = den(10, corner);
  some.step({});
  EXPECT_TRUE(raid(some).siren);
  EXPECT_EQ(raid(some).phase, RaidPhase::Waiting);
  // The source waits for exactly three. One shot can leave two.
  for (const usize left : {3, 2, 0}) {
    auto few = den(left, corner);
    few.step({});
    EXPECT_EQ(raid(few).phase, RaidPhase::Approach) << left;
  }
}

TEST_F(CrackdownTest, KickOpensTheDoorAndEndsTheMission) {
  // Two men with rifles and a dog.
  auto player = den(3, corner);
  ASSERT_EQ(std::ranges::count(upstairs.doors, true, &DoorDefinition::solid), 1);
  const auto door = static_cast<usize>(std::ranges::find(upstairs.doors, true, &DoorDefinition::solid) - upstairs.doors.begin());
  stepUntil(player, RaidPhase::Kick);
  EXPECT_FALSE(player.missionDone());
  EXPECT_FALSE(player.state().doors[door].unlocked);
  EXPECT_FALSE(player.stairsOpen());
  EXPECT_NE(player.state().enemies.front().mode, EnemyMode::Surrender);
  std::vector<Sound> heard;
  std::vector<EnemyState> captives;
  i32 banners = 0;
  for (i32 tick = 0; tick < 60 && raid(player).phase == RaidPhase::Kick; ++tick) {
    const bool before = player.missionDone();
    player.step({});
    if (!before && player.missionDone()) {
      heard = player.state().sounds;
      captives = player.state().enemies;
      EXPECT_TRUE(raid(player).officers.empty());
    }
    if (player.hud().bannerText() == texts().hud->chapter_clear) ++banners;
  }
  EXPECT_TRUE(player.missionDone());
  EXPECT_GT(banners, 0);
  EXPECT_TRUE(player.state().doors[door].unlocked);
  EXPECT_NE(player.state().doors[door].angle, 0);
  // Everybody gives up at once, before the first officer is inside.
  ASSERT_EQ(captives.size(), upstairs.enemies.size());
  for (const auto& enemy : captives) {
    if (enemy.active) EXPECT_EQ(enemy.mode == EnemyMode::Surrender, enemy.kind != EnemyKind::Dog);
  }
  EXPECT_TRUE(std::ranges::contains(heard, Sound::DoorHit));
  EXPECT_FALSE(std::ranges::contains(heard, Sound::MissionClear)) << "Only the music changes here";

  player.setInvulnerable(true);
  for (i32 tick = 0; tick < 900; ++tick) player.step({});
  EXPECT_EQ(raid(player).officers.size(), 9u);
  EXPECT_EQ(raid(player).pairs, 0);
  // They leave the stairwell and walk through the whole floor.
  EXPECT_GT(std::ranges::count_if(raid(player).officers, [](const Officer& officer) { return officer.body.position.y > 110; }), 5);
}

TEST_F(CrackdownTest, OutlawsGiveUpWhenThePoliceAreInside) {
  auto player = den(3, corner);
  player.setInvulnerable(true);
  for (i32 tick = 0; tick < 1'000 && raid(player).officers.empty(); ++tick) {
    EXPECT_FALSE(player.stairsOpen());
    player.step({});
  }
  player.step({});
  EXPECT_TRUE(player.stairsOpen()) << "The player has to flee, whoever is left";
  const auto& enemies = player.state().enemies;
  i32 captives = 0;
  for (usize index = 0; index < 3; ++index) {
    if (enemies[index].corpse) continue;
    EXPECT_EQ(enemies[index].mode, EnemyMode::Surrender);
    EXPECT_EQ(enemies[index].weapon, WeaponKind::None);
    EXPECT_EQ(enemies[index].sprite(), EnemySprite::GiveUp);
    ++captives;
  }
  EXPECT_GT(captives, 0);
  // The light around a man on his feet goes out, see objEGiveUp.
  std::vector<SpriteDraw> draws;
  player.appendEnemyDraws(draws);
  const auto dog = std::ranges::count_if(enemies, [](const EnemyState& enemy) { return enemy.active && !enemy.corpse && enemy.kind == EnemyKind::Dog; });
  EXPECT_EQ(std::ranges::count(draws, lightTexture, &SpriteDraw::texture), dog);
  const auto places = enemies;
  for (i32 tick = 0; tick < 60; ++tick) player.step({});
  for (usize index = 0; index < 3; ++index) {
    if (!enemies[index].corpse) EXPECT_EQ(enemies[index].position, places[index].position);
  }
}

TEST_F(CrackdownTest, OnlyAWeaponKillsSomebodyWhoHasGivenUp) {
  const glm::vec2 place{600, 400};
  const auto meet = [&](PlayerInventory inventory) {
    auto player = den(0, place, inventory);
    auto state = player.state();
    state.enemies.front() = spawnEnemy({EnemyKind::Gunman, place - glm::vec2(22, 0)}, state.random);
    surrenderOutlaws(state);
    return RoomSession(upstairs, place, std::move(state), inventory, 180);
  };
  const auto captive = [](const RoomSession& session) -> const EnemyState& { return session.state().enemies.front(); };
  const PlayerInput strike{.look = glm::vec2(-40, 0), .attackPressed = true};

  auto fists = meet({});
  for (i32 tick = 0; tick < 10; ++tick) fists.step(strike);
  EXPECT_EQ(captive(fists).mode, EnemyMode::Surrender);
  EXPECT_EQ(fists.score().points(), 0);

  auto bat = meet({WeaponKind::Bat});
  for (i32 tick = 0; tick < 10; ++tick) bat.step(strike);
  EXPECT_TRUE(captive(bat).corpse);
  EXPECT_GT(bat.score().points(), 0);

  auto thrown = meet({WeaponKind::Bat});
  thrown.step({.look = glm::vec2(-40, 0), .secondaryReleased = true});
  for (i32 tick = 0; tick < 40; ++tick) thrown.step({});
  EXPECT_EQ(captive(thrown).mode, EnemyMode::Surrender);

  auto gun = meet({WeaponKind::Rifle, 1});
  gun.step(strike);
  for (i32 tick = 0; tick < 5; ++tick) gun.step({});
  EXPECT_TRUE(captive(gun).corpse) << "One bullet is enough";
}

TEST_F(CrackdownTest, PoliceShootOutlawsWithoutPointsForThePlayer) {
  // A dog does not give up, and the police shoot it when it comes near.
  auto player = facing({400, 400}, {600, 420});
  auto state = player.state();
  state.missionDone = true;
  state.enemies.front() = spawnEnemy({EnemyKind::Dog, {340, 400}, 0}, state.random);
  state.enemies[1] = spawnEnemy({EnemyKind::Gunman, {460, 420}}, state.random);
  RoomSession witness(upstairs, {600, 420}, std::move(state));
  witness.setInvulnerable(true);
  const auto dead = [&](usize index) { return witness.state().enemies[index].corpse.has_value(); };
  for (i32 tick = 0; tick < 400 && !(dead(0) && dead(1)); ++tick) {
    witness.step({});
    EXPECT_NE(witness.hud().bannerText(), texts().hud->stage_clear);
  }
  EXPECT_TRUE(dead(0));
  EXPECT_TRUE(dead(1));
  for (i32 tick = 0; tick < 30; ++tick) {
    witness.step({});
    EXPECT_NE(witness.hud().bannerText(), texts().hud->stage_clear) << "Nobody counts after the end of the mission";
  }
  EXPECT_EQ(witness.score().points(), 0);
}

TEST_F(CrackdownTest, OfficersFindAndShootThePlayer) {
  // From every side, as long as no wall is between them.
  i32 visible = 0;
  for (f32 angle = 0; angle < 360; angle += 30) {
    const glm::vec2 officer{550, 400};
    const auto place = officer + 56.0F * directionVector(angle);
    const auto shape = collisionShape(upstairs.playerMask, place);
    if (std::ranges::any_of(upstairs.obstacles, [&](const CollisionBox& box) { return overlaps(shape, box); })) continue;
    ++visible;
    auto player = facing(officer, place);
    i32 tick = 0;
    for (; tick < 400 && !player.dead(); ++tick) player.step({});
    EXPECT_TRUE(player.dead()) << angle;
    EXPECT_GT(tick, 30) << "He needs some time to see the player and to take aim";
    // They leave the dead alone.
    for (i32 rest = 0; rest < 60; ++rest) player.step({});
    EXPECT_EQ(raid(player).officers.front().body.mode, EnemyMode::Patrol);
    EXPECT_FALSE(std::ranges::contains(player.state().sounds, Sound::EnemyRifle));
  }
  EXPECT_GT(visible, 4);
}

TEST_F(CrackdownTest, BlowsOnlyStunAnOfficer) {
  for (const auto weapon : {WeaponKind::None, WeaponKind::Bat, WeaponKind::Crowbar, WeaponKind::BrokenCue}) {
    SCOPED_TRACE(static_cast<i32>(weapon));
    auto player = facing({500, 400}, {522, 400}, {weapon}, 0);
    player.setInvulnerable(true);
    const auto& man = [&]() -> const Officer& { return raid(player).officers.front(); };
    player.step({.look = glm::vec2(-40, 0), .attackPressed = true});
    ASSERT_TRUE(man().body.knockedOut);
    EXPECT_TRUE(std::ranges::contains(player.state().sounds, Sound::Punch));
    EXPECT_EQ(player.inventory().weapon, weapon) << "Nothing breaks on his armor";
    // Nobody can finish him off.
    player.step({.executePressed = true});
    EXPECT_FALSE(player.executing());
    i32 steps = 0;
    for (; steps < 400 && man().body.knockedOut; ++steps) player.step({});
    EXPECT_GT(steps, 100);
    EXPECT_LT(steps, 300);
    EXPECT_EQ(man().body.mode, EnemyMode::Charge);
    EXPECT_EQ(player.score().points(), 0);
  }
  // Not through a wall.
  auto behind = facing({472, 300}, {504, 300}, {WeaponKind::Bat}, 0);
  behind.setInvulnerable(true);
  for (i32 tick = 0; tick < 8; ++tick) behind.step({.look = glm::vec2(-40, 0), .attackPressed = true});
  EXPECT_FALSE(raid(behind).officers.front().body.knockedOut);
}

TEST_F(CrackdownTest, ShotsMakeAnOfficerStumble) {
  auto player = facing({500, 400}, {560, 400}, {WeaponKind::Rifle, 24}, 0);
  player.setInvulnerable(true);
  const auto before = raid(player).officers.front().body.position;
  player.step({.look = glm::vec2(-40, 0), .attackPressed = true});
  for (i32 tick = 0; tick < 6; ++tick) player.step({.look = glm::vec2(-40, 0)});
  const auto& man = raid(player).officers.front();
  ASSERT_TRUE(man.stumble);
  EXPECT_TRUE(player.state().bullets.empty());
  for (i32 tick = 0; tick < 30; ++tick) {
    player.step({});
    EXPECT_FALSE(std::ranges::contains(player.state().sounds, Sound::EnemyRifle)) << "He cannot shoot now";
  }
  EXPECT_LT(man.body.position.x, before.x - 20);
  for (i32 tick = 0; tick < 20; ++tick) player.step({});
  EXPECT_FALSE(man.stumble);
}

TEST_F(CrackdownTest, SlammedDoorPushesAnOfficerBack) {
  const auto index = doorAt(upstairs, {613, 320});
  const auto& door = upstairs.doors[index];
  ASSERT_FALSE(door.horizontal);
  auto player = facing(door.draw.position + glm::vec2(18, 14), door.draw.position + glm::vec2(-40, 16));
  player.setInvulnerable(true);
  for (i32 tick = 0; tick < 60 && !raid(player).officers.front().stumble; ++tick) player.step({.movement = {1, 0}});
  const auto& man = raid(player).officers.front();
  ASSERT_TRUE(man.stumble);
  EXPECT_GT(man.push.x, 0);
  EXPECT_FALSE(man.body.knockedOut);
}

TEST_F(CrackdownTest, SniperShootsOnlyThroughTheWindows) {
  ASSERT_EQ(findArt<RaidArt>(upstairs.scenes)->windows.size(), 3u);
  // The wall between two windows protects the player for as long as he stays there.
  auto hidden = den(0, {336, 400});
  for (i32 tick = 0; tick < 170; ++tick) {
    hidden.step({});
    ASSERT_FALSE(hidden.dead()) << tick;
  }
  auto seen = den(0, {368, 400});
  i32 tick = 0;
  for (; tick < 170 && !seen.dead(); ++tick) seen.step({});
  ASSERT_TRUE(seen.dead());
  EXPECT_TRUE(raid(seen).brokenWindows[1]);
  EXPECT_FALSE(raid(seen).brokenWindows[0]);
  EXPECT_EQ(roomDraws(seen, "sprBrokenWindow_").size(), 1u);
  const auto beam = raid(seen).beam;
  for (i32 rest = 0; rest < 60; ++rest) seen.step({});
  EXPECT_EQ(raid(seen).beam.x, beam.x);

  for (i32 rest = 0; rest < 300; ++rest) {
    seen.step({});
    EXPECT_NE(seen.hud().bannerText(), texts().hud->chapter_clear) << "Nobody has won";
  }
  EXPECT_FALSE(seen.missionDone());

  // Earl survives two bullets, but not this one.
  auto earl = den(0, {368, 400});
  earl.wearMask(earlMask);
  for (i32 rest = 0; rest < 170 && !earl.dead(); ++rest) earl.step({});
  EXPECT_TRUE(earl.dead());
}

TEST_F(CrackdownTest, SniperWaitsForTheEndOfAnExecution) {
  constexpr glm::vec2 place{368, 400};
  for (const bool throat : {false, true}) {
    SCOPED_TRACE(throat);
    auto state = den(1, place).state();
    auto& victim = state.enemies.front();
    victim = spawnEnemy({EnemyKind::Unarmed, place + glm::vec2(throat ? 18 : 0, 0), 0}, state.random);
    victim.knockedOut = !throat;
    victim.recovery = 600;
    victim.checkDelay = 600;
    // The beam comes to him in the next steps.
    auto& raid = findScene<RaidScene>(state.scenes)->raid;
    raid.phase = RaidPhase::Approach;
    raid.beam.x = place.x + (throat ? 7.0F : 0.0F) - 9;
    RoomSession player(upstairs, place, std::move(state));
    player.step({.executePressed = true});
    ASSERT_TRUE(player.executing());
    i32 shots = 0;
    f32 beam = 0;
    for (i32 tick = 0; tick < 30; ++tick) {
      player.step({});
      const auto& sniper = CrackdownTest::raid(player);
      shots += static_cast<i32>(std::ranges::count(player.state().sounds, Sound::WallHit));
      if (beam != 0) EXPECT_EQ(sniper.beam.x, beam) << "The beam stays on him";
      if (sniper.fired) beam = sniper.beam.x;
    }
    EXPECT_EQ(shots, 1);
    EXPECT_TRUE(CrackdownTest::raid(player).brokenWindows[1]);
    EXPECT_TRUE(player.executing());
    EXPECT_FALSE(player.dead());
    for (i32 tick = 0; tick < 100 && player.executing(); ++tick) {
      EXPECT_FALSE(player.dead());
      player.step({.attackPressed = tick % 16 == 0});
    }
    player.step({});
    EXPECT_TRUE(player.dead());
  }
}

TEST_F(CrackdownTest, BeamEndsAtTheFirstWall) {
  auto player = den(0, corner);
  bool outside = false;
  bool inside = false;
  for (i32 tick = 0; tick < 200; ++tick) {
    player.step({});
    const auto beam = raid(player).beam;
    const bool window = std::ranges::any_of(findArt<RaidArt>(upstairs.scenes)->windows, [&](const auto& glass) { return beam.x >= glass.bounds.left && beam.x + 1 <= glass.bounds.right; });
    if (window) {
      EXPECT_LT(beam.y, 380) << beam.x;
      EXPECT_GT(beam.y, 340) << beam.x;
      inside = true;
    } else {
      EXPECT_GT(beam.y, 448) << beam.x;
      outside = true;
    }
    EXPECT_GT(beam.x, 270);
    EXPECT_LT(beam.x, 460);
  }
  EXPECT_TRUE(inside && outside);
}

TEST_F(CrackdownTest, PoliceWaitDownstairs) {
  EXPECT_EQ(findArt<RaidArt>(downstairs.scenes)->vehicles.size(), 3u);
  auto state = RoomSession(downstairs, downstairs.spawn).state();
  for (auto& enemy : state.enemies) enemy.corpse = EnemySprite::BackBlunt;
  RoomSession player(downstairs, downstairs.stairs.front().arrival, std::move(state));
  player.step({});
  EXPECT_TRUE(raid(player).officers.empty());
  EXPECT_TRUE(roomDraws(player, "sprSwatVan_").empty());
  EXPECT_TRUE(player.stairsOpen());
  const auto van = findArt<RaidArt>(downstairs.scenes)->vehicles.front().bounds;
  const auto blocks = [&] { return std::ranges::contains(downstairs.geometry(player.state()).obstacles, van); };
  const auto shielded = [&] {
    return stopsBullet(downstairs, player.state(), collisionShape(downstairs.enemyAssets.bulletMask, van.center()));
  };
  EXPECT_FALSE(blocks());
  EXPECT_FALSE(shielded());

  player.finishMission();
  player.finishMission();
  player.arrive();
  player.finishMission();
  player.arrive();
  EXPECT_EQ(raid(player).officers.size(), 4u) << "They come only once";
  EXPECT_TRUE(blocks());
  EXPECT_TRUE(shielded()) << "The van stops bullets as soon as it is there";
  EXPECT_EQ(roomDraws(player, "sprSwatVan_").size(), 1u);
  EXPECT_EQ(roomDraws(player, "sprCopCar_").size(), 4u) << "Two cars with their shadows";
  EXPECT_TRUE(player.stairsOpen());

  // They walk around, and nobody gets stuck.
  player.setInvulnerable(true);
  std::vector<glm::vec2> places;
  std::vector<f32> ways(4);
  for (i32 tick = 0; tick < 600; ++tick) {
    if (tick % 60 == 0) {
      for (usize index = 0; index < places.size(); ++index) ways[index] += glm::distance(places[index], raid(player).officers[index].body.position);
      places.clear();
      for (const auto& officer : raid(player).officers) places.push_back(officer.body.position);
    }
    player.step({});
  }
  EXPECT_GT(std::ranges::count_if(ways, [](f32 way) { return way > 200; }), 2);
}

// Plays the upper floor until the player stands on the stairs with the police behind him.
TEST_F(CrackdownTest, RetryStartsTheFloorAgain) {
  GameRun run(rooms / "rmSwatUpstairs.room");
  EXPECT_EQ(run.music(), Music::Crystals);
  EXPECT_EQ(run.sirenVolume(), 0);
  const auto all = run.player().remainingEnemies();
  EXPECT_EQ(all, 14u);
  MissionBot bot(run);
  // A rifle shoots past a dog that stands on the bot.
  bot.carry({.weapon = WeaponKind::Bat});
  // The bot sets the checkpoint anew with its weapon, so compare with this one.
  bot.clearFloor();
  for (i32 tick = 0; tick < 1'500 && raid(run.player()).officers.size() < 9; ++tick) run.step({});
  EXPECT_TRUE(run.player().missionDone());
  EXPECT_EQ(run.music(), Music::Release);
  EXPECT_EQ(run.sirenVolume(), 1);

  GameRun fresh(rooms / "rmSwatUpstairs.room");
  auto state = fresh.player().state();
  for (usize index = 3; index < state.enemies.size(); ++index) state.enemies[index].active = false;
  const glm::vec2 place{300, 400};
  fresh.setTrial(RoomSession(fresh.room(), place, std::move(state)));
  for (i32 tick = 0; tick < 3'000 && !fresh.player().dead(); ++tick) fresh.step({});
  ASSERT_TRUE(fresh.player().dead());
  EXPECT_EQ(fresh.sirenVolume(), 1);
  fresh.retry();
  EXPECT_EQ(raid(fresh.player()).phase, RaidPhase::Waiting);
  EXPECT_TRUE(raid(fresh.player()).officers.empty());
  EXPECT_FALSE(raid(fresh.player()).siren);
  EXPECT_FALSE(fresh.player().missionDone());
  EXPECT_EQ(fresh.player().remainingEnemies(), 3u);
  EXPECT_EQ(fresh.music(), Music::Crystals);
  EXPECT_EQ(fresh.sirenVolume(), 0);
}

TEST_F(CrackdownTest, StairsWaitForThePolice) {
  // Everybody is dead before the police come. The player cannot leave for an entrance where nothing has happened.
  GameRun run(rooms / "rmSwatDownstairs.room");
  const auto clear = [&] {
    auto state = run.player().state();
    for (auto& enemy : state.enemies) enemy.corpse = EnemySprite::BackBlunt;
    run.setTrial(RoomSession(run.room(), run.room().stairs.front().arrival, std::move(state)));
  };
  const auto take = [&](RoomId next) {
    const auto direction = run.room().stairs.front().direction;
    for (i32 tick = 0; tick < 80 && run.room().id != next; ++tick) run.step({.movement = direction});
    ASSERT_EQ(run.room().id, next);
  };
  clear();
  run.step({});
  EXPECT_FALSE(run.player().carReady());
  EXPECT_EQ(roomDraws(run.player(), "sprGoArrow_").size(), 1u);
  take(RoomId::DenFloor);
  clear();
  i32 steps = 0;
  for (; steps < 400 && raid(run.player()).officers.empty(); ++steps) {
    EXPECT_FALSE(run.player().stairsOpen());
    EXPECT_TRUE(roomDraws(run.player(), "sprGoArrow_").empty());
    run.setInvulnerable(true);
    run.step({.movement = run.room().stairs.front().direction});
    ASSERT_EQ(run.room().id, RoomId::DenFloor);
  }
  EXPECT_LT(steps, 300) << "He does not wait longer than a few seconds";
  EXPECT_TRUE(run.player().missionDone());
  EXPECT_EQ(roomDraws(run.player(), "sprGoArrow_").size(), 1u);
  take(RoomId::DenEntrance);
  EXPECT_TRUE(run.player().missionDone());
  EXPECT_TRUE(run.player().carReady());
  EXPECT_EQ(raid(run.player()).officers.size(), 4u);
  EXPECT_EQ(roomDraws(run.player(), "sprGoArrow_").size(), 0u);
  EXPECT_EQ(roomDraws(run.player(), "sprArrowGray_").size(), 1u);
  EXPECT_EQ(run.music(), Music::Release);

  // A death downstairs starts there again, with the police in their first places.
  const auto places = raid(run.player()).officers;
  run.setInvulnerable(false);
  const MissionBot bot(run);
  for (i32 tick = 0; tick < 3'000 && !run.player().dead(); ++tick) run.step({.movement = bot.toward({304, 440})});
  ASSERT_TRUE(run.player().dead());
  run.retry();
  EXPECT_EQ(run.room().id, RoomId::DenEntrance);
  EXPECT_TRUE(run.player().missionDone());
  ASSERT_EQ(raid(run.player()).officers.size(), 4u);
  for (usize index = 0; index < 4; ++index) EXPECT_EQ(raid(run.player()).officers[index].body.position, places[index].body.position);

  // Upstairs the others go on with their search.
  run.setInvulnerable(true);
  for (i32 tick = 0; tick < 40; ++tick) run.step({});
  take(RoomId::DenFloor);
  EXPECT_FALSE(raid(run.player()).officers.empty());
  EXPECT_TRUE(run.player().stairsOpen());
}

TEST_F(CrackdownTest, DoorsSwingOnBehindTheCar) {
  // The officers run through them while the player gets in.
  const auto front = doorAt(downstairs, {288, 549});
  auto state = RoomSession(downstairs, downstairs.spawn).state();
  for (auto& enemy : state.enemies) enemy.active = false;
  RoomSession player(downstairs, {304, 520}, std::move(state));
  player.finishMission();
  player.finishMission();
  player.arrive();
  player.setInvulnerable(true);
  for (i32 tick = 0; tick < 100 && player.car().phase == CarPhase::Parked; ++tick) player.step({.movement = {0, 1}});
  ASSERT_NE(player.car().phase, CarPhase::Parked);
  const auto& door = player.state().doors[front];
  ASSERT_NE(door.swingSpeed, 0);
  const auto before = door.angle;
  player.step({});
  EXPECT_NE(door.angle, before);
}

TEST_F(CrackdownTest, NobodyDiesOnTheWayOut) {
  // Three officers shoot at a player who has just reached the stairs. He used to fall and to stand up again on the next floor.
  GameRun run(rooms / "rmSwatUpstairs.room");
  const auto stairs = run.room().stairs.front();
  auto state = facing(stairs.arrival - stairs.direction * 34.0F, stairs.arrival).state();
  state.missionDone = true;
  auto& officers = findScene<RaidScene>(state.scenes)->raid.officers;
  officers.front().body.mode = EnemyMode::Charge;
  officers.front().body.attackReload = 0;
  officers.resize(3, officers.front());
  for (usize index = 0; index < 3; ++index) officers[index].body.position.x += 8 * static_cast<f32>(index) - 8;
  run.setTrial(RoomSession(run.room(), stairs.arrival, std::move(state), {WeaponKind::Rifle, 24}));
  for (i32 tick = 0; tick < 20 && !run.leaving(); ++tick) {
    run.setInvulnerable(true);
    run.step({.movement = stairs.direction});
  }
  ASSERT_TRUE(run.leaving());
  run.setInvulnerable(false);
  bool shots = false;
  for (i32 tick = 0; tick < 40 && run.room().id == RoomId::DenFloor; ++tick) {
    run.step({});
    shots |= std::ranges::contains(run.player().state().sounds, Sound::EnemyRifle);
    EXPECT_FALSE(run.player().dead()) << tick;
  }
  EXPECT_TRUE(shots);
  ASSERT_EQ(run.room().id, RoomId::DenEntrance);
  EXPECT_EQ(run.player().inventory().weapon, WeaponKind::Rifle);
  EXPECT_FALSE(run.player().invulnerable()) << "Only the way out is safe";
}

TEST(CrackdownRewardTest, GoodResultGivesTheMaskOfRami) {
  const auto result = [](i32 points) { return MissionResults{.kills = {26, points}, .elapsedSteps = 18'000, .chapter = Chapter::Crackdown}; };
  EXPECT_FALSE(ResultsScreen(result(20'000), {.masks = 1}).newMask());
  ResultsScreen screen(result(68'000), {.masks = 1});
  ASSERT_TRUE(screen.newMask());
  while (screen.page() != ResultsPage::Mask) {
    for (i32 tick = 0; tick < 600 && !screen.canContinue(); ++tick) screen.step(true, false);
    screen.nextPage();
  }
  screen.step(false, true);
  EXPECT_TRUE(screen.progress().masks.test(ramiMask));
}

class CrackdownStoryTest : public GameTest {
protected:
  static void walkTo(GameRun& run, glm::vec2 target) {
    for (i32 tick = 0; tick < 400 && glm::distance(run.player().position(), target) >= 4; ++tick) {
      run.step({.movement = glm::normalize(target - run.player().position())});
    }
    ASSERT_LT(glm::distance(run.player().position(), target), 4) << target.x << ' ' << target.y;
  }
  static void click(GameRun& run, glm::vec2 target) {
    run.step({.look = cursorOver(run.player(), target)});
    run.step({.look = cursorOver(run.player(), target), .attackPressed = true});
  }
};

TEST_F(CrackdownStoryTest, TapThatTurnsThePageLeavesThePlayerAsHeStands) {
  // The mouse turns the player in a talk, as in GMX. A finger only points at the words, so a tap must not.
  GameRun run(rooms / "rmSequence10.room", {.totalScore = 100'000, .masks = 0b1111111111, .mask = tonyMask});
  run.startWithMaskMenu();
  for (i32 tick = 0; tick < 290; ++tick) run.step({});
  for (const auto point : {glm::vec2{472, 384}, {472, 312}, {336, 296}, {265, 296}, {262, 204}, {262, 172}}) walkTo(run, point);
  click(run, {260, 148});
  ASSERT_TRUE(run.player().talking());
  const auto before = run.player().facing();
  run.step({.look = glm::vec2{-200, 100}});
  const auto facing = run.player().facing();
  EXPECT_NE(facing, before) << "The mouse still turns him";
  for (const auto place : {glm::vec2{200, 100}, {0, -120}, {200, -100}}) {
    ASSERT_TRUE(run.player().talking());
    run.step({.look = place, .assist = true});
    run.step({.look = place, .attackPressed = true, .assist = true});
    run.step({.assist = true});
    EXPECT_EQ(run.player().facing(), facing) << place.x << ' ' << place.y;
  }
}

TEST_F(CrackdownStoryTest, CrackdownFromTheMorningToTheDriveHome) {
  GameRun run(rooms / "rmSequence10.room", {.totalScore = 100'000, .masks = 0b1111111111, .mask = tonyMask});
  EXPECT_EQ(run.music(), Music::DeepCover);
  EXPECT_TRUE(findArt<HomeArt>(run.room().scenes)->papers.empty());
  run.startWithMaskMenu();
  EXPECT_TRUE(run.player().dateFade());
  for (i32 tick = 0; tick < 290; ++tick) run.step({});
  for (const auto point : {glm::vec2{472, 384}, {472, 312}, {336, 296}, {265, 296}, {262, 204}, {262, 172}}) walkTo(run, point);
  click(run, {260, 148});
  ASSERT_TRUE(run.player().talking());
  EXPECT_EQ(run.player().conversation()->page(), 0u);
  EXPECT_TRUE(run.player().inventory().order);
  finishConversation(run);
  for (i32 tick = 0; tick < 30; ++tick) run.step({});
  for (const auto point : {glm::vec2{265, 290}, {336, 290}, {336, 242}, {346, 200}, {380, 120}, {560, 120}, {560, 60}}) walkTo(run, point);
  for (i32 tick = 0; tick < 100 && run.room().id == RoomId::TenthHome; ++tick) run.step({.movement = {-1, 0}});
  ASSERT_EQ(run.room().id, RoomId::TenthHomeHall);
  for (const auto point : {glm::vec2{380, 60}, {380, 100}, {520, 100}, {520, 160}, {520, 204}, {600, 204}, {600, 156}}) walkTo(run, point);
  for (i32 tick = 0; tick < 300 && !run.chapterTitle(); ++tick) run.step({.movement = {1, 0}});
  ASSERT_TRUE(run.chapterTitle());
  EXPECT_EQ(run.chapterTitle()->chapter(), Chapter::Crackdown);
  EXPECT_EQ(run.music(), Music::Crystals);
  for (i32 tick = 0; tick < 400 && run.chapterTitle(); ++tick) run.step({});
  ASSERT_EQ(run.room().id, RoomId::DenEntrance);
  ASSERT_TRUE(run.player().choosingMask());
  for (i32 tick = 0; tick < 200 && run.player().choosingMask(); ++tick) run.step({.attackPressed = tick % 10 == 9});
  EXPECT_EQ(run.player().mask(), tonyMask);

  // The lower floor and then the upper one, where the police come.
  MissionBot bot(run);
  bot.carry({.weapon = WeaponKind::Rifle, .ammo = 1'000'000});
  bot.clearFloor();
  run.step({});
  EXPECT_FALSE(run.player().missionDone());
  EXPECT_EQ(run.player().hud().bannerText(), texts().hud->stage_clear);
  bot.go(run.room().stairs.front().arrival);
  bot.leave(run.room().stairs.front().direction, RoomId::DenFloor);
  i32 clears = 0;
  bool shown = false;
  for (i32 tick = 0; tick < 20 && run.player().remainingEnemies() > 0; ++tick) bot.clearFloor();
  for (i32 tick = 0; tick < 1'400; ++tick) {
    run.setInvulnerable(true);
    run.step({});
    const bool shows = run.player().hud().bannerText() == texts().hud->chapter_clear;
    if (shows && !shown) ++clears;
    shown = shows;
  }
  EXPECT_LE(clears, 1);
  EXPECT_TRUE(run.player().missionDone());
  EXPECT_EQ(findScene<RaidScene>(run.player().state().scenes)->raid.officers.size(), 9u);
  bot.go(run.room().stairs.front().arrival);
  bot.leave(run.room().stairs.front().direction, RoomId::DenEntrance);
  EXPECT_TRUE(run.player().missionDone());
  EXPECT_TRUE(run.player().carReady());
  bot.go({304, 530});
  for (i32 tick = 0; tick < 900 && !run.results(); ++tick) {
    run.setInvulnerable(true);
    run.step({.movement = {0, 1}});
  }
  ASSERT_TRUE(run.results());
  EXPECT_EQ(run.sirenVolume(), 0);
  EXPECT_EQ(run.results()->summary.chapter, Chapter::Crackdown);
  // The police can be faster with the last ones.
  EXPECT_GE(run.results()->summary.kills.defeated, 12 + 10);
  for (i32 tick = 0; tick < 6'000 && run.results(); ++tick) run.step({.attackPressed = tick % 2 == 0});

  ASSERT_EQ(run.room().id, RoomId::ThirdPizzaShop);
  EXPECT_EQ(run.music(), Music::Daisuke);
  for (i32 tick = 0; tick < 400 && !run.drive(); ++tick) run.step({.movement = {0, 1}});
  ASSERT_TRUE(run.drive());
  for (i32 tick = 0; tick < 400 && run.drive(); ++tick) run.step({});
  EXPECT_FALSE(run.finished());
  EXPECT_EQ(run.room().id, RoomId::EleventhHome) << "The drive home leads to Hot & Heavy";
}

TEST_F(CrackdownStoryTest, SomebodyElseStandsBehindTheCounterOfTheThirdPizzaShop) {
  GameRun run(rooms / "rmPizzaHut3.room");
  EXPECT_EQ(run.music(), Music::Daisuke);
  const auto face = [&](std::string_view sprite) {
    std::vector<SpriteDraw> draws;
    run.player().appendHudDraws(draws, {480, 270}, std::nullopt);
    return std::ranges::any_of(draws, [&](const SpriteDraw& draw) { return draw.texture.string().starts_with(sprite); });
  };
  EXPECT_EQ(roomDraws(run.player(), "sprDogPetCorpse_").size(), 2u);
  for (const auto point : {glm::vec2{220, 240}, {200, 236}, {200, 140}, {230, 136}}) walkTo(run, point);
  run.step({.attackPressed = true});
  ASSERT_TRUE(run.player().talking());
  for (i32 tick = 0; tick < 40; ++tick) run.step({});
  EXPECT_TRUE(face("sprAssassinBloodyFace_"));
  finishConversation(run);
  for (i32 tick = 0; tick < 60; ++tick) run.step({.attackPressed = tick % 10 == 0});
  EXPECT_FALSE(run.player().talking()) << "He says it once";
  EXPECT_FALSE(findScene<ShopScene>(run.player().state().scenes)->shop.giftTaken) << "There is no pizza tonight";

  // The dead man speaks first, and his dog a moment later.
  for (const auto point : {glm::vec2{200, 140}, {200, 236}, {224, 240}, {224, 296}}) walkTo(run, point);
  EXPECT_FALSE(run.player().talking());
  for (i32 tick = 0; tick < 100 && !run.player().talking(); ++tick) run.step({.movement = {-1, 0}});
  ASSERT_TRUE(run.player().talking());
  EXPECT_LT(glm::distance(run.player().position(), *findArt<ShopArt>(run.room().scenes)->deadMan), 40);
  for (i32 tick = 0; tick < 40; ++tick) run.step({});
  EXPECT_TRUE(face("sprDogCorpseFace_"));
  finishConversation(run);
  i32 silence = 0;
  for (; silence < 100 && !run.player().talking(); ++silence) run.step({});
  EXPECT_NEAR(silence, 20, 2);
  for (i32 tick = 0; tick < 40; ++tick) run.step({});
  EXPECT_TRUE(face("sprDogFace_"));
  finishConversation(run);
  for (i32 tick = 0; tick < 100; ++tick) run.step({});
  EXPECT_FALSE(run.player().talking());
  EXPECT_FALSE(run.player().conversation());

  for (const auto point : {glm::vec2{224, 292}}) walkTo(run, point);
  for (i32 tick = 0; tick < 400 && !run.drive(); ++tick) run.step({.movement = {0, 1}});
  ASSERT_TRUE(run.drive());
}

}
}
