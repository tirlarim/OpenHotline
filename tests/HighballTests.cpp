#include "MissionBot.hpp"
#include "scene/Angles.hpp"
#include "scene/ChapterScreen.hpp"
#include "scene/Mask.hpp"
#include "scene/Ritual.hpp"

namespace oh::test {
namespace {

class HighballTest : public GameTest {
protected:
  std::filesystem::path alley() const { return rooms / "rmHighballer.room"; }

  // Puts the player somewhere with a rifle. The last enemy stands in front of it.
  static void shootLast(GameRun& run, glm::vec2 place) {
    auto state = run.player().state();
    for (auto& enemy : state.enemies) enemy.active = false;
    state.enemies.front() = spawnEnemy({EnemyKind::Stationary, place + glm::vec2(0, -40), 90}, state.random);
    run.setTrial(RoomSession(run.room(), place, std::move(state), {.weapon = WeaponKind::Rifle, .ammo = 24}, 90));
    run.setInvulnerable(true);
    for (i32 tick = 0; tick < 100 && run.player().remainingEnemies() > 0; ++tick) run.step({.look = glm::vec2(0, -40), .attackHeld = true, .attackPressed = tick == 0});
    for (i32 tick = 0; tick < 100 && !run.player().missionDone(); ++tick) run.step({});
    ASSERT_TRUE(run.player().missionDone());
  }

  static RitualPhase phase(const GameRun& run) { return findScene<RitualScene>(run.player().state().scenes)->ritual.phase; }

