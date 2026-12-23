#include "MissionBot.hpp"
#include "scene/Angles.hpp"
#include "scene/Janitors.hpp"

namespace oh::test {
namespace {

// The end of the biker.
class ResolutionTest : public GameTest {
protected:
  // Nobody needs a map here. The player walks straight from place to place.
  static void follow(GameRun& run, std::initializer_list<glm::vec2> places) {
    for (const auto place : places) {
      for (i32 tick = 0; tick < 400 && glm::distance(run.player().position(), place) > 4; ++tick) run.step({.movement = (place - run.player().position()) * 0.25F});
      EXPECT_LE(glm::distance(run.player().position(), place), 4) << place.x << " " << place.y << " from " << run.player().position().x << " " << run.player().position().y;
    }
  }

  static bool hears(const GameRun& run, Sound sound) { return std::ranges::contains(run.sounds(), sound); }

  // Clicks through whatever is said, with the first question of each round.
  static usize listen(GameRun& run) {
    usize clicks = 0;
    for (i32 tick = 0; tick < 6'000 && run.player().talking(); ++tick) {
      const bool press = tick % 12 == 0;
      clicks += press;
      run.step({.executePressed = press});
    }
    EXPECT_FALSE(run.player().talking());
    return clicks;
  }

  // Into the house of the janitors, until the one in the hall has run away.
  static void enter(GameRun& run) {
    follow(run, {{464, 66}});
    for (i32 tick = 0; tick < 60 && !run.player().talking(); ++tick) run.step({.movement = {0, 1}});
    ASSERT_TRUE(run.player().talking());
    listen(run);
    for (i32 tick = 0; tick < 200 && findScene<CleanerScene>(run.player().state().scenes)->man.phase != CleanerState::Phase::Gone; ++tick) run.step({});
    ASSERT_EQ(findScene<CleanerScene>(run.player().state().scenes)->man.phase, CleanerState::Phase::Gone);
  }

  static void useComputer(GameRun& run) {
    follow(run, {{464, 288}, {370, 288}, {324, 304}});
    run.step({.attackPressed = true});
    ASSERT_TRUE(findScene<CleanerScene>(run.player().state().scenes)->terminal.steps);
    for (i32 tick = 0; tick < 200 && !run.player().talking(); ++tick) run.step({});
    ASSERT_TRUE(run.player().talking());
    listen(run);
    for (i32 tick = 0; tick < 5; ++tick) run.step({});
  }

  static void climbDown(GameRun& run) {
    if (run.player().position().x > 420) follow(run, {{464, 288}});
    follow(run, {{370, 288}, {222, 296}, {222, 350}, {290, 366}, {290, 402}});
    for (i32 tick = 0; tick < 300 && run.room().id != RoomId::Hideout; ++tick) run.step({.movement = {-1, 0}});
    ASSERT_EQ(run.room().id, RoomId::Hideout);
  }

  static void meetJanitors(GameRun& run) {
    follow(run, {{610, 216}, {390, 216}, {346, 200}});
    for (i32 tick = 0; tick < 100 && !run.player().talking(); ++tick) run.step({.movement = {0, -1}});
    ASSERT_TRUE(run.player().interrogation());
  }

  static void climbUp(GameRun& run) {
    follow(run, {{346, 206}, {390, 216}, {600, 216}, {600, 244}});
    for (i32 tick = 0; tick < 300 && run.room().id != RoomId::JanitorsHouse; ++tick) run.step({.movement = {1, 0}});
    ASSERT_EQ(run.room().id, RoomId::JanitorsHouse);
  }

  static void rideAway(GameRun& run) {
    follow(run, {{290, 366}, {222, 350}, {222, 296}, {370, 288}, {464, 288}, {464, 60}});
    for (i32 tick = 0; tick < 400 && !run.lastRide(); ++tick) run.step({.movement = {0, -1}});
    ASSERT_TRUE(run.lastRide());
  }

