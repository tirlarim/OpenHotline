#include "MissionBot.hpp"

#include "gmx/SceneLoader.hpp"
#include "scene/ChapterScreen.hpp"
#include "scene/EnemyRules.hpp"

namespace oh::test {
namespace {

class ExpoTest : public MetroTest {
protected:
  std::filesystem::path fair() const { return rooms / "rmEurogamer.room"; }

  // The player stands here, and nobody else is left.
  static void place(WalkRun& run, glm::vec2 position) {
    auto state = run.player().state();
    for (auto& enemy : state.enemies) enemy.active = false;
    state.weapons.clear();
    run.setTrial(WalkSession(run.room(), position, std::move(state)));
  }

  static void take(WalkRun& run, glm::vec2 look) {
    run.step({.look = look, .secondaryPressed = true, .secondaryHeld = true});
    run.step({.look = look, .secondaryReleased = true});
  }
};

TEST_F(ExpoTest, ChapterPlaysFromItsTitleToTheTitleScreen) {
  WalkRun run(rooms / "rmTrainstationEntrance.room");
  run.startWithMaskMenu();
  EXPECT_TRUE(run.progress().unlocked(static_cast<usize>(Chapter::Exposed))) << "It is open from the beginning";
  run.startChapter(Chapter::Exposed);
  ASSERT_TRUE(run.chapterTitle());
  EXPECT_EQ(run.music(), Music::ToTheTop);
  for (i32 tick = 0; tick < 2'000 && run.chapterTitle(); ++tick) run.step({});
  ASSERT_EQ(run.room().id, RoomId::GameExpo);
  ASSERT_TRUE(run.player().choosingMask());
  for (i32 tick = 0; tick < 200 && run.player().choosingMask(); ++tick) run.step({.attackPressed = tick % 30 == 29});
  for (i32 tick = 0; tick < 120; ++tick) run.step({});
  EXPECT_TRUE(run.player().masked());
  EXPECT_EQ(run.music(), Music::ToTheTop);
  EXPECT_EQ(run.player().remainingEnemies(), 17u);

  // The session with a given weapon would be a trial, which does not touch the progress.
  MissionBot bot(run);
  bot.clearFloor();
  bool complete = std::ranges::contains(run.sounds(), Sound::MissionClear);
  for (i32 tick = 0; tick < 60; ++tick) {
    run.step({});
    complete = complete || std::ranges::contains(run.sounds(), Sound::MissionClear);
  }
  EXPECT_TRUE(complete);
  ASSERT_TRUE(run.player().missionDone());
  EXPECT_EQ(run.player().hud().bannerText(), texts().hud->chapter_clear);
  EXPECT_EQ(run.music(), Music::Static);
  EXPECT_TRUE(run.player().carReady());

  bot.go({18, 296});
  for (i32 tick = 0; tick < 900 && !run.finished(); ++tick) {
    run.step({.movement = {0, -1}});
    ASSERT_FALSE(run.results()) << "Nobody counts the points here";
  }
  EXPECT_TRUE(run.finished());
  EXPECT_TRUE(run.progress().record(Chapter::Exposed).cleared);
}

TEST_F(ExpoTest, ThreeDeadMenHaveTheirMasks) {
  WalkRun run(fair());
  ASSERT_EQ(run.room().hiddenMasks.size(), 3u);
  // The first two lie on the floor. Earl sits against a machine and is solid.
  for (const auto& [mask, sprite, from, look] :
       {std::tuple{jakeMask, "sprCobraDead_1", glm::vec2(840, 290), glm::vec2(0, 24)}, std::tuple{carlMask, "sprLocustDead_1", glm::vec2(280, 352), glm::vec2(0, 24)},
        std::tuple{earlMask, "sprWalrusDead_1", glm::vec2(603, 262), glm::vec2(-24, 0)}}) {
    SCOPED_TRACE(sprite);
    place(run, from);
    EXPECT_GT(roomDraws(run.player(), sprite).size(), 1u) << "It floats over its shadow near the player";
    take(run, look);
    EXPECT_TRUE(run.player().state().masksTaken.test(static_cast<usize>(mask)));
    EXPECT_TRUE(roomDraws(run.player(), sprite).empty());
  }
  EXPECT_EQ(run.player().state().masksTaken.count(), 4u) << "Richard is in the profile from the beginning";
}

TEST_F(ExpoTest, FoundMasksStayInTheProfile) {
  WalkRun run(fair());
  MissionBot bot(run);
  EXPECT_FALSE(run.progress().masks.test(carlMask));
  bot.go({280, 352});
  take(run, {0, 24});
  EXPECT_TRUE(run.progress().masks.test(carlMask));
  EXPECT_FALSE(run.progress().masks.test(jakeMask));
  EXPECT_EQ(run.player().hud().bannerText(), "\"Carl\"");
  run.retry();
  EXPECT_TRUE(roomDraws(run.player(), "sprLocustDead_1").empty()) << "A retry does not bring it back";
  EXPECT_EQ(roomDraws(run.player(), "sprLocustDead_0").size(), 1u) << "The body stays there";
  EXPECT_EQ(roomDraws(run.player(), "sprCobraDead_1").size(), 1u);

  WalkRun again(fair(), run.progress());
  EXPECT_TRUE(roomDraws(again.player(), "sprLocustDead_1").empty());
}

TEST_F(ExpoTest, PeopleSeeAndShootOverTheFencesButNotThroughTheStands) {
  const auto room = loadWalkRoom(fair());
  const auto state = WalkSession(room, room.spawn).state();
  EXPECT_TRUE(combatLineClear(room, state, {560, 330}, {560, 290})) << "Over the fence of the checkered stand";
  EXPECT_TRUE(combatLineClear(room, state, {940, 560}, {980, 560}));
  EXPECT_FALSE(combatLineClear(room, state, {32, 350}, {100, 350})) << "A stand with screens is in between";
  EXPECT_FALSE(combatLineClear(room, state, {400, 400}, {400, 480})) << "A pillar";

  auto player = movementSession(room, {560, 330});
  walk(player, {0, -1}, 60);
  EXPECT_GT(player.position().y, 304) << "Nobody climbs over it";
  walk(player, {1, 0}, 24);
  walk(player, {0, -1}, 60);
  EXPECT_LT(player.position().y, 290) << "The yellow line is the way in";
}

// The car stands partly outside, so the player can step over the left edge of the hall.
TEST_F(ExpoTest, NobodyIsSafeBesideTheHall) {
  constexpr glm::vec2 outside{-21, 430};
  const auto fight = [&](const auto& chosen) {
    WalkRun run(fair());
    auto state = run.player().state();
    for (auto& enemy : state.enemies) enemy.active = false;
    const auto man = std::ranges::find_if(state.enemies, chosen);
    man->active = true;
    man->position = {40, 430};
    man->direction = 180;
    run.setTrial(WalkSession(run.room(), outside, std::move(state)));
    for (i32 tick = 0; tick < 300 && !run.player().dead(); ++tick) run.step({});
    return run.player().dead();
  };
  EXPECT_TRUE(fight([](const EnemyState& enemy) { return enemy.weapon == WeaponKind::Rifle; })) << "Bullets fly there";
  EXPECT_TRUE(fight([](const EnemyState& enemy) { return enemy.weapon != WeaponKind::Rifle; })) << "The others follow him";
}

// The picture of the scenery ends at the edge of the room.
TEST_F(ExpoTest, PillarAndFencesOnTheEdgeAreWhole) {
  const auto room = loadWalkRoom(fair());
  const auto cut = [](const SpriteDraw& draw) {
    const auto name = draw.texture.string();
    return (name.starts_with("sprEuroPillar") && draw.position.y > 620) || (name.starts_with("sprEuroFenceH") && draw.position.y < 2);
  };
  EXPECT_TRUE(std::ranges::none_of(room.scenery.draws, cut));
  const auto session = movementSession(room, room.spawn);
  // The pillar has a shadow. The shadows of the nine fences lie inside the room.
  EXPECT_EQ(std::ranges::count_if(roomDraws(session, "sprEuroPillar"), cut), 2);
  EXPECT_EQ(std::ranges::count_if(roomDraws(session, "sprEuroFenceH"), cut), 9);
}

// A room with a hundred fences, and nobody is behind them for ever.
TEST_F(ExpoTest, EverybodyAndEveryWeaponCanBeReached) {
  const auto room = loadWalkRoom(fair());
  const auto region = room.navigation.region(room.spawn);
  for (const auto& enemy : room.enemies) EXPECT_TRUE(room.navigation.inRegion(region, enemy.position)) << enemy.position.x << ", " << enemy.position.y;
  for (const auto& weapon : room.randomWeapons) EXPECT_TRUE(room.navigation.inRegion(region, weapon.position)) << weapon.position.x << ", " << weapon.position.y;
  EXPECT_EQ(room.enemies.size(), 17u);
  EXPECT_EQ(room.randomWeapons.size(), 5u);
}

TEST_F(ExpoTest, ScreensOfTheStandsFlicker) {
  const auto room = loadWalkRoom(fair());
  const auto screens = std::ranges::count_if(room.decorations, [](const Decoration& thing) {
    return thing.frames.front().texture.string().starts_with("sprEuroPod") && thing.frameSpeed == 1 && thing.frames.size() == 2 && thing.shadow;
  });
  EXPECT_EQ(screens, 41);
  // The bins and the parts of the fence do not all look the same.
  std::set<std::string> looks;
  for (const auto& draw : room.scenery.draws) {
    const auto name = draw.texture.string();
    if (name.starts_with("sprEuroFence") || name.starts_with("sprEuroTrash") || name.starts_with("sprEuroIce")) looks.insert(name);
  }
  EXPECT_EQ(looks.size(), 3u + 3u + 2u + 2u);
}

TEST_F(ExpoTest, ListOfChaptersStartsABonusChapterAtOnce) {
  ChapterScreen screen({});
  screen.step({});
  EXPECT_FALSE(screen.step({.direction = {-1, 0}}));
  ASSERT_EQ(screen.chapter(), static_cast<usize>(Chapter::Exposed));
  EXPECT_FALSE(screen.locked());
  screen.step({});
  EXPECT_EQ(screen.step({.confirm = true}), ChapterScreen::Choice::Play);
  EXPECT_FALSE(screen.details());
}

}
}
