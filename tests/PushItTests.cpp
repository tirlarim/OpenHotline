#include "MissionBot.hpp"
#include "scene/Angles.hpp"
#include "scene/Delusion.hpp"
#include "scene/Home.hpp"

namespace oh::test {
namespace {

TEST_F(GameTest, RufusSurvivesOneBullet) {
  const auto room = loadRoom(rooms / "rmTrainstationEntrance.room");
  constexpr glm::vec2 place{160, 230};
  for (u32 seed = 0; seed < 20; ++seed) {
    // The bullets arrive one after another.
    const auto survives = [&](i32 bullets) {
      auto state = movementSession(room, place).state();
      state.random.seed(seed);
      for (i32 index = 1; index <= bullets; ++index) {
        const auto origin = place + glm::vec2(32 * index, 0);
        state.bullets.push_back({origin, origin, origin, 180, 16, true});
      }
      RoomSession player(room, place, std::move(state));
      player.wearMask(rufusMask);
      for (i32 tick = 0; tick < 12; ++tick) player.step({});
      EXPECT_TRUE(player.state().bullets.empty());
      return !player.dead();
    };
    EXPECT_TRUE(survives(1));
    EXPECT_FALSE(survives(2));
  }
}

// In the source the same player goes to the next floor. Only a restart heals him.
TEST_F(GameTest, WoundGoesAlongToTheNextFloor) {
  GameRun run(rooms / "rmHouse3Downstairs.room", {.masks = 1U << rufusMask | 1U, .mask = rufusMask});
  const auto place = run.room().stairs.front().arrival;
  auto state = run.player().state();
  for (auto& enemy : state.enemies) enemy.corpse = EnemySprite::BackBlunt;
  const auto origin = place + glm::vec2(8, 0);
  state.bullets.push_back({origin, origin, origin, 180, 4, true});
  run.setTrial(RoomSession(run.room(), place, std::move(state)));
  for (i32 tick = 0; tick < 6; ++tick) run.step({});
  ASSERT_EQ(run.player().wounds(), 1);
  const auto direction = run.room().stairs.front().direction;
  for (i32 tick = 0; tick < 200 && run.room().id == RoomId::ClubEntrance; ++tick) run.step({.movement = direction});
  ASSERT_NE(run.room().id, RoomId::ClubEntrance);
  EXPECT_EQ(run.player().wounds(), 1);
  run.retry();
  EXPECT_EQ(run.player().wounds(), 0);
}

TEST_F(GameTest, DrillKnocksOutAndFinishesOnTheFloor) {
  const auto room = loadRoom(rooms / "rmTrainstationEntrance.room");
  const auto holding = [&](CombatTrial kind) {
    const auto trial = makeCombatTrial(room, kind, WeaponKind::None);
    return RoomSession(room, trial.position(), trial.state(), {.weapon = WeaponKind::Drill}, trial.facing());
  };
  auto fighter = holding(CombatTrial::Strike);
  EXPECT_TRUE(bodySprite(fighter).starts_with("sprPWalkDrill_"));
  fighter.step({.look = glm::vec2(60, 0), .attackPressed = true});
  EXPECT_TRUE(bodySprite(fighter).starts_with("sprPAttackDrill_"));
  for (i32 tick = 0; tick < 20; ++tick) fighter.step({.look = glm::vec2(60, 0)});
  EXPECT_TRUE(fighter.state().enemies.front().knockedOut);
  EXPECT_FALSE(fighter.state().enemies.front().corpse);

  auto killer = holding(CombatTrial::Execution);
  killer.step({.executePressed = true});
  ASSERT_TRUE(killer.executing());
  EXPECT_TRUE(std::ranges::contains(killer.state().sounds, Sound::Drill));
  EXPECT_TRUE(bodySprite(killer).starts_with("sprPKillDrill_"));
  i32 steps = 0;
  const auto clouds = [&] { return std::ranges::count(killer.state().effects.particles, EffectSprite::BloodSmoke, &Effect::sprite); };
  isize most = 0;
  for (; steps < 200 && killer.executing(); ++steps) {
    killer.step({});
    if (steps < 14) EXPECT_EQ(clouds(), 0) << "The drill is not in the body yet";
    most = std::max<isize>(most, clouds());
  }
  EXPECT_NEAR(steps, 95, 2);
  EXPECT_GE(most, 3) << "Clouds of blood when the drill goes in";
  EXPECT_EQ(killer.state().enemies.front().corpse, EnemySprite::BackDrilled);
  EXPECT_EQ(killer.inventory().weapon, WeaponKind::Drill);
  EXPECT_EQ(killer.score().summary(0).kills.points, 600);
  EXPECT_TRUE(std::ranges::contains(killer.score().summary(0).feats, Feat{Feat::Kind::Execution}));
  EXPECT_FALSE(enemiesUse(WeaponKind::Drill));
}

TEST_F(GameTest, CarlStartsWithADrill) {
  GameRun run(rooms / "rmApartment1Entrance.room", {.masks = 1U << carlMask | 1U, .mask = carlMask});
  run.startWithMaskMenu();
  EXPECT_EQ(run.player().inventory().weapon, WeaponKind::None);
  for (i32 tick = 0; tick < 60; ++tick) run.step({});
  run.step({.executePressed = true});
  for (i32 tick = 0; tick < 300 && run.player().choosingMask(); ++tick) run.step({});
  EXPECT_EQ(run.player().mask(), carlMask);
  EXPECT_EQ(run.player().inventory().weapon, WeaponKind::Drill);
  run.retry();
  EXPECT_EQ(run.player().inventory().weapon, WeaponKind::Drill);
}

class ClubTest : public GameTest {
protected:
  void SetUp() override {
    GameTest::SetUp();
    if (IsSkipped()) return;
    entrance = loadRoom(rooms / "rmHouse3Downstairs.room");
    basement = loadRoom(rooms / "rmHouse3Basement.room");
    upstairs = loadRoom(rooms / "rmHouse3Upstairs.room");
  }