  // In the sewer, right in front of the two.
  static RoomSession inSewer(const GameRun& run, glm::vec2 place, f32 facing = 90) {
    return RoomSession(run.room(), place, run.player().state(), run.player().inventory(), facing);
  }

  std::filesystem::path house() const { return rooms / "rmJanitors.room"; }
  std::filesystem::path sewer() const { return rooms / "rmHideout.room"; }
};

TEST_F(ResolutionTest, PlaysFromTheFlatToTheEnd) {
  GameRun run(rooms / "rmMCSequence4.room");
  run.startWithMaskMenu();
  EXPECT_FALSE(run.player().choosingMask());
  EXPECT_TRUE(run.player().dateFade());
  for (i32 tick = 0; tick < 300; ++tick) run.step({});
  follow(run, {{148, 124}, {240, 124}, {352, 124}, {372, 149}});
  run.step({.look = glm::vec2(0, 60)});
  run.step({.look = glm::vec2(0, 60), .attackPressed = true});
  ASSERT_TRUE(run.player().talking());
  EXPECT_TRUE(hears(run, Sound::Phone));
  listen(run);
  EXPECT_TRUE(run.player().inventory().order);
  MissionBot bot(run);
  follow(run, {{352, 124}, {272, 124}, {272, 362}, {452, 362}, {452, 316}, run.room().stairs.front().arrival});
  bot.leave(run.room().stairs.front().direction, RoomId::ThirdBikerHomeHall);
  follow(run, {{272, 316}, {272, 440}});
  for (i32 tick = 0; tick < 60; ++tick) run.step({.movement = {0, tick < 20 ? 1 : 0}});
  EXPECT_FALSE(run.chapterTitle()) << "He puts on his helmet first";
  for (i32 tick = 0; tick < 400 && !run.chapterTitle(); ++tick) run.step({.movement = {0, 1}});
  ASSERT_TRUE(run.chapterTitle());
  EXPECT_EQ(run.chapterTitle()->chapter(), Chapter::Resolution);
  EXPECT_EQ(run.music(), Music::InnerAnimal);
  for (i32 tick = 0; tick < 1'000 && run.chapterTitle(); ++tick) run.step({});
  ASSERT_EQ(run.room().id, RoomId::JanitorsHouse);
  EXPECT_FALSE(run.player().hud().title().empty());

  enter(run);
  climbDown(run);
  EXPECT_FALSE(run.player().inventory().files);
  meetJanitors(run);
  EXPECT_TRUE(run.player().interrogation()->asks());
  listen(run);
  EXPECT_TRUE(run.player().missionDone());
  EXPECT_FALSE(run.player().hud().bannerText().empty());
  EXPECT_EQ(run.music(), Music::Static);
  EXPECT_EQ(run.player().musicVolume(), 1);
  climbUp(run);
  EXPECT_TRUE(run.player().missionDone());
  rideAway(run);
  EXPECT_EQ(run.music(), Music::ANewMorning);
  EXPECT_TRUE(run.progress().record(Chapter::Resolution).cleared);
  EXPECT_TRUE(run.progress().masks.test(louieMask));
  EXPECT_FALSE(run.progress().masks.test(nigelMask));
  i32 ride = 0;
  for (; ride < 10'000 && run.lastRide(); ++ride) run.step({});
  EXPECT_GT(ride, 145 * 60);
  ASSERT_TRUE(run.results());
  EXPECT_EQ(run.results()->page(), ResultsPage::Mask);
  EXPECT_EQ(run.progress().totalScore, 0) << "This chapter has no points";
  run.retry();
  EXPECT_TRUE(run.results()) << "The chapter is over, so R repeats nothing";
  for (i32 tick = 0; tick < 1'000 && !run.finished(); ++tick) run.step({.attackPressed = tick % 20 == 0});
  EXPECT_TRUE(run.finished()) << "Only the bonus chapters are left";
}

TEST_F(ResolutionTest, FlatKeepsItsStatueAndItsPlant) {
  for (const auto id : {RoomId::BikerHome, RoomId::SecondBikerHome, RoomId::ThirdBikerHome}) {
    SCOPED_TRACE(roomName(id));
    const auto room = loadRoom(roomPath(rooms, id));
    const auto statues = furnitureDraws(room, "sprMCStatue_");
    ASSERT_EQ(statues.size(), 1u);
    EXPECT_EQ(statues.front().rotation, 90);
    const auto plants = furnitureDraws(room, "sprCyanPlant_");
    ASSERT_EQ(plants.size(), 1u);
    EXPECT_EQ(plants.front().rotation, 270) << "Its straight side belongs to the wall";
  }
}

TEST_F(ResolutionTest, PasswordOpensTheOtherEnd) {
  GameRun run(house(), {.puzzleSolved = true});
  enter(run);
  useComputer(run);
  EXPECT_TRUE(run.player().inventory().files);
  climbDown(run);
  EXPECT_TRUE(run.player().inventory().files);
  meetJanitors(run);
  EXPECT_FALSE(run.player().interrogation()->asks()) << "They tell everything";
  EXPECT_GE(listen(run), 40u) << "Every page waits for a press";
  climbUp(run);
  rideAway(run);
  EXPECT_TRUE(run.progress().masks.test(nigelMask));
  EXPECT_FALSE(run.progress().masks.test(louieMask));
  run.leaveCredits();
  for (i32 tick = 0; tick < 60 && run.lastRide(); ++tick) run.step({});
  EXPECT_TRUE(run.results());
}

TEST_F(ResolutionTest, JanitorSeesTheBikerAndRunsAway) {
  GameRun run(house());
  follow(run, {{340, 28}, {340, 160}});
  EXPECT_FALSE(run.player().talking()) << "Nobody sees him through the walls";
  follow(run, {{340, 28}, {464, 28}, {464, 66}});
  for (i32 tick = 0; tick < 60 && !run.player().talking(); ++tick) run.step({.movement = {0, 1}});
  ASSERT_TRUE(run.player().talking());
  const auto place = run.player().position();
  for (i32 tick = 0; tick < 90; ++tick) run.step({.movement = {0, 1}});
  EXPECT_EQ(run.player().position(), place);
  EXPECT_NEAR(run.player().camera().center.x, 572, 2) << "The view shows the janitor beside the panel";
  EXPECT_NEAR(run.player().musicVolume(), 0.35F, 0.01F);
  listen(run);
  for (i32 tick = 0; tick < 40; ++tick) run.step({.movement = {0, 1}});
  EXPECT_EQ(run.player().position(), place);
  EXPECT_LT(findScene<CleanerScene>(run.player().state().scenes)->man.position.x, 400);
  for (i32 tick = 0; tick < 60; ++tick) run.step({.movement = {0, 1}});
  EXPECT_GT(run.player().position().y, place.y + 10);
  EXPECT_EQ(run.player().musicVolume(), 1);
}

// In the source the computer answers only once, so the letters came too late for whoever tried it before.
TEST_F(ResolutionTest, ComputerAsksAgainAfterThePuzzle) {
  GameRun run(house());
  enter(run);
  useComputer(run);
  EXPECT_FALSE(run.player().inventory().files);
  run.solvePuzzle();
  EXPECT_TRUE(run.progress().puzzleSolved);
  useComputer(run);
  EXPECT_TRUE(run.player().inventory().files);
  follow(run, {{324, 304}});
  run.step({.attackPressed = true});
  EXPECT_FALSE(findScene<CleanerScene>(run.player().state().scenes)->terminal.steps) << "He knows enough";
}

TEST_F(ResolutionTest, LadderWaitsForTheTalk) {
  GameRun run(sewer());
  for (i32 tick = 0; tick < 60; ++tick) run.step({.movement = {1, 0}});
  EXPECT_FALSE(run.leaving());
  EXPECT_EQ(run.room().id, RoomId::Hideout);
  EXPECT_LT(run.player().musicVolume(), 0.5F);
}

TEST_F(ResolutionTest, MouseAndKeysPickAQuestion) {
  Interrogation talk(false);
  const auto wait = [&](i32 steps) { for (i32 tick = 0; tick < steps; ++tick) talk.step({}); };
  wait(60);
  ASSERT_TRUE(talk.asks());
  EXPECT_EQ(talk.selected(), 0u);
  talk.step({.vertical = 1});
  EXPECT_EQ(talk.selected(), 1u);
  wait(1);
  talk.step({.vertical = -1});
  EXPECT_EQ(talk.selected(), 0u);
  // The lines lie 58 and 40 pixels above the lower edge, also in a higher view.
  talk.step({.pointer = glm::vec2(-100, 100), .view = {480, 300}});
  EXPECT_EQ(talk.selected(), 0u);
  talk.step({.pointer = glm::vec2(-100, 120), .view = {480, 300}});
  EXPECT_EQ(talk.selected(), 1u);
  talk.step({.pointer = glm::vec2(-100, 0), .click = true});
  EXPECT_TRUE(talk.asks()) << "A click beside the lines picks nothing";
  talk.step({.pointer = glm::vec2(-100, 105), .click = true});
  ASSERT_FALSE(talk.asks());
  talk.step({.click = true});
  EXPECT_EQ(talk.page(), 0u) << "The face has not come yet";
  wait(60);
  EXPECT_EQ(talk.face(), Face::Dennis) << "Who are you people?";
}

TEST_F(ResolutionTest, EveryQuestionHasItsAnswer) {
  for (const usize question : {0u, 1u}) {
    Interrogation talk(false);
    std::vector<usize> pages;
    for (i32 tick = 0; tick < 9'000 && !talk.finished(); ++tick) {
      const bool asked = talk.asks();
      const auto page = talk.page();
      talk.step({.vertical = question == 1 && tick % 4 < 2 ? 1.0F : 0.0F, .confirm = tick % 60 == 59});
      if (asked && !talk.asks()) pages.push_back(1);
      else if (!asked && !talk.asks() && talk.page() > page) ++pages.back();
    }
    EXPECT_TRUE(talk.finished());
    EXPECT_EQ(pages, question == 0 ? (std::vector<usize>{3, 3, 3, 3, 4}) : (std::vector<usize>{4, 3, 4, 3, 2}));
  }
}

TEST_F(ResolutionTest, TalkCanBeSkipped) {
  Interrogation talk(true);
  for (i32 tick = 0; tick < 120 && !talk.finished(); ++tick) talk.step({.skip = true});
  EXPECT_TRUE(talk.finished());
}

TEST_F(ResolutionTest, CleaverEndsBothJanitors) {
  GameRun run(sewer());
  run.setTrial(inSewer(run, {340, 200}));
  for (i32 tick = 0; tick < 100 && !run.player().talking(); ++tick) run.step({.movement = {0, -1}});
  listen(run);
  ASSERT_TRUE(run.player().missionDone());
  const auto& scene = findScene<JanitorsScene>(run.player().state().scenes)->talk;
  for (i32 tick = 0; tick < 300 && !scene.body; ++tick) {
    const auto way = scene.men.front().position - run.player().position();
    run.step({.movement = glm::length(way) > 18 ? way : glm::vec2(0), .look = way, .attackHeld = glm::length(way) < 24});
  }
  ASSERT_TRUE(scene.body);
  EXPECT_TRUE(hears(run, Sound::Cut));
  EXPECT_TRUE(scene.men.front().gone);
  for (i32 tick = 0; tick < 300; ++tick) run.step({});
  EXPECT_TRUE(scene.body->bled);
  EXPECT_FALSE(scene.finish) << "The other one only shows his finger";
  EXPECT_GT(scene.fingerFrame, 10);
  for (i32 tick = 0; tick < 300 && !scene.finish; ++tick) run.step({.movement = scene.men.back().position - run.player().position()});
  ASSERT_TRUE(scene.finish);
  run.step({.movement = {0, 1}, .attackHeld = true});
  EXPECT_FALSE(run.player().attacking());
  for (i32 tick = 0; tick < 100; ++tick) run.step({});
  EXPECT_TRUE(scene.finish->over);
  EXPECT_FALSE(overlaps(run.room(), run.player().position()));
  run.step({.attackHeld = true, .attackPressed = true});
  EXPECT_FALSE(run.player().attacking()) << "He has put the cleaver away";
  const auto caps = std::ranges::count(run.player().state().effects.stains, EffectSprite::JanitorCap, &Effect::sprite);
  EXPECT_EQ(caps, 2);
  climbUp(run);
  EXPECT_TRUE(run.player().missionDone());
  EXPECT_EQ(findScene<CleanerScene>(run.player().state().scenes)->man.phase, CleanerState::Phase::Cleans) << "This run has begun in the sewer";
}

TEST_F(ResolutionTest, RetryRepeatsTheTalk) {
  GameRun run(house());
  enter(run);
  climbDown(run);
  meetJanitors(run);
  for (i32 tick = 0; tick < 100; ++tick) run.step({});
  run.retry();
  EXPECT_FALSE(run.player().talking());
  EXPECT_FALSE(run.player().missionDone());
  meetJanitors(run);
  listen(run);
  climbUp(run);
  run.retry();
  EXPECT_TRUE(run.player().missionDone());
  rideAway(run);
}

TEST_F(ResolutionTest, MaskOfPhilLiesBehindTheJanitors) {
  GameRun run(sewer(), {.masks = 1});
  ASSERT_EQ(run.room().hiddenMasks.size(), 1u);
  EXPECT_EQ(run.room().hiddenMasks.front().mask, philMask);
  follow(run, {{610, 216}, {390, 216}, {346, 200}});
  for (i32 tick = 0; tick < 100 && !run.player().talking(); ++tick) run.step({.movement = {0, -1}});
  listen(run);
  follow(run, {{328, 130}, {300, 84}});
  for (i32 tick = 0; tick < 30; ++tick) run.step({.look = glm::vec2(-4, -40)});
  run.step({.look = glm::vec2(-4, -40), .secondaryPressed = true});
  EXPECT_TRUE(run.player().state().masksTaken.test(philMask));
  EXPECT_TRUE(run.progress().masks.test(philMask));
}

TEST_F(ResolutionTest, FoundMasksFollowTheRide) {
  GameRun run(house(), {.masks = UnlockedMasks{}.set(richardMask).set(louieMask)});
  auto state = run.player().state();
  state.missionDone = true;
  findScene<CleanerScene>(state.scenes)->man.phase = CleanerState::Phase::Gone;
  run.setTrial(RoomSession(run.room(), {464, 60}, std::move(state), run.player().inventory()));
  for (i32 tick = 0; tick < 400 && !run.lastRide(); ++tick) run.step({.movement = {0, -1}});
  ASSERT_TRUE(run.lastRide());
  run.leaveCredits();
  for (i32 tick = 0; tick < 60 && !run.finished(); ++tick) run.step({});
  EXPECT_TRUE(run.finished()) << "There is no new mask to show";
}

TEST_F(ResolutionTest, NamesBelowTheRoadFitIntoTheView) {
  const auto art = loadLastRideArt(rooms);
  ASSERT_FALSE(art.list.empty());
  for (const auto& line : art.list) expectFits(art.names, line);
}

// Everybody who reads the names to their end sees the last line for a while.
TEST_F(ResolutionTest, NamesRollOutBeforeTheMusicEnds) {
  LastRide ride(loadLastRideArt(rooms));
  i32 steps = 0;
  for (; !ride.rolledOut(); ++steps) ride.step(true);
  EXPECT_LT(steps, 142 * 60);
  for (; !ride.finished() && steps < 10'000; ++steps) ride.step(false);
  EXPECT_NEAR(static_cast<f32>(steps), 145 * 60 + 36, 2);
}

}
}
