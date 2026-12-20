#include "TestSupport.hpp"
#include "scene/Angles.hpp"
#include "scene/Home.hpp"
#include "scene/Ledge.hpp"
#include "scene/Shop.hpp"

namespace oh::test {
namespace {

// Plays the tutorial with simple rules, like a person who does what the man says.
class Pupil {
public:
  explicit Pupil(WalkRun& run) : run_(run) {}

  void listen() { finishConversation(run_); }

  void waitForWords(i32 limit = 400) {
    for (i32 tick = 0; tick < limit && !run_.player().talking(); ++tick) run_.step({});
    ASSERT_TRUE(run_.player().talking());
  }

  bool walkTo(glm::vec2 target, f32 distance = 4) {
    for (i32 tick = 0; tick < 300; ++tick) {
      const auto delta = target - run_.player().position();
      if (glm::length(delta) < distance) return true;
      run_.step({.movement = glm::normalize(delta), .look = cursorOver(run_.player(), target)});
    }
    return false;
  }

  void take() {
    run_.step({.secondaryPressed = true, .secondaryHeld = true});
    run_.step({.secondaryReleased = true});
  }

  // Attacks one of the two people in the upper room until one person fewer is alive.
  void killSomebody() {
    const auto before = run_.player().remainingEnemies();
    for (i32 tick = 0; tick < 2'000 && run_.player().remainingEnemies() == before; ++tick) {
      const auto& player = run_.player();
      if (player.executing()) {
        run_.step({.attackPressed = tick % 10 == 0});
        continue;
      }
      const EnemyState* target = nullptr;
      for (const auto& enemy : player.state().enemies) {
        if (enemy.corpse || enemy.position.y > 224) continue;
        if (!target || glm::distance(enemy.position, player.position()) < glm::distance(target->position, player.position())) target = &enemy;
      }
      ASSERT_TRUE(target);
      const auto delta = target->position - player.position();
      run_.step({.movement = glm::length(delta) > 14 ? glm::normalize(delta) : glm::vec2(0), .look = cursorOver(player, target->position),
                 .attackHeld = !target->knockedOut, .executePressed = target->knockedOut});
    }
    ASSERT_EQ(run_.player().remainingEnemies(), before - 1);
  }

private:
  WalkRun& run_;
};

TEST_F(MetroTest, NewGameLeadsThroughTheTutorialAndTheDreamToTheApartment) {
  WalkRun run(rooms / "rmTrainstationEntrance.room", {.masks = 0b11, .mask = rasmusMask});
  run.startWithMaskMenu();
  run.startMission(rooms / "rmTutorial.room");
  ASSERT_EQ(run.room().id, RoomId::Tutorial);
  EXPECT_EQ(run.player().mask(), richardMask) << "The tutorial has no choice of masks";
  EXPECT_FALSE(run.player().choosingMask());
  EXPECT_EQ(run.music(), Music::Static);

  Pupil pupil(run);
  pupil.waitForWords(40);
  const auto start = run.player().position();
  run.step({.movement = {1, 0}});
  EXPECT_EQ(run.player().position(), start);
  pupil.listen();
  EXPECT_FALSE(run.player().state().doors[1].unlocked);
  pupil.killSomebody();
  pupil.waitForWords();
  EXPECT_EQ(run.player().state().story->lights[2].target, 1) << "The red light shows the bat";
  pupil.listen();
  run.step({});

  // The red room on the right is open now and the blue one is not.
  ASSERT_TRUE(pupil.walkTo({300, 178}));
  ASSERT_TRUE(pupil.walkTo({372, 178}));
  pupil.take();
  ASSERT_EQ(run.player().inventory().weapon, WeaponKind::Bat);
  ASSERT_TRUE(pupil.walkTo({290, 178}));
  pupil.killSomebody();
  pupil.waitForWords();
  pupil.listen();
  run.step({});

  ASSERT_TRUE(pupil.walkTo({250, 178}));
  ASSERT_TRUE(pupil.walkTo({186, 178}));
  pupil.take();
  ASSERT_EQ(run.player().inventory().weapon, WeaponKind::Shotgun);
  ASSERT_TRUE(pupil.walkTo({250, 178}));
  ASSERT_TRUE(pupil.walkTo({273, 196}));
  for (i32 tick = 0; tick < 300 && run.player().remainingEnemies() > 0; ++tick) {
    run.step({.look = cursorOver(run.player(), {273, 334}), .attackHeld = true});
  }
  ASSERT_EQ(run.player().remainingEnemies(), 0u);
  pupil.waitForWords();
  pupil.listen();

  i32 steps = 0;
  while (!run.step({}) && steps < 200) ++steps;
  ASSERT_TRUE(run.partTitle());
  EXPECT_TRUE(run.showsScene());
  EXPECT_FALSE(run.music());
  i32 letters = 0;
  steps = 0;
  while (!run.step({}) && steps < 1'000) {
    letters += static_cast<i32>(std::ranges::count(run.sounds(), Sound::Typewriter));
    ++steps;
  }
  EXPECT_EQ(letters, 8 + 11) << "Every letter is typed, but the space is silent";
  ASSERT_EQ(run.room().id, RoomId::Dream);
  EXPECT_FALSE(run.showsScene());
  EXPECT_FALSE(run.player().masked());
  EXPECT_EQ(run.music(), Music::SilverLights);

  // The bathroom door leads to the three chairs.
  ASSERT_TRUE(pupil.walkTo({272, 146}, 2) || run.player().talking());
  i32 speeches = 0;
  for (i32 tick = 0; tick < 3'000 && !run.player().storyOver(); ++tick) {
    const bool talking = run.player().talking();
    run.step({.movement = {0, 1}, .attackPressed = true});
    if (!talking && run.player().talking()) ++speeches;
  }
  EXPECT_GE(speeches, 4);
  steps = 0;
  while (!run.step({}) && steps < 200) ++steps;
  ASSERT_EQ(run.room().id, RoomId::Apartment);
  EXPECT_EQ(run.player().score().points(), 0) << "The tutorial does not count";
}

TEST_F(MetroTest, ApartmentLeadsToTheMission) {
  WalkRun run(rooms / "rmDream1.room", {.masks = 0b11, .mask = rasmusMask});
  run.startWithMaskMenu();
  run.startMission(rooms / "rmSequence1.room");
  ASSERT_EQ(run.room().id, RoomId::Apartment);
  EXPECT_FALSE(run.player().masked());
  EXPECT_EQ(run.music(), Music::DeepCover);

  // The date stands on a black screen before the player can move.
  const auto bed = run.player().position();
  run.step({.movement = {-1, 0}});
  EXPECT_EQ(run.fade(), 1);
  std::vector<SpriteDraw> date;
  run.player().appendDateDraws(date, {480, 270});
  EXPECT_FALSE(date.empty());
  for (i32 tick = 0; tick < 98; ++tick) run.step({.movement = {-1, 0}});
  EXPECT_EQ(run.player().position(), bed);
  for (i32 tick = 0; tick < 190; ++tick) run.step({});
  EXPECT_EQ(run.fade(), 0);
  run.step({.attackPressed = true});
  EXPECT_FALSE(run.player().attacking()) << "Nobody fights at home";

  Pupil pupil(run);
  for (const auto point : {glm::vec2{464, 384}, {456, 366}, {456, 312}, {265, 312}, {265, 184}}) ASSERT_TRUE(pupil.walkTo(point));
  const auto act = [&](glm::vec2 target) {
    run.step({.look = cursorOver(run.player(), target)});
    run.step({.look = cursorOver(run.player(), target), .secondaryPressed = true});
  };
  ASSERT_TRUE(pupil.walkTo({262, 172}));
  act({260, 148});
  ASSERT_TRUE(run.player().talking());
  EXPECT_TRUE(findScene<HomeScene>(run.player().state().scenes)->home.onPhone);
  EXPECT_EQ(bodySprite(run.player()), "sprPTakePhone_0");
  pupil.listen();
  for (i32 tick = 0; tick < 30; ++tick) run.step({});
  EXPECT_FALSE(findScene<HomeScene>(run.player().state().scenes)->home.machineOn);
  act({260, 148});
  EXPECT_FALSE(run.player().talking()) << "The message plays once";

  for (const auto point : {glm::vec2{265, 290}, {336, 290}, {336, 242}, {346, 242}}) ASSERT_TRUE(pupil.walkTo(point));
  act({368, 244});
  EXPECT_EQ(findScene<HomeScene>(run.player().state().scenes)->home.package, PackageState::Open);
  EXPECT_FALSE(run.player().inventory().order);
  act({368, 244});
  ASSERT_TRUE(run.player().talking());
  EXPECT_TRUE(run.player().inventory().order);
  pupil.listen();
  for (i32 tick = 0; tick < 30; ++tick) run.step({});

  for (const auto point : {glm::vec2{346, 200}, {380, 120}, {560, 120}, {560, 60}}) ASSERT_TRUE(pupil.walkTo(point));
  bool arrived = false;
  for (i32 tick = 0; tick < 100 && !arrived; ++tick) arrived = run.step({.movement = {-1, 0}});
  ASSERT_TRUE(arrived);
  ASSERT_EQ(run.room().id, RoomId::ApartmentHall);
  EXPECT_TRUE(run.player().inventory().order);
  EXPECT_FALSE(run.player().masked());
  EXPECT_EQ(run.music(), Music::DeepCover);

  for (const auto point : {glm::vec2{380, 60}, {380, 100}, {520, 100}, {520, 160}, {520, 204}, {600, 204}, {600, 156}}) {
    ASSERT_TRUE(pupil.walkTo(point));
  }
  arrived = false;
  for (i32 tick = 0; tick < 300 && !arrived; ++tick) arrived = run.step({.movement = {1, 0}});
  ASSERT_TRUE(run.chapterTitle());
  EXPECT_TRUE(run.showsScene());
  EXPECT_EQ(run.music(), Music::Paris2);
  i32 steps = 0;
  while (!run.step({}) && steps < 1'000) ++steps;
  EXPECT_NEAR(steps, 336, 3);
  ASSERT_EQ(run.room().id, RoomId::StationEntrance);
  EXPECT_FALSE(run.showsScene());
  EXPECT_TRUE(run.player().choosingMask());
  EXPECT_EQ(run.player().maskMenu()->selected(), rasmusMask);
  EXPECT_FALSE(run.trial());
}

TEST_F(MetroTest, CarStaysShutWithoutTheOrder) {
  const auto hall = loadWalkRoom(rooms / "rmSequence1Downstairs.room");
  EXPECT_FALSE(WalkSession(hall, {600, 156}).carReady());
  WalkSession player(hall, {600, 156}, std::nullopt, {.order = true});
  EXPECT_TRUE(player.carReady());
  for (i32 tick = 0; tick < 40; ++tick) player.step({.movement = {1, 0}});
  EXPECT_EQ(player.car().phase, CarPhase::Boarding);
}

TEST_F(MetroTest, HomeRemembersWhatThePlayerDid) {
  WalkRun run(rooms / "rmSequence1.room");
  auto state = run.player().state();
  findScene<HomeScene>(state.scenes)->home.machineOn = false;
  findScene<HomeScene>(state.scenes)->home.package = PackageState::Empty;
  run.setTrial(WalkSession(run.room(), {550, 60}, std::move(state), {.order = true}, 180));
  bool arrived = false;
  for (i32 tick = 0; tick < 100 && !arrived; ++tick) arrived = run.step({.movement = {-1, 0}});
  ASSERT_EQ(run.room().id, RoomId::ApartmentHall);
  for (i32 tick = 0; tick < 40; ++tick) run.step({});
  arrived = false;
  for (i32 tick = 0; tick < 100 && !arrived; ++tick) arrived = run.step({.movement = {1, 0}});
  ASSERT_EQ(run.room().id, RoomId::Apartment);
  EXPECT_EQ(findScene<HomeScene>(run.player().state().scenes)->home.package, PackageState::Empty);
  EXPECT_TRUE(run.player().inventory().order);
  EXPECT_FALSE(run.player().dateFade()) << "The date appears once";
}

TEST_F(MetroTest, HoldingTheRightButtonSkipsTheDream) {
  WalkRun run(rooms / "rmDream1.room");
  for (i32 tick = 0; tick < 30; ++tick) run.step({.secondaryHeld = true});
  EXPECT_FALSE(run.player().storyOver());
  run.step({.secondaryHeld = true});
  EXPECT_TRUE(run.player().storyOver());
  i32 steps = 0;
  while (!run.step({}) && steps < 100) ++steps;
  EXPECT_EQ(run.room().id, RoomId::Apartment);
}

TEST_F(MetroTest, DarkRoomsHaveLightsAroundPeople) {
  const auto room = loadWalkRoom(rooms / "rmTutorial.room");
  WalkSession player(room, room.spawn);
  // The player, the man and three others. The colored lights are off at first.
  EXPECT_EQ(player.viewLights({480, 270}).size(), 5u);
  const auto station = loadWalkRoom(rooms / "rmTrainstationEntrance.room");
  EXPECT_TRUE(WalkSession(station, station.spawn).viewLights({480, 270}).empty());
}

TEST_F(MetroTest, RetryInTheTutorialLocksTheDoorsAgain) {
  WalkRun run(rooms / "rmTutorial.room");
  Pupil pupil(run);
  pupil.waitForWords(40);
  pupil.listen();
  pupil.killSomebody();
  pupil.waitForWords();
  pupil.listen();
  run.step({});
  EXPECT_TRUE(std::ranges::any_of(run.player().state().doors, &DoorState::unlocked));
  run.retry();
  EXPECT_TRUE(std::ranges::none_of(run.player().state().doors, &DoorState::unlocked));
  EXPECT_EQ(run.player().remainingEnemies(), 3u);
}

TEST_F(MetroTest, ResultsLeadToTheStoreAndTheDriveHome) {
  WalkRun run(rooms / "rmAlley.room");
  startTrial(run, RunTrial::AlleyDeparture);
  for (i32 tick = 0; tick < 400 && !run.results(); ++tick) run.step({.movement = {0, -1}});
  ASSERT_TRUE(run.results());
  bool store = false;
  for (i32 tick = 0; tick < 4'000 && !store; ++tick) {
    if (run.results()->page() == ResultsPage::Complete) {
      EXPECT_EQ(run.musicVolume(), 1) << "The music goes on in the store";
    }
    store = run.step({.attackHeld = true, .attackPressed = tick % 7 == 0});
  }
  ASSERT_TRUE(store);
  ASSERT_EQ(run.room().id, RoomId::Store);
  EXPECT_FALSE(run.results());
  EXPECT_FALSE(run.player().masked());
  EXPECT_EQ(run.music(), Music::Daisuke);

  Pupil pupil(run);
  run.step({.attackPressed = true});
  EXPECT_FALSE(run.player().talking()) << "The clerk is too far away";
  for (const auto point : {glm::vec2{231, 304}, {231, 339}, {336, 339}, {338, 350}}) ASSERT_TRUE(pupil.walkTo(point));
  run.step({.attackPressed = true});
  ASSERT_TRUE(run.player().talking());
  EXPECT_FALSE(findScene<ShopScene>(run.player().state().scenes)->shop.giftTaken);
  pupil.listen();
  for (i32 tick = 0; tick < 30; ++tick) run.step({});
  run.step({.attackPressed = true});
  EXPECT_FALSE(run.player().talking()) << "He says it once";

  for (const auto point : {glm::vec2{231, 339}, {212, 300}, {212, 212}, {206, 212}}) ASSERT_TRUE(pupil.walkTo(point));
  const glm::vec2 beer{182, 208};
  run.step({.look = cursorOver(run.player(), beer)});
  run.step({.look = cursorOver(run.player(), beer), .secondaryPressed = true});
  EXPECT_TRUE(findScene<ShopScene>(run.player().state().scenes)->shop.giftTaken);

  for (const auto point : {glm::vec2{212, 300}, {190, 304}, {124, 304}, {124, 352}}) ASSERT_TRUE(pupil.walkTo(point));
  bool driving = false;
  for (i32 tick = 0; tick < 300 && !driving; ++tick) driving = run.step({.movement = {-1, 0}});
  ASSERT_TRUE(run.drive());
  EXPECT_TRUE(run.showsScene());
  EXPECT_EQ(run.musicVolume(), 1);
  i32 steps = 0;
  f32 volume = 1;
  while (steps < 1'000) {
    ++steps;
    if (run.step({})) break;
    volume = run.musicVolume();
  }
  EXPECT_NEAR(steps, 276, 2);
  EXPECT_NEAR(volume, 0, 0.05F);
  EXPECT_EQ(run.room().id, RoomId::SecondHome) << "The next chapter begins at home";
  EXPECT_FALSE(run.finished());

  // The title can start another game after that.
  run.startChapter(Chapter::Metro);
  EXPECT_FALSE(run.finished());
  EXPECT_FALSE(run.drive());
  EXPECT_TRUE(run.chapterTitle());
}

TEST_F(MetroTest, ClerkOffersBeerOnlyAfterTheTalk) {
  const auto room = loadWalkRoom(rooms / "rmStore1.room");
  WalkSession player(room, {206, 212}, std::nullopt, {}, 180);
  player.step({.attackPressed = true});
  EXPECT_FALSE(findScene<ShopScene>(player.state().scenes)->shop.giftTaken);
  EXPECT_TRUE(player.carReady()) << "Nobody has to buy anything";
}

TEST_F(MetroTest, SecondMorningLeadsToNoTalk) {
  WalkRun run(rooms / "rmDream1.room", {.masks = 0b11});
  run.startWithMaskMenu();
  run.startMission(rooms / "rmSequence2.room");
  ASSERT_EQ(run.room().id, RoomId::SecondHome);
  EXPECT_EQ(run.music(), Music::DeepCover);
  EXPECT_FALSE(run.player().masked());
  EXPECT_TRUE(run.player().dateFade());
  for (i32 tick = 0; tick < 290; ++tick) run.step({});
  EXPECT_FALSE(run.player().dateFade());

  Pupil pupil(run);
  for (const auto point : {glm::vec2{472, 384}, {472, 312}, {494, 300}, {503, 280}}) ASSERT_TRUE(pupil.walkTo(point));
  const auto act = [&](glm::vec2 target) {
    run.step({.look = cursorOver(run.player(), target)});
    run.step({.look = cursorOver(run.player(), target), .attackPressed = true});
  };
  const auto letter = findArt<HomeArt>(run.room().scenes)->papers.at(0).sheet.position;
  act(letter);
  ASSERT_TRUE(run.player().talking());
  EXPECT_FALSE(run.player().inventory().order) << "The newsletter is not the order";
  pupil.listen();
  for (i32 tick = 0; tick < 30; ++tick) run.step({});
  act(letter);
  EXPECT_FALSE(run.player().talking()) << "Nobody reads a newsletter twice";

  for (const auto point : {glm::vec2{494, 300}, {472, 308}, {265, 308}, {265, 184}, {262, 172}}) ASSERT_TRUE(pupil.walkTo(point));
  act({260, 148});
  ASSERT_TRUE(run.player().talking());
  EXPECT_TRUE(run.player().inventory().order);
  pupil.listen();
  for (i32 tick = 0; tick < 30; ++tick) run.step({});
  EXPECT_FALSE(findScene<HomeScene>(run.player().state().scenes)->home.machineOn);

  for (const auto point : {glm::vec2{265, 290}, {336, 290}, {336, 242}, {346, 200}, {380, 120}, {560, 120}, {560, 60}}) {
    ASSERT_TRUE(pupil.walkTo(point));
  }
  bool arrived = false;
  for (i32 tick = 0; tick < 100 && !arrived; ++tick) arrived = run.step({.movement = {-1, 0}});
  ASSERT_EQ(run.room().id, RoomId::SecondHomeHall);
  EXPECT_TRUE(run.player().carReady());
  for (const auto point : {glm::vec2{380, 60}, {380, 100}, {520, 100}, {520, 160}, {520, 204}, {600, 204}, {600, 156}}) {
    ASSERT_TRUE(pupil.walkTo(point));
  }
  arrived = false;
  for (i32 tick = 0; tick < 300 && !arrived; ++tick) arrived = run.step({.movement = {1, 0}});
  ASSERT_TRUE(run.chapterTitle());
  EXPECT_EQ(run.chapterTitle()->chapter(), Chapter::NoTalk);
  EXPECT_EQ(run.music(), Music::Crystals);
  for (i32 tick = 0; tick < 400 && run.chapterTitle(); ++tick) run.step({});
  ASSERT_EQ(run.room().id, RoomId::BuildingEntrance);
  EXPECT_TRUE(run.player().choosingMask());
  EXPECT_FALSE(run.trial());
}

TEST_F(MetroTest, ThirdMorningLeadsToOverdose) {
  WalkRun run(rooms / "rmDream1.room", {.masks = 0b111});
  run.startWithMaskMenu();
  run.startMission(rooms / "rmSequence3.room");
  ASSERT_EQ(run.room().id, RoomId::ThirdHome);
  EXPECT_EQ(run.music(), Music::DeepCover);
  EXPECT_TRUE(run.player().dateFade());
  for (i32 tick = 0; tick < 290; ++tick) run.step({});

  Pupil pupil(run);
  const auto act = [&](glm::vec2 target) {
    run.step({.look = cursorOver(run.player(), target)});
    run.step({.look = cursorOver(run.player(), target), .attackPressed = true});
  };
  ASSERT_EQ(findArt<HomeArt>(run.room().scenes)->papers.size(), 2u);
  const auto read = [&](HomeNote note) {
    const auto& papers = findArt<HomeArt>(run.room().scenes)->papers;
    const auto place = std::ranges::find(papers, note, &PaperSheet::note)->sheet.position;
    act(place);
    ASSERT_TRUE(run.player().talking()) << run.player().position().y;
    pupil.listen();
    for (i32 tick = 0; tick < 30; ++tick) run.step({});
    act(place);
    EXPECT_FALSE(run.player().talking()) << "Nobody reads a cutting twice";
    EXPECT_FALSE(run.player().inventory().order);
  };
  for (const auto point : {glm::vec2{472, 384}, {472, 312}, {494, 300}, {488, 244}}) ASSERT_TRUE(pupil.walkTo(point));
  walkTo(run, {0, -1}, 220);
  read(HomeNote::SixBodies);
  for (const auto point : {glm::vec2{494, 300}, {336, 296}, {265, 296}, {228, 208}}) ASSERT_TRUE(pupil.walkTo(point));
  read(HomeNote::Monster);
  for (const auto point : {glm::vec2{265, 208}, {262, 172}}) ASSERT_TRUE(pupil.walkTo(point));
  act({260, 148});
  ASSERT_TRUE(run.player().talking());
  EXPECT_TRUE(run.player().inventory().order);
  pupil.listen();
  for (i32 tick = 0; tick < 30; ++tick) run.step({});

  for (const auto point : {glm::vec2{265, 290}, {336, 290}, {336, 242}, {346, 200}, {380, 120}, {560, 120}, {560, 60}}) {
    ASSERT_TRUE(pupil.walkTo(point));
  }
  bool arrived = false;
  for (i32 tick = 0; tick < 100 && !arrived; ++tick) arrived = run.step({.movement = {-1, 0}});
  ASSERT_EQ(run.room().id, RoomId::ThirdHomeHall);
  for (const auto point : {glm::vec2{380, 60}, {380, 100}, {520, 100}, {520, 160}, {520, 204}, {600, 204}, {600, 156}}) {
    ASSERT_TRUE(pupil.walkTo(point));
  }
  arrived = false;
  for (i32 tick = 0; tick < 300 && !arrived; ++tick) arrived = run.step({.movement = {1, 0}});
  ASSERT_TRUE(run.chapterTitle());
  EXPECT_EQ(run.chapterTitle()->chapter(), Chapter::Overdose);
  EXPECT_EQ(run.music(), Music::Hotline);
  for (i32 tick = 0; tick < 400 && run.chapterTitle(); ++tick) run.step({});
  ASSERT_EQ(run.room().id, RoomId::ClinicEntrance);
  EXPECT_TRUE(run.player().choosingMask());
  EXPECT_FALSE(run.trial());
}

TEST_F(MetroTest, VideoClerkGivesAFilmAway) {
  WalkRun run(rooms / "rmVideoStore1.room");
  EXPECT_EQ(run.music(), Music::Daisuke);
  EXPECT_FALSE(run.player().masked());
  Pupil pupil(run);
  for (const auto point : {glm::vec2{224, 300}, {240, 280}, {240, 190}, {112, 186}, {100, 138}}) ASSERT_TRUE(pupil.walkTo(point));
  run.step({.attackPressed = true});
  ASSERT_TRUE(run.player().talking());
  pupil.listen();
  for (i32 tick = 0; tick < 30; ++tick) run.step({});
  ASSERT_TRUE(pupil.walkTo({100, 112}));
  const auto film = findArt<ShopArt>(run.room().scenes)->gift.position;
  run.step({.look = cursorOver(run.player(), film)});
  run.step({.look = cursorOver(run.player(), film), .secondaryPressed = true});
  EXPECT_TRUE(findScene<ShopScene>(run.player().state().scenes)->shop.giftTaken);
  for (const auto point : {glm::vec2{112, 186}, {240, 190}, {240, 280}, {224, 300}, {224, 350}}) ASSERT_TRUE(pupil.walkTo(point));
  for (i32 tick = 0; tick < 400 && !run.drive(); ++tick) run.step({.movement = {0, 1}});
  ASSERT_TRUE(run.drive());
  for (i32 tick = 0; tick < 400 && run.drive(); ++tick) run.step({});
  EXPECT_FALSE(run.finished());
  EXPECT_EQ(run.room().id, RoomId::FourthHome);
}

TEST_F(MetroTest, FourthMorningHasACuttingAndACall) {
  WalkRun run(rooms / "rmSequence4.room");
  EXPECT_EQ(run.music(), Music::DeepCover);
  Pupil pupil(run);
  const auto act = [&](glm::vec2 target) {
    run.step({.look = cursorOver(run.player(), target)});
    run.step({.look = cursorOver(run.player(), target), .attackPressed = true});
  };
  ASSERT_EQ(findArt<HomeArt>(run.room().scenes)->papers.size(), 1u);
  EXPECT_EQ(findArt<HomeArt>(run.room().scenes)->papers.front().note, HomeNote::Massacre);
  for (const auto point : {glm::vec2{472, 384}, {472, 312}, {494, 300}, {500, 244}}) ASSERT_TRUE(pupil.walkTo(point));
  walkTo(run, {0, -1}, 220);
  act(findArt<HomeArt>(run.room().scenes)->papers.front().sheet.position);
  ASSERT_TRUE(run.player().talking());
  pupil.listen();
  for (i32 tick = 0; tick < 30; ++tick) run.step({});
  for (const auto point : {glm::vec2{494, 300}, {336, 296}, {265, 296}, {262, 172}}) ASSERT_TRUE(pupil.walkTo(point));
  act({260, 148});
  ASSERT_TRUE(run.player().talking());
  EXPECT_TRUE(run.player().inventory().order);
  EXPECT_EQ(run.room().car, std::nullopt);
  EXPECT_EQ(loadWalkRoom(rooms / "rmSequence4Downstairs.room").car->destination.filename(), "rmHouse1Downstairs.room");
}

TEST_F(MetroTest, BarkeeperMixesADrinkAfterTheTalk) {
  WalkRun run(rooms / "rmBar1.room");
  EXPECT_EQ(run.music(), Music::Daisuke);
  Pupil pupil(run);
  for (const auto point : {glm::vec2{590, 220}, {560, 172}, {432, 172}, {430, 100}}) ASSERT_TRUE(pupil.walkTo(point));
  walkTo(run, {0, -1}, 60);
  const auto glasses = [&] {
    std::vector<SpriteDraw> draws;
    run.player().appendRoomDraws(draws, false);
    return std::ranges::count(draws, std::filesystem::path("sprDrink_0"), &SpriteDraw::texture);
  };
  EXPECT_EQ(glasses(), 0);
  run.step({.attackPressed = true});
  ASSERT_TRUE(run.player().talking());
  pupil.listen();
  for (i32 tick = 0; tick < 100; ++tick) run.step({});
  EXPECT_EQ(glasses(), 0);
  for (i32 tick = 0; tick < 180; ++tick) run.step({});
  EXPECT_GT(glasses(), 0);
  const auto drink = findArt<ShopArt>(run.room().scenes)->gift.position;
  run.step({.look = cursorOver(run.player(), drink)});
  run.step({.look = cursorOver(run.player(), drink), .secondaryPressed = true});
  EXPECT_TRUE(findScene<ShopScene>(run.player().state().scenes)->shop.giftTaken);
  for (const auto point : {glm::vec2{432, 172}, {560, 172}, {590, 220}}) ASSERT_TRUE(pupil.walkTo(point));
  for (i32 tick = 0; tick < 400 && !run.drive(); ++tick) run.step({.movement = {1, 0}});
  ASSERT_TRUE(run.drive());
  for (i32 tick = 0; tick < 400 && run.drive(); ++tick) run.step({});
  ASSERT_TRUE(run.partTitle()) << "The fifth chapter opens the second part";
  EXPECT_FALSE(run.music());
  i32 letters = 0;
  for (i32 tick = 0; tick < 1'000 && run.partTitle(); ++tick) {
    run.step({});
    letters += static_cast<i32>(std::ranges::count(run.sounds(), Sound::Typewriter));
  }
  EXPECT_EQ(letters, 8 + 10) << "PART TWO. QUESTIONS.";
  EXPECT_EQ(run.room().id, RoomId::SecondDream);
  EXPECT_FALSE(run.finished());
}

TEST_F(MetroTest, SecondDreamEndsWithFourQuestions) {
  WalkRun run(rooms / "rmDream2.room");
  EXPECT_EQ(run.music(), Music::SilverLights);
  EXPECT_FALSE(run.player().masked());
  ASSERT_EQ(run.room().lights.size(), 3u);
  Pupil pupil(run);
  ASSERT_TRUE(pupil.walkTo({272, 146}, 2) || run.player().talking());
  i32 speeches = 0;
  for (i32 tick = 0; tick < 5'000 && !run.player().storyOver(); ++tick) {
    const bool talking = run.player().talking();
    run.step({.attackPressed = true});
    if (!talking && run.player().talking()) ++speeches;
  }
  EXPECT_GE(speeches, 4);
  EXPECT_TRUE(run.player().storyOver());
  for (i32 tick = 0; tick < 200 && run.room().id == RoomId::SecondDream; ++tick) run.step({});
  EXPECT_EQ(run.room().id, RoomId::FifthHome);
  EXPECT_TRUE(run.player().dateFade());
}

TEST_F(MetroTest, FifthMorningTellsAboutTheProducer) {
  WalkRun run(rooms / "rmSequence5.room");
  EXPECT_EQ(run.music(), Music::DeepCover);
  ASSERT_EQ(findArt<HomeArt>(run.room().scenes)->papers.size(), 1u);
  const auto& paper = findArt<HomeArt>(run.room().scenes)->papers.front();
  EXPECT_EQ(paper.note, HomeNote::Producer);
  Pupil pupil(run);
  for (const auto point : {glm::vec2{472, 384}, {472, 312}, {336, 296}, {265, 296}, {262, 204}}) ASSERT_TRUE(pupil.walkTo(point));
  ASSERT_TRUE(pupil.walkTo({262, 172}));
  run.step({.look = glm::vec2(0, -24)});
  run.step({.look = glm::vec2(0, -24), .attackPressed = true});
  ASSERT_TRUE(run.player().talking());
  EXPECT_TRUE(run.player().inventory().order);
  EXPECT_EQ(loadWalkRoom(rooms / "rmSequence5Downstairs.room").car->destination.filename(), "rmHouse5Downstairs.room");
}

TEST_F(MetroTest, ArrowOverThePhoneIsAboveTheWalls) {
  for (const auto id : walkRooms) {
    if (!atHome(id)) continue;
    SCOPED_TRACE(roomName(id));
    const auto room = loadWalkRoom(roomPath(rooms, id));
    const auto arrows = roomDraws(WalkSession(room, room.spawn), "sprArrow_");
    ASSERT_FALSE(arrows.empty());
    const auto top = std::ranges::min(room.scenery.draws, {}, &SpriteDraw::depth).depth;
    EXPECT_LE(arrows.front().depth, top);
  }
}

TEST_F(MetroTest, SixthMorningTellsAboutTheBomb) {
  WalkRun run(rooms / "rmSequence6.room");
  EXPECT_EQ(run.music(), Music::DeepCover);
  ASSERT_EQ(findArt<HomeArt>(run.room().scenes)->papers.size(), 1u);
  EXPECT_EQ(findArt<HomeArt>(run.room().scenes)->papers.front().note, HomeNote::Bomb);
  EXPECT_GT(roomDraws(run.player(), "sprGirlfriendBathroom_").size(), 0u);
  Pupil pupil(run);
  for (const auto point : {glm::vec2{472, 384}, {472, 312}, {336, 296}, {265, 296}, {262, 204}, {262, 172}}) ASSERT_TRUE(pupil.walkTo(point));
  run.step({.look = glm::vec2(0, -24)});
  run.step({.look = glm::vec2(0, -24), .attackPressed = true});
  ASSERT_TRUE(run.player().talking());
  EXPECT_TRUE(run.player().inventory().order);
  EXPECT_EQ(loadWalkRoom(rooms / "rmSequence6Downstairs.room").car->destination.filename(), "rmHouse2Downstairs.room");
}

TEST_F(MetroTest, SecondVisitToThePizzaShopEndsTheSixthChapter) {
  WalkRun run(rooms / "rmPizzaHut2.room");
  EXPECT_EQ(run.music(), Music::Daisuke);
  Pupil pupil(run);
  for (const auto point : {glm::vec2{220, 240}, {200, 236}, {200, 140}, {236, 136}}) ASSERT_TRUE(pupil.walkTo(point));
  run.step({.attackPressed = true});
  ASSERT_TRUE(run.player().talking());
  pupil.listen();
  for (i32 tick = 0; tick < 30; ++tick) run.step({});
  const auto pizza = findArt<ShopArt>(run.room().scenes)->gift.position;
  walkTo(run, {-1, 0}, pizza.x);
  run.step({.look = cursorOver(run.player(), pizza)});
  run.step({.look = cursorOver(run.player(), pizza), .secondaryPressed = true});
  EXPECT_TRUE(findScene<ShopScene>(run.player().state().scenes)->shop.giftTaken);
  for (const auto point : {glm::vec2{200, 140}, {200, 236}, {224, 240}, run.room().spawn}) ASSERT_TRUE(pupil.walkTo(point));
  for (i32 tick = 0; tick < 400 && !run.drive(); ++tick) run.step({.movement = {0, 1}});
  ASSERT_TRUE(run.drive());
  for (i32 tick = 0; tick < 400 && run.drive(); ++tick) run.step({});
  EXPECT_FALSE(run.finished());
  EXPECT_EQ(run.room().id, RoomId::SeventhHome);
}

TEST_F(MetroTest, SeventhMorningTellsAboutTheMaskMurders) {
  WalkRun run(rooms / "rmSequence7.room");
  EXPECT_EQ(run.music(), Music::DeepCover);
  ASSERT_EQ(findArt<HomeArt>(run.room().scenes)->papers.size(), 1u);
  EXPECT_EQ(findArt<HomeArt>(run.room().scenes)->papers.front().note, HomeNote::MaskMurders);
  Pupil pupil(run);
  for (const auto point : {glm::vec2{472, 384}, {472, 312}, {336, 296}, {265, 296}, {262, 204}, {262, 172}}) ASSERT_TRUE(pupil.walkTo(point));
  run.step({.look = glm::vec2(0, -24)});
  run.step({.look = glm::vec2(0, -24), .attackPressed = true});
  ASSERT_TRUE(run.player().talking());
  EXPECT_TRUE(run.player().inventory().order);
}

TEST_F(MetroTest, JanitorLooksAtThePlayerOnce) {
  WalkRun run(rooms / "rmSequence7Downstairs.room");
  ASSERT_TRUE(findArt<HotelArt>(run.room().scenes)->janitor);
  EXPECT_EQ(run.room().car->destination.filename(), "rmHotelEntrance.room");
  auto state = run.player().state();
  run.setTrial(WalkSession(run.room(), {440, 200}, std::move(state)));
  run.step({});
  ASSERT_TRUE(run.player().talking());
  for (i32 tick = 0; tick < 90; ++tick) run.step({});
  EXPECT_NEAR(run.player().musicVolume(), 0.35F, 0.01F);
  finishConversation(run);
  for (i32 tick = 0; tick < 60; ++tick) run.step({});
  EXPECT_FALSE(run.player().talking());
  EXPECT_FLOAT_EQ(run.player().musicVolume(), 1);
}

TEST_F(MetroTest, SecondVisitToTheVideoStoreEndsTheSeventhChapter) {
  WalkRun run(rooms / "rmVideoStore2.room");
  EXPECT_EQ(run.music(), Music::Daisuke);
  EXPECT_EQ(chapterOf(run.room().id), Chapter::CleanHit);
  ASSERT_TRUE(findArt<ShopArt>(run.room().scenes));
  const auto& shop = *findArt<ShopArt>(run.room().scenes);
  EXPECT_FLOAT_EQ(shop.front.x, 1);
  Pupil pupil(run);
  for (const auto point : {glm::vec2{224, 300}, {240, 280}, {240, 190}, {112, 186}, {100, 138}}) ASSERT_TRUE(pupil.walkTo(point));
  run.step({.attackPressed = true});
  ASSERT_TRUE(run.player().talking());
  pupil.listen();
  for (i32 tick = 0; tick < 30; ++tick) run.step({});
  // The film lies on the shelf at the door this time.
  for (const auto point : {glm::vec2{112, 186}, {240, 190}, {240, 284}, {172, 290}}) ASSERT_TRUE(pupil.walkTo(point));
  const auto film = shop.gift.position;
  run.step({.look = cursorOver(run.player(), film)});
  run.step({.look = cursorOver(run.player(), film), .secondaryPressed = true});
  EXPECT_TRUE(findScene<ShopScene>(run.player().state().scenes)->shop.giftTaken);
  for (const auto point : {glm::vec2{224, 300}, {224, 350}}) ASSERT_TRUE(pupil.walkTo(point));
  for (i32 tick = 0; tick < 400 && !run.drive(); ++tick) run.step({.movement = {0, 1}});
  ASSERT_TRUE(run.drive());
  for (i32 tick = 0; tick < 400 && run.drive(); ++tick) run.step({});
  EXPECT_FALSE(run.finished());
  EXPECT_EQ(run.room().id, RoomId::EighthHome);
}

TEST_F(MetroTest, EighthMorningTellsAboutTheShootOut) {
  WalkRun run(rooms / "rmSequence8.room");
  EXPECT_EQ(run.music(), Music::DeepCover);
  ASSERT_EQ(findArt<HomeArt>(run.room().scenes)->papers.size(), 1u);
  EXPECT_EQ(findArt<HomeArt>(run.room().scenes)->papers.front().note, HomeNote::ShootOut);
  Pupil pupil(run);
  for (const auto point : {glm::vec2{472, 384}, {472, 312}, {336, 296}, {265, 296}, {262, 204}, {262, 172}}) ASSERT_TRUE(pupil.walkTo(point));
  run.step({.look = glm::vec2(0, -24)});
  run.step({.look = glm::vec2(0, -24), .attackPressed = true});
  ASSERT_TRUE(run.player().talking());
  EXPECT_TRUE(run.player().inventory().order);
  EXPECT_EQ(loadWalkRoom(rooms / "rmSequence8Downstairs.room").car->destination.filename(), "rmBuildingFloor1.room");
}

TEST_F(MetroTest, SecondVisitToTheBarEndsTheEighthChapter) {
  WalkRun run(rooms / "rmBar2.room");
  EXPECT_EQ(chapterOf(run.room().id), Chapter::Neighbors);
  ASSERT_FALSE(findArt<ShopArt>(run.room().scenes)->serve.empty()) << "He mixes a drink, as on the first visit";
  auto state = run.player().state();
  findScene<ShopScene>(state.scenes)->shop.greeted = true;
  findScene<ShopScene>(state.scenes)->shop.giftTaken = true;
  run.setTrial(WalkSession(run.room(), {600, 220}, std::move(state)));
  for (i32 tick = 0; tick < 400 && !run.drive(); ++tick) run.step({.movement = {1, 0}});
  ASSERT_TRUE(run.drive());
  for (i32 tick = 0; tick < 400 && run.drive(); ++tick) run.step({});
  EXPECT_FALSE(run.finished());
  ASSERT_TRUE(run.partTitle()) << "The ninth chapter opens the third part";
  EXPECT_EQ(run.partTitle()->chapter(), Chapter::PushIt);
}

}
}