  static void click(GameRun& run, RitualPhase last) {
    for (i32 tick = 0; tick < 2'000 && phase(run) != last; ++tick) run.step({.attackPressed = tick % 15 == 0});
    ASSERT_EQ(phase(run), last);
    // The picture of the last one leaves the view.
    for (i32 tick = 0; tick < 30 && last == RitualPhase::Over; ++tick) run.step({});
  }

  static std::string body(const RoomSession& player) {
    std::vector<SpriteDraw> draws;
    player.appendHudDraws(draws, {480, 270}, std::nullopt);
    for (const auto& draw : draws) {
      const auto name = draw.texture.filename().string();
      if (name.contains("Face_")) return name.substr(0, name.find('_'));
    }
    return {};
  }
};

TEST_F(HighballTest, ChapterPlaysFromItsTitleToTheMenu) {
  GameRun run(rooms / "rmTrainstationEntrance.room");
  run.startWithMaskMenu();
  run.startChapter(Chapter::Highball);
  ASSERT_TRUE(run.chapterTitle());
  EXPECT_EQ(run.music(), Music::Perturbator);
  for (i32 tick = 0; tick < 1'000 && run.chapterTitle(); ++tick) run.step({});
  ASSERT_EQ(run.room().id, RoomId::BowlingAlley);
  ASSERT_TRUE(run.player().choosingMask());
  for (i32 tick = 0; tick < 200 && run.player().choosingMask(); ++tick) run.step({.attackPressed = tick % 20 == 0});
  ASSERT_FALSE(run.player().choosingMask());
  EXPECT_EQ(run.player().remainingEnemies(), 18u);
  EXPECT_FALSE(run.player().carReady());

  MissionBot bot(run);
  bot.carry({.weapon = WeaponKind::Bat});
  bot.clearFloor();
  // The bot used trials, and only a real run counts.
  bot.waitForTheEnd();
  EXPECT_EQ(run.music(), Music::Static);
  EXPECT_EQ(run.player().hud().bannerText(), texts().hud->chapter_clear);
  EXPECT_FALSE(run.player().carReady()) << "Two men have something to say first";
  click(run, RitualPhase::Over);
  EXPECT_TRUE(run.player().carReady());
  EXPECT_NE(run.player().hud().bannerText(), texts().hud->chapter_clear);

  bot.go({682, 8});
  for (i32 tick = 0; tick < 900 && !run.finished(); ++tick) {
    run.step({.movement = {0, -1}});
    EXPECT_FALSE(run.results());
  }
  EXPECT_TRUE(run.finished()) << "The title screen follows, not the next chapter";
  EXPECT_FALSE(run.chapterTitle());
}

TEST_F(HighballTest, RealRunRemembersTheChapter) {
  // One punch of Tony kills. Without a weapon the bot changes nothing by itself, so this run counts.
  GameProgress progress;
  progress.masks.set(static_cast<usize>(tonyMask));
  progress.mask = tonyMask;
  GameRun run(alley(), progress);
  MissionBot bot(run);
  bot.clearFloor();
  bot.waitForTheEnd();
  click(run, RitualPhase::Over);
  bot.go({682, 8});
  for (i32 tick = 0; tick < 900 && !run.finished(); ++tick) run.step({.movement = {0, -1}});
  EXPECT_TRUE(run.finished());
  EXPECT_TRUE(run.progress().record(Chapter::Highball).cleared);
  EXPECT_FALSE(run.progress().record(Chapter::Resolution).cleared);
}

TEST_F(HighballTest, ChapterOpensWithShowdown) {
  GameProgress progress;
  EXPECT_FALSE(progress.unlocked(static_cast<usize>(Chapter::Highball)));
  progress.record(Chapter::Vengeance).cleared = true;
  EXPECT_TRUE(progress.unlocked(static_cast<usize>(Chapter::Showdown)));
  EXPECT_FALSE(progress.unlocked(static_cast<usize>(Chapter::Safehouse)));
  EXPECT_TRUE(progress.unlocked(static_cast<usize>(Chapter::Highball)));
  for (const auto* language : {"en", "ru"}) {
    loadTexts(rooms.parent_path(), language);
    const auto& words = chapterText(Chapter::Highball);
    EXPECT_EQ(words.number, "BONUS CHAPTER");
    EXPECT_EQ(words.title, "HIGHBALL");
    EXPECT_TRUE(words.street.empty());
    EXPECT_TRUE(words.date.empty());
  }
}

TEST_F(HighballTest, TwoMenSpeakAfterTheBanner) {
  GameRun run(alley());
  constexpr glm::vec2 place{404, 110};
  shootLast(run, place);
  const auto ammo = run.player().inventory().ammo;
  ASSERT_GT(ammo, 5);
  EXPECT_EQ(phase(run), RitualPhase::Waiting);
  for (i32 tick = 0; tick < 60; ++tick) run.step({.movement = {1, 0}});
  EXPECT_EQ(phase(run), RitualPhase::Waiting);
  EXPECT_GT(run.player().position().x, place.x + 60) << "The player walks on below the banner";

  for (i32 tick = 0; tick < 100 && phase(run) == RitualPhase::Waiting; ++tick) run.step({});
  ASSERT_EQ(phase(run), RitualPhase::Chant);
  EXPECT_TRUE(run.player().talking());
  const auto walked = run.player().position();
  for (i32 tick = 0; tick < 120; ++tick) run.step({.movement = {1, 0}, .attackHeld = true});
  EXPECT_EQ(run.player().position(), walked);
  EXPECT_EQ(run.player().inventory().ammo, ammo);
  EXPECT_EQ(body(run.player()), "sprBrandonFace");
  // The girl is in the free part of the view, beside the panel.
  const auto offset = viewOffset(run.player(), findArt<RitualArt>(run.room().scenes)->victim);
  EXPECT_NEAR(offset.x, -88, 30);
  EXPECT_NEAR(offset.y, 0, 30);

  // They pause for a moment, and the view stays there.
  run.step({.attackPressed = true});
  EXPECT_FALSE(run.player().talking());
  for (i32 tick = 0; tick < 19; ++tick) {
    run.step({.movement = {1, 0}, .attackPressed = true});
    EXPECT_FALSE(run.player().talking());
  }
  EXPECT_EQ(run.player().position(), walked);
  EXPECT_LT(glm::distance(viewOffset(run.player(), findArt<RitualArt>(run.room().scenes)->victim), offset), 10);
  EXPECT_NE(run.player().hud().prompt(), texts().hud->go_to_car) << "The bars would cut the sign in half";
  run.step({});
  EXPECT_TRUE(run.player().talking());
  EXPECT_EQ(phase(run), RitualPhase::Question);
  for (i32 tick = 0; tick < 30; ++tick) run.step({});
  EXPECT_EQ(body(run.player()), "sprWileyFace");
  click(run, RitualPhase::Scolding);
  for (i32 tick = 0; tick < 30; ++tick) run.step({});
  EXPECT_EQ(body(run.player()), "sprBrandonFace");

  // The click that ends their words is no shot.
  for (i32 tick = 0; tick < 100 && phase(run) != RitualPhase::Over; ++tick) run.step({.attackHeld = true, .attackPressed = true});
  ASSERT_EQ(phase(run), RitualPhase::Over);
  run.step({.attackHeld = true});
  EXPECT_EQ(run.player().inventory().weapon, WeaponKind::Rifle);
  EXPECT_EQ(run.player().inventory().ammo, ammo);
  for (i32 tick = 0; tick < 40; ++tick) run.step({.movement = {1, 0}, .attackHeld = true});
  EXPECT_LT(run.player().inventory().ammo, ammo);
  EXPECT_GT(run.player().position().x, walked.x + 60);
  for (i32 tick = 0; tick < 400; ++tick) run.step({});
  EXPECT_EQ(phase(run), RitualPhase::Over) << "They speak only once";
  EXPECT_FALSE(run.player().talking());
  EXPECT_EQ(run.player().hud().prompt(), texts().hud->go_to_car);
}

// He must not drive away with the last face still in the view.
TEST_F(HighballTest, PlayerAtTheCarHearsThemToTheEnd) {
  GameRun run(alley());
  shootLast(run, {682, 40});
  for (i32 tick = 0; tick < 600 && run.player().car().phase == CarPhase::Parked; ++tick) run.step({.movement = {0, -1}, .attackPressed = tick % 15 == 0});
  EXPECT_NE(run.player().car().phase, CarPhase::Parked);
  EXPECT_EQ(phase(run), RitualPhase::Over);
  EXPECT_FALSE(run.player().conversation());
}

TEST_F(HighballTest, TheyWaitForAHostage) {
  GameRun run(alley());
  auto state = run.player().state();
  for (auto& enemy : state.enemies) enemy.active = false;
  state.enemies.front() = spawnEnemy({EnemyKind::Stationary, {404, 110}, 0}, state.random);
  state.enemies.front().knockedOut = true;
  state.enemies.front().recovery = 600;
  run.setTrial(RoomSession(run.room(), {404, 110}, std::move(state), {.weapon = WeaponKind::Uzi, .ammo = 5}));
  run.step({.executePressed = true});
  ASSERT_TRUE(run.player().shielded());
  for (i32 tick = 0; tick < 300; ++tick) run.step({});
  EXPECT_TRUE(run.player().shielded());
  EXPECT_EQ(phase(run), RitualPhase::Waiting);
  // The player lets go of him.
  run.step({.secondaryPressed = true, .secondaryHeld = true});
  run.step({.secondaryReleased = true});
  for (i32 tick = 0; tick < 400 && phase(run) == RitualPhase::Waiting; ++tick) {
    EXPECT_FALSE(run.player().carReady());
    run.step({});
  }
  EXPECT_EQ(phase(run), RitualPhase::Chant);
  click(run, RitualPhase::Over);
  EXPECT_TRUE(run.player().carReady());
}

TEST_F(HighballTest, DeadPlayerStartsAgainWithEverybodyAlive) {
  GameRun run(alley());
  const auto everybody = run.player().remainingEnemies();
  for (i32 tick = 0; tick < 20'000 && !run.player().dead(); ++tick) run.step({.movement = tick < 60 ? glm::vec2(-1, 0) : glm::vec2(0, 1)});
  // Somebody near the door sees him.
  ASSERT_TRUE(run.player().dead());
  run.retry();
  EXPECT_FALSE(run.player().dead());
  EXPECT_EQ(run.player().remainingEnemies(), everybody);
  EXPECT_EQ(phase(run), RitualPhase::Waiting);
}

// The box around a turned table closed the ways between the tables, and what fell there was lost.
TEST_F(HighballTest, PlayerWalksBetweenTheTables) {
  const auto room = loadRoom(alley());
  for (const auto [from, direction] : {std::pair(glm::vec2(94, 232), glm::vec2(0, -1)), {glm::vec2(40, 166), glm::vec2(1, 0)}, {glm::vec2(124, 232), glm::vec2(0, 1)}}) {
    auto player = movementSession(room, from);
    const bool blocked = from.x == 124;
    for (i32 tick = 0; tick < 60; ++tick) player.step({.movement = direction});
    const auto way = glm::dot(player.position() - from, direction);
    if (blocked) EXPECT_LT(way, 30) << "The table itself is solid";
    else EXPECT_GT(way, 70) << from.x << ' ' << from.y;
  }
}

// The arcade cabinets stand at 45 degrees. The box around one of them has empty corners, where the player stands now.
TEST_F(HighballTest, ArcadeCabinetsCollideWithTheirTurnedShape) {
  const auto room = loadRoom(alley());
  const auto all = [](usize) { return true; };
  const auto blocked = [&](glm::vec2 place) {
    const auto& mask = room.playerMask;
    return room.collisions.overlapsAny(CollisionBox{place.x + mask.left, place.y + mask.top, place.x + mask.right, place.y + mask.bottom}, all);
  };
  i32 cabinets = 0;
  for (const auto& [bounds, shape] : room.turnedObstacles) {
    if (bounds.left > 200 || bounds.top < 380) continue;
    ++cabinets;
    EXPECT_TRUE(blocked(shape.center)) << shape.center.x << ' ' << shape.center.y;
    i32 corners = 0;
    for (f32 y = bounds.top; y < bounds.bottom; ++y) {
      for (f32 x = bounds.left; x < bounds.right; ++x) corners += overlaps(room, {x, y}) && !blocked({x, y}) ? 1 : 0;
    }
    EXPECT_GT(corners, 0) << "The box around the cabinet at " << shape.center.x << ' ' << shape.center.y << " was solid";
  }
  EXPECT_EQ(cabinets, 8);
}

TEST_F(HighballTest, PlayerReachesEverybodyButNotTheRitual) {
  const auto room = loadRoom(alley());
  const auto region = room.navigation.region(room.spawn);
  for (const auto& enemy : room.enemies) {
    const bool near = std::ranges::any_of(std::array{glm::vec2(0), glm::vec2(20, 0), glm::vec2(-20, 0), glm::vec2(0, 20), glm::vec2(0, -20)},
                                          [&](glm::vec2 side) { return room.navigation.inRegion(region, enemy.position + side); });
    EXPECT_TRUE(near) << enemy.position.x << ' ' << enemy.position.y;
  }
  EXPECT_FALSE(room.navigation.inRegion(region, {404, 300}));
  EXPECT_FALSE(room.navigation.inRegion(region, {276, 300})) << "The bar has no way in";
  const auto door = doorAt(room, {293, 320});
  EXPECT_TRUE(room.doors[door].solid);
}

TEST_F(HighballTest, ManAtTheBarHasNoGun) {
  const auto room = loadRoom(alley());
  for (u32 seed = 1; seed < 12; ++seed) {
    auto state = RoomSession(room, room.spawn, std::nullopt, {}, 0, {}, seed).state();
    for (auto& enemy : state.enemies) enemy.active = enemy.kind == EnemyKind::Drinking;
    const auto index = static_cast<usize>(std::ranges::find(state.enemies, true, &EnemyState::active) - state.enemies.begin());
    RoomSession player(room, {348, 130}, std::move(state));
    player.setInvulnerable(true);
    for (i32 tick = 0; tick < 80; ++tick) player.step({});
    const auto& enemy = player.state().enemies[index];
    EXPECT_EQ(enemy.kind, EnemyKind::Stationary);
    EXPECT_FALSE(isGun(enemy.weapon));
  }
}

TEST_F(HighballTest, ThingsOfTheAlleyMoveAndLieWhereTheyShould) {
  const auto room = loadRoom(alley());
  const auto decoration = [&](std::string_view sprite) {
    const auto found = std::ranges::find_if(room.decorations, [&](const Decoration& item) { return item.frames.front().texture.filename().string().starts_with(sprite); });
    EXPECT_NE(found, room.decorations.end()) << sprite;
    return *found;
  };
  EXPECT_EQ(decoration("sprVenusCandle_").frames.size(), 6u);
  EXPECT_EQ(decoration("sprKaraokeMachine_").frames.size(), 2u);
  EXPECT_TRUE(decoration("sprBrandonBoyer_").smokes);
  auto player = movementSession(room, room.spawn);
  for (i32 tick = 0; tick < 1'150; ++tick) player.step({});
  const auto smoke = [&] { return std::ranges::count(player.state().effects.particles, EffectSprite::Smoke, &Effect::sprite); };
  EXPECT_EQ(smoke(), 0);
  for (i32 tick = 0; tick < 60; ++tick) player.step({});
  EXPECT_EQ(smoke(), 1) << "One of the two men breathes out";
  const auto chalk = std::ranges::find_if(room.scenery.draws, [](const SpriteDraw& draw) { return draw.texture.filename().string().starts_with("sprVenusPatrolChalk_"); });
  ASSERT_NE(chalk, room.scenery.draws.end());
  EXPECT_GT(chalk->depth, room.enemyAssets.art(EnemySprite::BackBlunt).frames.front().depth) << "The dead lie on the drawing";
}

}
}