  static usize count(const Room& room, EnemyKind kind) {
    return static_cast<usize>(std::ranges::count(room.enemies, kind, &EnemySpawn::kind));
  }

  // A room where only one enemy is left, with the player at this offset from him.
  static RoomSession meet(const Room& room, EnemyKind kind, glm::vec2 offset, u32 seed = 1) {
    auto state = RoomSession(room, room.spawn).state();
    state.random.seed(seed);
    glm::vec2 place{0, 0};
    for (auto& enemy : state.enemies) {
      enemy.active = enemy.kind == kind && place == glm::vec2(0);
      if (enemy.active) place = enemy.position;
    }
    return {room, place + offset, std::move(state)};
  }

  static const EnemyState& only(const RoomSession& player) {
    return *std::ranges::find(player.state().enemies, true, &EnemyState::active);
  }

  Room entrance;
  Room basement;
  Room upstairs;
};

TEST_F(ClubTest, HasGuestsOnThreeFloors) {
  EXPECT_EQ(entrance.id, RoomId::ClubEntrance);
  EXPECT_EQ(entrance.enemies.size(), 10u);
  EXPECT_EQ(count(entrance, EnemyKind::Drinking), 1u);
  EXPECT_EQ(count(entrance, EnemyKind::Sitting), 1u);
  EXPECT_EQ(count(entrance, EnemyKind::Sentry), 3u);
  EXPECT_EQ(count(entrance, EnemyKind::Dog), 2u);
  EXPECT_EQ(basement.id, RoomId::ClubBasement);
  EXPECT_EQ(basement.enemies.size(), 7u);
  EXPECT_EQ(count(basement, EnemyKind::Drinking), 1u);
  EXPECT_EQ(upstairs.id, RoomId::ClubUpstairs);
  EXPECT_EQ(upstairs.enemies.size(), 11u);
  EXPECT_EQ(count(upstairs, EnemyKind::Phoning), 1u);
  ASSERT_TRUE(basement.token);
  EXPECT_EQ(basement.token->letter, chapterInfo(Chapter::PushIt).letter);
}

// The leather couches beside the dance floor go around a corner. The player stands above their short ends, where their
// square mask kept him away.
TEST_F(ClubTest, PlayerStandsAboveTheShortEndOfTheCouch) {
  EXPECT_FALSE(overlaps(entrance, {106, 210}));
  EXPECT_TRUE(overlaps(entrance, {106, 244}));
  EXPECT_FALSE(overlaps(entrance, {510, 210}));
  EXPECT_TRUE(overlaps(entrance, {510, 244}));
}

// Below the stairs a wall ends above the post of the corner, and another one ends beside it. Only a tile covered the post,
// and the player put a corner of his mask into it.
TEST_F(ClubTest, PostWhereTwoWallsEndIsSolid) {
  EXPECT_TRUE(overlaps(upstairs, {266, 522}));
  EXPECT_FALSE(overlaps(upstairs, {272, 522}));
  EXPECT_FALSE(overlaps(upstairs, {266, 528}));
}

TEST_F(ClubTest, DrinkerTakesASipNowAndThen) {
  auto player = meet(basement, EnemyKind::Drinking, {220, -200});
  i32 sips = 0;
  for (i32 tick = 0; tick < 1'000; ++tick) {
    const auto frame = only(player).frame;
    player.step({});
    ASSERT_EQ(only(player).sprite(), EnemySprite::Drinking) << "He does not see the player";
    if (only(player).frame < frame) ++sips;
  }
  EXPECT_GE(sips, 3);
  EXPECT_LE(sips, 5);
}

TEST_F(ClubTest, DrinkerGetsUpWithAWeapon) {
  std::set<EnemyKind> kinds;
  for (u32 seed = 1; seed <= 12; ++seed) {
    auto player = meet(basement, EnemyKind::Drinking, {60, 0}, seed);
    player.setInvulnerable(true);
    bool rises = false;
    for (i32 tick = 0; tick < 60 && only(player).kind == EnemyKind::Drinking; ++tick) {
      player.step({});
      rises |= only(player).sprite() == EnemySprite::Rise;
    }
    EXPECT_TRUE(rises);
    EXPECT_TRUE(only(player).alerted());
    EXPECT_NE(only(player).weapon, WeaponKind::None);
    kinds.insert(only(player).kind);
  }
  EXPECT_EQ(kinds, (std::set{EnemyKind::Gunman, EnemyKind::Stationary}));
}

TEST_F(ClubTest, ManWithThePhoneDropsItAndDrawsAGun) {
  for (u32 seed = 1; seed <= 12; ++seed) {
    auto player = meet(upstairs, EnemyKind::Phoning, {0, 60}, seed);
    player.setInvulnerable(true);
    EXPECT_EQ(only(player).sprite(), EnemySprite::Phoning);
    const auto phones = [&] { return std::ranges::count(player.state().effects.stains, EffectSprite::CellPhone, &Effect::sprite); };
    EXPECT_EQ(phones(), 0);
    for (i32 tick = 0; tick < 40; ++tick) player.step({});
    EXPECT_EQ(only(player).kind, EnemyKind::Gunman);
    EXPECT_TRUE(isGun(only(player).weapon));
    ASSERT_EQ(phones(), 1) << "It stays on the floor";
    EXPECT_FALSE(roomDraws(player, "sprCellPhone_").empty());
  }
}

TEST_F(ClubTest, DeadManOnTheDanceFloorHasTheMaskOfCarl) {
  GameRun run(rooms / "rmHouse3Downstairs.room");
  ASSERT_EQ(run.room().hiddenMasks.size(), 1u);
  EXPECT_EQ(run.room().hiddenMasks.front().mask, carlMask);
  const auto place = run.room().hiddenMasks.front().head.position;
  auto state = run.player().state();
  for (auto& enemy : state.enemies) enemy.active = false;
  state.weapons.clear();
  run.setTrial(RoomSession(run.room(), place + glm::vec2(0, 60), std::move(state)));
  const auto heads = [&] { return roomDraws(run.player(), "sprLocustDead_1").size(); };
  const auto take = [&] {
    run.step({.secondaryPressed = true, .secondaryHeld = true});
    run.step({.secondaryReleased = true});
  };
  EXPECT_EQ(heads(), 1u);
  take();
  EXPECT_FALSE(run.player().state().masksTaken.test(carlMask)) << "He is too far away";
  walkTo(run, {0, -1}, place.y + 10);
  EXPECT_GT(heads(), 1u) << "It floats over its shadow for a player who is near";
  take();
  EXPECT_TRUE(run.player().state().masksTaken.test(carlMask));
  EXPECT_EQ(heads(), 0u);
  EXPECT_EQ(roomDraws(run.player(), "sprLocustDead_0").size(), 1u);
}

TEST_F(ClubTest, FrontDoorKnocksOutTheManBehindItAndLeavesABat) {
  for (u32 seed = 1; seed <= 10; ++seed) {
    auto state = RoomSession(entrance, entrance.spawn, std::nullopt, {}, 0, {}, seed).state();
    state.weapons.clear();
    const auto man = static_cast<usize>(std::ranges::find(state.enemies, EnemyKind::Smoke, &EnemyState::kind) - state.enemies.begin());
    ASSERT_LT(glm::distance(state.enemies[man].position, entrance.spawn), 60);
    RoomSession player(entrance, entrance.spawn, std::move(state));
    player.setInvulnerable(true);
    for (i32 tick = 0; tick < 40 && !player.state().enemies[man].knockedOut; ++tick) player.step({.movement = {0, 1}});
    ASSERT_TRUE(player.state().enemies[man].knockedOut) << seed;
    ASSERT_EQ(player.state().weapons.size(), 1u);
    EXPECT_EQ(player.state().weapons.front().kind, WeaponKind::Bat);
  }
}

TEST_F(ClubTest, TilesOfTheDanceFloorChangeTheirColors) {
  ASSERT_TRUE(entrance.danceFloor && basement.danceFloor);
  EXPECT_FALSE(upstairs.danceFloor);
  EXPECT_EQ(entrance.danceFloor->tiles.size(), 25u);
  EXPECT_EQ(basement.danceFloor->tiles.size(), 151u);
  RoomSession player(entrance, entrance.spawn);
  const auto tiles = roomDraws(player, "sprDanceFloor_");
  EXPECT_EQ(tiles.size(), 25u);
  EXPECT_EQ(roomDraws(player, "sprDanceFloorFrame_").size(), 25u);
  EXPECT_EQ(roomDraws(player, "sprDanceFloorLight").size(), 25u);
  std::set<std::string> glows;
  for (i32 tick = 0; tick < 8; ++tick) {
    player.step({});
    for (const auto& glow : roomDraws(player, "sprDanceFloorLight")) {
      EXPECT_TRUE(glow.additive);
      glows.insert(glow.texture.string().substr(0, 19));
    }
  }
  EXPECT_EQ(glows.size(), 4u) << "The pulse has four pictures";
  const auto later = roomDraws(player, "sprDanceFloor_");
  EXPECT_NE(later.front().color, tiles.front().color);
  EXPECT_NE(later.front().texture, tiles.front().texture);
}

TEST_F(ClubTest, SpotlightsStayOnTheDanceFloorAndLeaveTheFightAlone) {
  RoomSession player(basement, basement.spawn);
  const auto& lights = basement.danceFloor->spotlights;
  ASSERT_EQ(lights.size(), 4u);
  std::vector<glm::vec2> first;
  f32 longest = 0;
  for (i32 tick = 0; tick < 4'000; ++tick) {
    player.step({});
    const auto& spots = player.state().spotlights;
    if (tick == 0) std::ranges::transform(spots, std::back_inserter(first), &SpotlightState::position);
    for (usize index = 0; index < spots.size(); ++index) {
      const auto& area = lights[index].area;
      const auto position = spots[index].position;
      ASSERT_GT(position.x, area.left) << "after " << tick;
      ASSERT_LT(position.x, area.right) << "after " << tick;
      ASSERT_GT(position.y, area.top) << "after " << tick;
      ASSERT_LT(position.y, area.bottom) << "after " << tick;
      longest = std::max(longest, glm::distance(position, first[index]));
    }
  }
  EXPECT_GT(longest, 60);
  // The rules have their own random numbers.
  Room plain = basement;
  plain.danceFloor.reset();
  RoomSession dark(plain, plain.spawn);
  for (i32 tick = 0; tick < 4'000; ++tick) dark.step({});
  for (usize index = 0; index < dark.state().enemies.size(); ++index) {
    EXPECT_EQ(dark.state().enemies[index].position, player.state().enemies[index].position);
  }
}

TEST_F(ClubTest, LampsThrowBeamsAndFlash) {
  constexpr glm::vec2 view{480, 270};
  RoomSession player(basement, basement.spawn);
  // Two lamps with four beams each, and four spotlights with a beam and a circle.
  EXPECT_EQ(player.viewBeams(view).size(), 12u);
  EXPECT_EQ(player.viewLights(view).size(), 4u);
  i32 dark = 0;
  for (i32 tick = 0; tick < 519; ++tick) {
    player.step({});
    EXPECT_EQ(player.viewBeams(view).empty(), player.viewLights(view).empty());
    if (player.viewBeams(view).empty()) ++dark;
  }
  EXPECT_EQ(dark, 130) << "They are off in every other step of the flashes";
  EXPECT_TRUE(RoomSession(upstairs, upstairs.spawn).viewBeams(view).empty());
}


// Walks through these places one after the other.
void follow(GameRun& run, std::initializer_list<glm::vec2> places) {
  MissionBot bot(run);
  for (const auto place : places) bot.go(place, 400);
}

TEST_F(GameTest, ThirdDreamEndsWithThreePredictions) {
  GameRun run(rooms / "rmBar2.room");
  run.startMission(rooms / "rmDream3.room");
  ASSERT_EQ(run.room().id, RoomId::ThirdDream);
  EXPECT_EQ(run.music(), Music::SilverLights);
  EXPECT_FALSE(run.player().masked());
  ASSERT_EQ(run.room().lights.size(), 3u);
  // The glass on the floor lies under the table.
  const auto& scenery = run.room().scenery.draws;
  EXPECT_EQ(std::ranges::count_if(scenery, [](const SpriteDraw& draw) { return draw.texture.string().starts_with("sprShards_") && draw.depth == 999; }), 8);
  EXPECT_EQ(std::ranges::count_if(scenery, [](const SpriteDraw& draw) { return draw.texture.string().starts_with("sprTinyShard_"); }), 24);
  EXPECT_EQ(std::ranges::count_if(scenery, [](const SpriteDraw& draw) { return draw.texture.string().starts_with("sprDreamSit_") && draw.color == 0x80000000; }), 3)
      << "Everybody in a chair has a shadow";

  for (i32 tick = 0; tick < 200 && !run.player().talking(); ++tick) run.step({.movement = {0, -1}});
  ASSERT_TRUE(run.player().talking());
  // The horse has the light on the left, the owl the one on the right, and the rooster the one in the middle.
  std::vector<glm::vec3> lit;
  for (i32 tick = 0; tick < 6'000 && !run.player().storyOver(); ++tick) {
    const auto& lights = run.player().state().story->lights;
    const auto on = std::ranges::find(lights, 1.0F, &LightState::target);
    if (run.player().talking() && on != lights.end()) {
      const auto color = run.room().lights[static_cast<usize>(on - lights.begin())].color;
      if (lit.empty() || lit.back() != color) lit.push_back(color);
    }
    run.step({.attackPressed = true});
  }
  const glm::vec3 aqua{0, 1, 1}, red{1, 0, 0}, yellow{1, 1, 0};
  EXPECT_EQ(lit, (std::vector{aqua, red, yellow, aqua, yellow}));
  for (i32 tick = 0; tick < 200 && run.room().id == RoomId::ThirdDream; ++tick) run.step({});
  EXPECT_EQ(run.room().id, RoomId::NinthHome);
  EXPECT_TRUE(run.player().dateFade());
}

TEST_F(GameTest, NinthMorningLeadsToTheClub) {
  GameRun run(rooms / "rmDream3.room", {.masks = 0b111111111});
  run.startWithMaskMenu();
  run.startMission(rooms / "rmSequence9.room");
  ASSERT_EQ(run.room().id, RoomId::NinthHome);
  EXPECT_EQ(run.music(), Music::DeepCover);
  EXPECT_TRUE(findArt<HomeArt>(run.room().scenes)->papers.empty()) << "Nothing lies around today";
  for (i32 tick = 0; tick < 290; ++tick) run.step({});
  EXPECT_FALSE(run.player().dateFade());

  follow(run, {{472, 384}, {472, 312}, {336, 296}, {265, 296}, {262, 204}, {262, 172}});
  run.step({.look = glm::vec2(0, -24)});
  run.step({.look = glm::vec2(0, -24), .attackPressed = true});
  ASSERT_TRUE(run.player().talking());
  EXPECT_TRUE(run.player().inventory().order);
  finishConversation(run);
  for (i32 tick = 0; tick < 30; ++tick) run.step({});
  follow(run, {{265, 290}, {336, 290}, {336, 242}, {346, 200}, {380, 120}, {560, 120}, {560, 60}});
  for (i32 tick = 0; tick < 100 && run.room().id == RoomId::NinthHome; ++tick) run.step({.movement = {-1, 0}});
  ASSERT_EQ(run.room().id, RoomId::NinthHomeHall);
  EXPECT_TRUE(run.player().carReady());
  follow(run, {{380, 60}, {380, 100}, {520, 100}, {520, 160}, {520, 204}, {600, 204}, {600, 156}});
  for (i32 tick = 0; tick < 300 && !run.chapterTitle(); ++tick) run.step({.movement = {1, 0}});
  ASSERT_TRUE(run.chapterTitle());
  EXPECT_EQ(run.chapterTitle()->chapter(), Chapter::PushIt);
  EXPECT_EQ(run.music(), Music::Perturbator);
  for (i32 tick = 0; tick < 400 && run.chapterTitle(); ++tick) run.step({});
  ASSERT_EQ(run.room().id, RoomId::ClubEntrance);
  EXPECT_TRUE(run.player().choosingMask());
  EXPECT_FALSE(run.trial());
}

class ThirdStoreTest : public GameTest {
protected:
  using Phase = DelusionState::Phase;

  static void act(GameRun& run) { run.step({.attackPressed = true}); }
  static Phase phase(const GameRun& run) { return findScene<DelusionScene>(run.player().state().scenes)->delusion.phase; }

  // Reads one speech to its end and stops at the first step of the next one.
  static void listen(GameRun& run) {
    const auto before = phase(run);
    for (i32 tick = 0; tick < 200 && phase(run) == before; ++tick) run.step({.attackPressed = true});
  }

  static usize seen(const GameRun& run, std::string_view sprite) { return roomDraws(run.player(), sprite).size(); }

  static usize noise(const GameRun& run) {
    std::vector<SpriteDraw> draws;
    run.player().appendHudDraws(draws, {480, 270}, glm::vec2(0));
    return static_cast<usize>(std::ranges::count_if(draws, [](const SpriteDraw& draw) { return draw.texture.string().starts_with("sprNoise_"); }));
  }
};

TEST_F(ThirdStoreTest, ClerkMakesTheDeadManDisappear) {
  GameRun run(rooms / "rmStore3.room");
  EXPECT_EQ(run.music(), Music::Daisuke);
  EXPECT_FALSE(run.player().masked());
  ASSERT_TRUE(findArt<DelusionArt>(run.room().scenes));
  act(run);
  EXPECT_FALSE(run.player().talking()) << "The clerk is too far away";
  EXPECT_EQ(seen(run, "sprBoss2CorpseStruggle_0"), 1u);
  EXPECT_EQ(seen(run, "sprAssassinStore_"), 0u);
  EXPECT_EQ(seen(run, "sprArrow_"), 1u);

  follow(run, {{231, 304}, {231, 339}, {336, 339}, {338, 350}});
  act(run);
  ASSERT_TRUE(run.player().talking());
  EXPECT_EQ(phase(run), Phase::Warning);
  EXPECT_EQ(seen(run, "sprArrow_"), 0u);
  listen(run);
  ASSERT_EQ(phase(run), Phase::Gurgle);
  const auto place = run.player().position();
  std::set<std::filesystem::path> movements;
  for (i32 tick = 0; tick < 100; ++tick) {
    run.step({.movement = {-1, 0}});
    for (const auto& draw : roomDraws(run.player(), "sprBoss2CorpseStruggle_")) movements.insert(draw.texture);
  }
  EXPECT_EQ(run.player().position(), place) << "The player can only listen";
  EXPECT_EQ(movements.size(), 10u);
  EXPECT_LT(run.player().camera().center.x, place.x + 60) << "The camera shows the dying man";
  listen(run);
  ASSERT_EQ(phase(run), Phase::Denial);
  for (i32 tick = 0; tick < 60; ++tick) run.step({});
  EXPECT_EQ(seen(run, "sprBoss2CorpseStruggle_0"), 1u) << "He lies still again";
  EXPECT_FALSE(run.noisy());
  listen(run);
  ASSERT_EQ(phase(run), Phase::Vanished);
  EXPECT_TRUE(std::ranges::contains(run.sounds(), Sound::Noise));
  EXPECT_GT(noise(run), 0u);
  std::vector<SpriteDraw> screen;
  run.player().appendHudDraws(screen, {480, 270}, glm::vec2(0));
  for (const auto& bar : screen | std::views::drop(screen.size() - 2)) {
    EXPECT_EQ(bar.texture, solidTexture) << "The black bars of the talk cover the noise";
    EXPECT_GT(bar.scale.y, 20);
  }
  EXPECT_EQ(seen(run, "sprBoss2CorpseStruggle_"), 0u);
  EXPECT_EQ(seen(run, "sprAssassinStore_"), 1u);
  i32 steps = 0;
  for (; steps < 30 && run.noisy(); ++steps) run.step({});
  EXPECT_EQ(steps, 10);
  EXPECT_EQ(noise(run), 0u);
  for (i32 tick = 0; tick < 60; ++tick) run.step({});
  EXPECT_FALSE(run.player().talking());

  // He has forgotten everything, and the noise comes back now and then.
  act(run);
  ASSERT_TRUE(run.player().talking());
  EXPECT_EQ(phase(run), Phase::Farewell);
  finishConversation(run);
  i32 bursts = 0;
  i32 covered = 0;
  for (i32 tick = 0; tick < 3'000; ++tick) {
    run.step({.attackPressed = tick % 60 == 0});
    EXPECT_FALSE(run.player().talking()) << "He has nothing more to say";
    bursts += static_cast<i32>(std::ranges::count(run.sounds(), Sound::Noise));
    covered += run.noisy() ? 1 : 0;
  }
  EXPECT_GT(bursts, 8);
  EXPECT_LT(bursts, 45);
  EXPECT_LT(covered, 400);

  follow(run, {{231, 339}, {212, 310}, {190, 304}, {124, 304}, {124, 352}});
  for (i32 tick = 0; tick < 300 && !run.drive(); ++tick) run.step({.movement = {-1, 0}});
  ASSERT_TRUE(run.drive());
  EXPECT_FALSE(run.noisy());
  for (i32 tick = 0; tick < 400 && run.drive(); ++tick) run.step({});
  EXPECT_FALSE(run.finished());
  EXPECT_EQ(run.room().id, RoomId::TenthHome) << "The drive home leads to Crackdown";
}

TEST_F(ThirdStoreTest, RestartBringsTheDeadManBack) {
  GameRun run(rooms / "rmStore3.room");
  for (const auto last : {Phase::Gurgle, Phase::Vanished}) {
    run.setTrial(RoomSession(run.room(), {338, 350}));
    act(run);
    while (phase(run) != last) listen(run);
    run.retry();
    EXPECT_EQ(phase(run), Phase::Silence);
    EXPECT_FALSE(run.player().talking());
    EXPECT_FALSE(run.noisy());
    EXPECT_EQ(seen(run, "sprBoss2CorpseStruggle_0"), 1u);
    EXPECT_EQ(seen(run, "sprAssassinStore_"), 0u);
    act(run);
    EXPECT_EQ(phase(run), Phase::Warning);
  }
}

TEST_F(ThirdStoreTest, PlayerCanLeaveWithoutAWord) {
  GameRun run(rooms / "rmStore3.room");
  follow(run, {{124, 304}, {124, 352}});
  for (i32 tick = 0; tick < 300 && !run.drive(); ++tick) run.step({.movement = {-1, 0}});
  EXPECT_TRUE(run.drive());
}

TEST_F(ThirdStoreTest, StrangerStandsInTheToiletOnlyAfterTheTalk) {
  const auto room = loadRoom(rooms / "rmStore3.room");
  const auto place = findArt<DelusionArt>(room.scenes)->stranger.front().position;
  const auto end = [&](Phase phase) {
    auto state = RoomSession(room, room.spawn).state();
    findScene<DelusionScene>(state.scenes)->delusion.phase = phase;
    room.updateGeometry(state);
    RoomSession player(room, place + glm::vec2(-40, 0), std::move(state));
    walk(player, {1, 0}, 30);
    return player.position().x;
  };
  EXPECT_GT(end(Phase::Silence), place.x - 10) << "Nobody runs into an invisible man";
  EXPECT_LT(end(Phase::Vanished), place.x - 16);
}


// Plays the three floors in this order, then the results and the store.
class ClubMissionTest : public GameTest, public testing::WithParamInterface<std::array<RoomId, 2>> {};

TEST_P(ClubMissionTest, EndsWhenAllThreeFloorsAreClear) {
  const GameProgress before{.totalScore = 100'000, .masks = 0b111111111};
  GameRun run(rooms / "rmHouse3Downstairs.room", before);
  EXPECT_EQ(run.music(), Music::Perturbator);
  MissionBot bot(run);
  const auto take = [&](RoomId next) {
    const auto stairs = *std::ranges::find(run.room().stairs, next, [](const auto& stairway) { return roomIdOf(stairway.destination); });
    bot.go(stairs.arrival);
    bot.leave(stairs.direction, next);
  };
  const auto arrows = [&] { return std::pair(roomDraws(run.player(), "sprGoArrow_").size(), roomDraws(run.player(), "sprArrowGray_").size()); };
  const auto clear = [&] {
    const auto kills = static_cast<i32>(run.room().enemies.size());
    std::set<std::string_view> banners;
    bot.clearFloor();
    // The last shots of the dead still fly through the room, and the floor is clear after they have hit a wall.
    for (i32 tick = 0; tick < 60; ++tick) {
      run.step({});
      banners.insert(run.player().hud().bannerText());
    }
    const bool last = run.player().missionDone();
    EXPECT_TRUE(banners.contains(last ? texts().hud->chapter_clear : texts().hud->stage_clear)) << roomName(run.room().id);
    EXPECT_FALSE(banners.contains(last ? texts().hud->stage_clear : texts().hud->chapter_clear)) << roomName(run.room().id);
    return kills;
  };
  bot.go({304, 60});
  bot.carry({.weapon = WeaponKind::Rifle, .ammo = 1'000'000});
  auto kills = clear();
  EXPECT_EQ(arrows(), std::pair(usize{2}, usize{0}));
  const auto [first, second] = GetParam();
  for (const auto floor : {first, second}) {
    SCOPED_TRACE(roomName(floor));
    EXPECT_FALSE(run.player().missionDone());
    EXPECT_FALSE(run.player().carReady());
    take(floor);
    kills += clear();
    EXPECT_EQ(run.player().missionDone(), floor == second);
    EXPECT_EQ(arrows(), std::pair(usize{1}, usize{0})) << "There is one way";
    take(RoomId::ClubEntrance);
    EXPECT_EQ(run.player().remainingEnemies(), 0u);
    if (floor == first) EXPECT_EQ(arrows(), std::pair(usize{1}, usize{1})) << "Only one floor is left";
    EXPECT_TRUE(run.player().hud().bannerText().empty());
  }
  EXPECT_TRUE(run.player().missionDone());
  EXPECT_TRUE(run.player().carReady());
  EXPECT_EQ(run.music(), Music::Static);
  EXPECT_EQ(arrows(), std::pair(usize{0}, usize{2}));
  bot.go({304, 60});
  bot.finish({0, -1}, Chapter::PushIt, kills, RoomId::ThirdStore);
  EXPECT_EQ(kills, 28);
}

INSTANTIATE_TEST_SUITE_P(BothOrders, ClubMissionTest, testing::Values(std::array{RoomId::ClubBasement, RoomId::ClubUpstairs},
                                                                      std::array{RoomId::ClubUpstairs, RoomId::ClubBasement}),
                         [](const auto& order) { return std::string(order.param.front() == RoomId::ClubBasement ? "BasementFirst" : "UpstairsFirst"); });

TEST_F(GameTest, ClubGivesTheMaskOfRufusAndHidesALetter) {
  EXPECT_EQ(chapterInfo(Chapter::PushIt).mask, rufusMask);
  GameRun run(rooms / "rmHouse3Basement.room");
  ASSERT_TRUE(run.room().token);
  const auto place = run.room().token->frames.front().position;
  auto state = run.player().state();
  for (auto& enemy : state.enemies) enemy.active = false;
  state.weapons.clear();
  run.setTrial(RoomSession(run.room(), {440, 80}, std::move(state)));
  MissionBot bot(run);
  walkTo(run, {1, 0}, place.x);
  walkTo(run, {0, -1}, place.y + 4);
  run.step({.secondaryPressed = true, .secondaryHeld = true});
  run.step({.secondaryReleased = true});
  EXPECT_TRUE(run.player().state().letterTaken);
}

}
}
