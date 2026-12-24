#include "TestSupport.hpp"
#include "app/GamepadControls.hpp"
#include "app/TouchControls.hpp"
#include "scene/Angles.hpp"
#include "scene/GameLoop.hpp"
#include "scene/Home.hpp"
#include <SDL3/SDL_events.h>

namespace oh::test {
namespace {

// A window, a GPU, speakers and a clock that the test controls.
class FakeHost : public GameHost {
public:
  u64 time = 0;
  bool focus = true;
  PlayerInput held{.look = glm::vec2(40, 0)};
  InspectorState inspected;
  InspectorRequest request;
  bool scenes = false;
  std::optional<RoomId> room;
  // How many times the renderer had to load something.
  i32 loads = 0;
  std::vector<Sound> played;
  f32 playedVolume = 0;
  std::vector<Sound> stopped;
  std::optional<Settings> saved;

  u64 now() const override { return time; }
  bool focused() const override { return focus; }
  PlayerInput heldInput(PixelRect, const Settings&) const override { return focus ? held : PlayerInput{}; }
  InspectorState inspector() const override { return inspected; }
  InspectorRequest takeInspectorRequest() override { return std::exchange(request, {}); }
  void toggleInspector() override { visible_ = !visible_; if (!visible_) inspected = {}; }
  void hideInspector() override { visible_ = false; inspected = {}; }
  bool inspectorVisible() const { return visible_; }
  void showScenes() override { scenes = true; room.reset(); ++loads; }
  void showRoom(const Room& shown) override { scenes = false; room = shown.id; ++loads; }
  void play(std::span<const Sound> sounds, f32 volume) override {
    played.insert(played.end(), sounds.begin(), sounds.end());
    if (!sounds.empty()) playedVolume = volume;
  }
  void stop(Sound sound) override { stopped.push_back(sound); }
  void changeSettings(const Settings& settings) override { saved = settings; }

private:
  bool visible_ = false;
};

const Key enter{40, "Return"};
const Key escape{41, "Escape"};
const Key restartKey{21, "R"};
const Key inspectorKey{58, "F1"};

class GameLoopTest : public GameTest {
protected:
  FakeHost host;
  std::unique_ptr<GameLoop> loop;

  void begin(std::optional<RoomId> start = {}, GameProgress progress = {}, Settings settings = {}) {
    loop = std::make_unique<GameLoop>(host, rooms, start, progress, std::move(settings));
    loop->begin();
    expectPreparedRenderer();
    skipLogos();
  }

  void skipLogos() {
    for (i32 tries = 0; tries < 60 && loop->menu() && loop->menu()->splash(); ++tries) tap(enter);
    host.played.clear();
    host.stopped.clear();
  }

  // The renderer holds either the pictures of one room or those of the scenes. With the wrong ones the game crashes.
  void expectPreparedRenderer() {
    const auto frame = loop->frame();
    ASSERT_NE(frame.scene != nullptr, frame.walk.has_value());
    ASSERT_EQ(host.scenes, frame.scene != nullptr);
    if (frame.walk) ASSERT_EQ(host.room, loop->run().room().id);
  }

  // One frame of a 60 Hz display. Returns false when the player quits.
  bool frame(u64 duration = GameLoop::stepTime) {
    host.time += duration;
    const bool goesOn = loop->advance();
    if (goesOn) expectPreparedRenderer();
    return goesOn;
  }

  void frames(i32 count) {
    for (i32 index = 0; index < count && !HasFatalFailure(); ++index) ASSERT_TRUE(frame());
  }

  template <std::predicate Condition>
  void framesUntil(Condition condition, i32 limit = 600) {
    for (i32 index = 0; index < limit && !condition() && !HasFatalFailure(); ++index) ASSERT_TRUE(frame());
    ASSERT_TRUE(condition()) << "Nothing happened in " << limit << " frames";
  }

  void tap(const Key& key) {
    loop->press(key);
    ASSERT_TRUE(frame());
  }

  // A direction that the player holds for some frames and then releases.
  void hold(glm::vec2 direction, i32 count = 1) {
    host.held.movement = direction;
    frames(count);
    host.held.movement = {0, 0};
    frames(1);
  }

  // Starts in a room, without the choice of a mask before the mission.
  void play(RoomId start) {
    begin(start);
    if (loop->run().player().choosingMask()) tap(enter);
    framesUntil([&] { return !loop->run().player().choosingMask(); });
  }

  void pause() {
    tap(escape);
    ASSERT_EQ(loop->mode(), GameLoop::Mode::Pause);
    frames(30);
  }

  void choose(PauseChoice choice) {
    for (i32 tries = 0; tries < 4 && loop->pause()->selected() != choice; ++tries) hold({0, 1});
    ASSERT_EQ(loop->pause()->selected(), choice);
    tap(enter);
  }

  // Starts a chapter from the list of the main menu.
  void openChapter(Chapter chapter, bool intro = false) {
    GameProgress progress;
    for (auto& record : progress.chapters) record.cleared = true;
    begin({}, progress);
    frames(30);
    hold({0, 1});
    tap(enter);
    framesUntil([&] { return loop->menu()->chapters() != nullptr; });
    frames(30);
    for (usize tries = 0; tries < playableChapters && loop->menu()->chapter() != chapter; ++tries) hold({1, 0});
    ASSERT_EQ(loop->menu()->chapter(), chapter);
    tap(enter);
    frames(1);
    if (loop->menu()->chapters()->intro() != intro) hold({1, 0});
    ASSERT_EQ(loop->menu()->chapters()->intro(), intro);
    tap(enter);
    framesUntil([&] { return loop->mode() == GameLoop::Mode::Game; });
  }
};

TEST_F(GameLoopTest, MenuSavesTheSettings) {
  begin();
  EXPECT_EQ(loop->mode(), GameLoop::Mode::Menu);
  EXPECT_EQ(loop->music(), Music::HorseSteppin);
  EXPECT_EQ(loop->title(), "OpenHotline");
  EXPECT_TRUE(loop->showsSystemCursor());
  frames(30);
  EXPECT_FALSE(host.saved) << "Nothing has changed yet";
  hold({0, 1});
  hold({0, 1});
  tap(enter);
  ASSERT_EQ(loop->menu()->title()->menu(), TitleScreen::Menu::Options);
  hold({0, 1});
  tap(enter);
  ASSERT_EQ(loop->menu()->title()->menu(), TitleScreen::Menu::Volume);
  hold({-1, 0}, 100);
  ASSERT_TRUE(host.saved);
  EXPECT_NEAR(host.saved->music, 50, 1);
  EXPECT_NEAR(loop->musicVolume(), 0.5F, 0.01F) << "The player hears it at once";

  // The game starts again with what it has saved, and another chapter uses it too.
  const auto settings = *host.saved;
  begin(RoomId::StationEntrance, {}, settings);
  EXPECT_EQ(loop->settings(), settings);
  frames(1);
  EXPECT_NEAR(loop->musicVolume(), loop->run().musicVolume() * 0.5F, 0.01F);
}

TEST_F(GameLoopTest, LogosComeOnlyWhenTheProgramStarts) {
  loop = std::make_unique<GameLoop>(host, rooms, std::nullopt, GameProgress{}, Settings{});
  loop->begin();
  expectPreparedRenderer();
  ASSERT_TRUE(loop->menu()->splash());
  EXPECT_FALSE(loop->music()) << "The music waits for the title";
  framesUntil([&] { return std::ranges::contains(host.played, Sound::Noise); });
  EXPECT_FALSE(std::ranges::contains(host.stopped, Sound::Noise));
  framesUntil([&] { return loop->menu()->title() != nullptr; });
  EXPECT_TRUE(std::ranges::contains(host.stopped, Sound::Noise)) << "The recording is longer than the picture";
  EXPECT_EQ(loop->music(), Music::HorseSteppin);

  frames(30);
  tap(enter);
  framesUntil([&] { return loop->mode() == GameLoop::Mode::Game; });
  pause();
  choose(PauseChoice::Quit);
  framesUntil([&] { return loop->mode() == GameLoop::Mode::Menu; });
  EXPECT_TRUE(loop->menu()->title()) << "The way back from the game has no logos";
}

TEST_F(GameLoopTest, ExitLeavesTheGame) {
  begin();
  frames(30);
  tap(escape);
  framesUntil([&] { return loop->menu()->credits() != nullptr; });
  frames(30);
  bool open = true;
  for (i32 tick = 0; tick < 1'000 && open; ++tick) {
    loop->press(enter);
    open = frame();
  }
  EXPECT_FALSE(open);
}

TEST_F(GameLoopTest, ChapterBeginsWithItsTitleAndThenTheRoom) {
  openChapter(Chapter::Metro);
  ASSERT_TRUE(loop->run().chapterTitle());
  framesUntil([&] { return !loop->run().showsScene(); });
  EXPECT_EQ(host.room, RoomId::StationEntrance);
  EXPECT_TRUE(loop->run().player().choosingMask());
  EXPECT_TRUE(loop->title().starts_with("OpenHotline — "));
}

TEST_F(GameLoopTest, PauseGoesOnFromTheSameMoment) {
  play(RoomId::StationEntrance);
  host.held.movement = {0, -1};
  frames(10);
  // Stops between two steps.
  ASSERT_TRUE(frame(GameLoop::stepTime * 3 / 2));
  const auto before = loop->frame().walk->position();
  const auto elapsed = loop->run().elapsedSteps();
  ASSERT_NE(before, loop->run().player().position()) << "The picture is between two steps";
  loop->press(escape);
  ASSERT_TRUE(frame(0));
  ASSERT_EQ(loop->mode(), GameLoop::Mode::Pause);
  host.held.movement = {0, 0};
  for (i32 tick = 0; tick < 60; ++tick) {
    frames(1);
    ASSERT_EQ(loop->frame().walk->position(), before);
    ASSERT_TRUE(loop->frame().pause);
  }
  EXPECT_EQ(loop->run().elapsedSteps(), elapsed) << "The clock of the mission stands still";
  EXPECT_LT(loop->musicVolume(), loop->run().musicVolume());
  EXPECT_FALSE(loop->confinesMouse());

  tap(escape);
  framesUntil([&] { return loop->mode() == GameLoop::Mode::Game; });
  EXPECT_EQ(loop->run().elapsedSteps(), elapsed);
  EXPECT_LT(glm::distance(loop->frame().walk->position(), before), 0.01F) << "The player must not jump";
  EXPECT_FALSE(loop->frame().pause);
  frames(1);
  EXPECT_EQ(loop->run().elapsedSteps(), elapsed + 1);
}

TEST_F(GameLoopTest, QuittingThePauseOpensTheMenu) {
  play(RoomId::StationEntrance);
  pause();
  choose(PauseChoice::Quit);
  framesUntil([&] { return loop->mode() == GameLoop::Mode::Menu; });
  EXPECT_FALSE(loop->pause());
  EXPECT_EQ(loop->music(), Music::HorseSteppin);
  EXPECT_EQ(loop->sirenVolume(), 0);
}

TEST_F(GameLoopTest, PauseRestartsTheMissionFromItsFirstRoom) {
  play(RoomId::StationEntrance);
  host.request.runTrial = RunTrial::Briefcase;
  frames(1);
  ASSERT_EQ(host.room, RoomId::StationDownstairs);
  pause();
  choose(PauseChoice::Restart);
  EXPECT_EQ(loop->mode(), GameLoop::Mode::Game);
  EXPECT_EQ(host.room, RoomId::StationEntrance);
  EXPECT_LE(loop->run().elapsedSteps(), 1);
}

// Task 1 of the architecture review: the renderer got the room here, and the next frame crashed.
TEST_F(GameLoopTest, PauseRestartsATitle) {
  openChapter(Chapter::Metro);
  ASSERT_TRUE(loop->run().chapterTitle());
  frames(60);
  pause();
  choose(PauseChoice::Restart);
  EXPECT_TRUE(loop->run().chapterTitle());
  frames(60);

  openChapter(Chapter::Safehouse, true);
  ASSERT_TRUE(loop->run().rewind());
  frames(60);
  pause();
  choose(PauseChoice::Restart);
  EXPECT_TRUE(loop->run().rewind());
  frames(60);
}

TEST_F(GameLoopTest, RestartKeyGivesADeadPlayerAnotherTry) {
  play(RoomId::StationEntrance);
  const auto loads = host.loads;
  host.request.aiTrial = AiTrial::MeleeAttack;
  framesUntil([&] { return loop->run().player().dead(); });
  EXPECT_NE(loop->title().find("R"), std::string::npos);
  tap(restartKey);
  EXPECT_FALSE(loop->run().player().dead());
  EXPECT_EQ(host.loads, loads) << "The pictures of the room are still there";

  // The key belongs to the pause menu and to the inspector while they are open.
  framesUntil([&] { return loop->run().player().dead(); });
  pause();
  tap(restartKey);
  EXPECT_TRUE(loop->run().player().dead());
  tap(escape);
  framesUntil([&] { return loop->mode() == GameLoop::Mode::Game; });
  host.inspected.keyboard = true;
  tap(restartKey);
  EXPECT_TRUE(loop->run().player().dead());
}

TEST_F(GameLoopTest, ResultsLeadToTheNextChapter) {
  play(RoomId::BuildingEntrance);
  host.request.runTrial = RunTrial::Score;
  frames(1);
  ASSERT_TRUE(loop->run().results());
  EXPECT_EQ(loop->title(), "OpenHotline — " + std::string(texts().window->results));
  host.held.attackHeld = true;
  for (i32 tick = 0; tick < 4'000 && loop->run().results(); ++tick) {
    if (tick % 7 == 0) loop->press(GameLoop::Button::Left);
    ASSERT_TRUE(frame());
  }
  host.held.attackHeld = false;
  ASSERT_EQ(host.room, RoomId::PizzaShop);
  host.held.movement = {0, 1};
  framesUntil([&] { return loop->run().drive().has_value(); });
  host.held.movement = {0, 0};
  framesUntil([&] { return !loop->run().drive(); });
  EXPECT_EQ(chapterOf(loop->run().room().id), static_cast<Chapter>(static_cast<i32>(chapterOf(RoomId::BuildingEntrance)) + 1));
}

TEST_F(GameLoopTest, GameFallsSilentBehindAnotherApp) {
  play(RoomId::StationEntrance);
  frames(30);
  const auto volume = loop->musicVolume();
  ASSERT_GT(volume, 0);
  EXPECT_FALSE(loop->showsSystemCursor());
  EXPECT_TRUE(loop->confinesMouse());

  host.focus = false;
  host.held.movement = {0, -1};
  host.stopped.clear();
  frames(6);
  EXPECT_LT(loop->musicVolume(), volume);
  EXPECT_GT(loop->musicVolume(), 0) << "It fades and does not stop at once";
  EXPECT_TRUE(std::ranges::contains(host.stopped, Sound::Alarm));
  frames(15);
  EXPECT_EQ(loop->musicVolume(), 0);
  EXPECT_TRUE(loop->showsSystemCursor()) << "The other app needs the cursor";
  EXPECT_FALSE(loop->confinesMouse());
  const auto place = loop->run().player().position();
  frames(10);
  EXPECT_EQ(loop->run().player().position(), place) << "The keys are for the other app";

  host.focus = true;
  frames(20);
  EXPECT_NEAR(loop->musicVolume(), volume, 0.001F);
  EXPECT_NE(loop->run().player().position(), place);
  EXPECT_FALSE(loop->showsSystemCursor());
  EXPECT_TRUE(loop->confinesMouse());
}

TEST_F(GameLoopTest, GameStaysAudibleBehindAnotherAppIfThePlayerWants) {
  begin(RoomId::StationEntrance, {}, {.backgroundSound = true});
  frames(30);
  const auto volume = loop->musicVolume();
  host.focus = false;
  frames(30);
  EXPECT_EQ(loop->musicVolume(), volume);
}

TEST_F(GameLoopTest, InspectorStopsTheRoomAndMakesSingleSteps) {
  play(RoomId::StationEntrance);
  tap(inspectorKey);
  ASSERT_TRUE(host.inspectorVisible());
  host.inspected.paused = true;
  host.held.movement = {0, -1};
  const auto elapsed = loop->run().elapsedSteps();
  frames(30);
  EXPECT_EQ(loop->run().elapsedSteps(), elapsed);
  EXPECT_EQ(loop->frame().walk->position(), loop->run().player().position()) << "The last step, not a moment before it";
  for (i32 step = 1; step <= 3; ++step) {
    host.request.step = true;
    frames(1);
    EXPECT_EQ(loop->run().elapsedSteps(), elapsed + step);
    frames(5);
    EXPECT_EQ(loop->run().elapsedSteps(), elapsed + step);
  }
  // A press during the stop does nothing later.
  loop->press(GameLoop::Button::Left);
  frames(2);
  host.inspected.paused = false;
  frames(1);
  EXPECT_FALSE(loop->run().player().attacking());
  EXPECT_EQ(loop->run().elapsedSteps(), elapsed + 4);

  tap(inspectorKey);
  EXPECT_FALSE(host.inspectorVisible());
  tap(inspectorKey);
  pause();
  choose(PauseChoice::Quit);
  framesUntil([&] { return loop->mode() == GameLoop::Mode::Menu; });
  EXPECT_FALSE(host.inspectorVisible()) << "The menu has nothing to inspect";
}

TEST_F(GameLoopTest, InspectorTakesTheKeysAndTheMouse) {
  play(RoomId::StationEntrance);
  frames(30);
  host.inspected.keyboard = host.inspected.mouse = true;
  host.held.movement = {0, -1};
  const auto place = loop->run().player().position();
  loop->press(GameLoop::Button::Left);
  frames(10);
  EXPECT_EQ(loop->run().player().position(), place);
  EXPECT_FALSE(loop->run().player().attacking());
  EXPECT_TRUE(loop->showsSystemCursor());
}

TEST_F(GameLoopTest, PressCountsWithoutAPointerOnATouchScreen) {
  play(RoomId::StationEntrance);
  frames(30);
  host.held.look.reset();
  loop->press(GameLoop::Button::Left);
  frames(2);
  EXPECT_FALSE(loop->run().player().attacking()) << "The mouse is outside of the picture";
  host.held.assist = true;
  loop->press(GameLoop::Button::Left);
  frames(2);
  EXPECT_TRUE(loop->run().player().attacking());
}

// A player with nothing but a touch screen. The window of the iPad does the same with the fingers that the system reports.
class TouchLoopTest : public GameLoopTest {
protected:
  using Phase = TouchControls::Phase;
  using Button = TouchControls::Button;
  TouchControls controls;

  TouchFacts facts() const { return touchFacts(*loop); }

  void touchFrames(i32 count) {
    for (i32 index = 0; index < count && !HasFatalFailure(); ++index) {
      host.held = {};
      controls.apply(host.held, facts());
      ASSERT_TRUE(frame());
    }
  }

  void finger(u64 id, Phase phase, glm::vec2 place) {
    controls.touch(id, phase, place, facts(), *loop);
    touchFrames(1);
  }

  void tapOn(glm::vec2 place) {
    finger(1, Phase::Down, place);
    finger(1, Phase::Up, place);
  }

  // The third line of the title, Options, on a view of 480 by 270. The title tilts by a few degrees, which moves its
  // middle by less than a pixel.
  static glm::vec2 optionsLine() { return {240, 270.0F / 3 - 12 + 66 + 2 * 20}; }
};

TEST_F(TouchLoopTest, FingersPlayTheGame) {
  play(RoomId::StationEntrance);
  touchFrames(30);
  EXPECT_EQ(facts().stage, TouchStage::Fight);
  EXPECT_FALSE(facts().armed);
  const auto place = loop->run().player().position();
  finger(1, Phase::Down, {60, 200});
  finger(1, Phase::Move, {90, 200});
  touchFrames(20);
  EXPECT_GT(loop->run().player().position().x, place.x + 30);
  finger(1, Phase::Up, {90, 200});

  finger(2, Phase::Down, controls.center(Button::Attack));
  touchFrames(1);
  EXPECT_TRUE(loop->run().player().attacking()) << "Fists hit as the finger lands";
  finger(2, Phase::Up, controls.center(Button::Attack));

  tapOn(controls.center(Button::Back));
  ASSERT_EQ(loop->mode(), GameLoop::Mode::Pause);
  EXPECT_EQ(facts().stage, TouchStage::Pause);
  touchFrames(30);
  tapOn(controls.center(Button::Back));
  framesUntil([&] { return loop->mode() == GameLoop::Mode::Game; });
}

TEST_F(TouchLoopTest, TapsGoOnWithTheMurdererAndLeaveThePlayerAsHeStands) {
  play(RoomId::Homecoming);
  touchFrames(30);
  const glm::vec2 stick{60, 200};
  const auto walkTo = [&](glm::vec2 point) {
    finger(1, Phase::Down, stick);
    for (i32 tick = 0; tick < 400 && glm::distance(loop->run().player().position(), point) > 4 && !loop->run().player().talking(); ++tick) {
      finger(1, Phase::Move, stick + 24.0F * glm::normalize(point - loop->run().player().position()));
    }
    finger(1, Phase::Up, stick);
  };
  for (const auto point : {glm::vec2(550, 60), glm::vec2(550, 122), glm::vec2(352, 122), glm::vec2(336, 230), glm::vec2(336, 296), glm::vec2(265, 296), glm::vec2(265, 200)}) {
    walkTo(point);
  }
  ASSERT_TRUE(loop->run().player().talking()) << "The murderer speaks";
  EXPECT_EQ(facts().stage, TouchStage::Talk);
  const auto facing = loop->run().player().facing();
  for (i32 tap = 0; tap < 20 && loop->run().player().talking(); ++tap) {
    // A tap far from the murderer, where the mouse would turn the player.
    tapOn({400, 220});
    touchFrames(20);
    EXPECT_EQ(loop->run().player().facing(), facing) << "objPlayerMouseHouse is not active, so he does not turn to the finger";
  }
  EXPECT_FALSE(loop->run().player().talking());
  for (i32 tick = 0; tick < 300 && !loop->run().player().dead(); ++tick) touchFrames(1);
  EXPECT_TRUE(loop->run().player().dead());
}

TEST_F(TouchLoopTest, TapGivesADeadPlayerAnotherTry) {
  play(RoomId::StationEntrance);
  host.request.aiTrial = AiTrial::MeleeAttack;
  for (i32 tries = 0; tries < 600 && !loop->run().player().dead(); ++tries) touchFrames(1);
  ASSERT_TRUE(loop->run().player().dead());
  EXPECT_EQ(facts().stage, TouchStage::Dead);
  tapOn({300, 100});
  EXPECT_FALSE(loop->run().player().dead());
}

TEST_F(TouchLoopTest, TitleHasNoWayBackThatWouldCloseTheGame) {
  begin();
  touchFrames(30);
  EXPECT_EQ(facts().stage, TouchStage::Menu);
  EXPECT_FALSE(facts().back);
  // Beside the lines a tap does nothing.
  tapOn({240, 30});
  touchFrames(2);
  ASSERT_EQ(loop->menu()->title()->menu(), TitleScreen::Menu::Main);
  EXPECT_EQ(loop->menu()->title()->line(), 0U);
  // The options: there the way back leads to the first page.
  tapOn(optionsLine());
  touchFrames(2);
  ASSERT_EQ(loop->menu()->title()->menu(), TitleScreen::Menu::Options);
  EXPECT_TRUE(facts().back);
  tapOn(controls.center(Button::Back));
  touchFrames(2);
  EXPECT_EQ(loop->menu()->title()->menu(), TitleScreen::Menu::Main);
}

TEST_F(TouchLoopTest, TapsChooseTheLinesOfTheMenus) {
  begin();
  touchFrames(30);
  // Start game leads to the first mission.
  tapOn({240, 270.0F / 3 - 12 + 66});
  framesUntil([&] { return loop->mode() == GameLoop::Mode::Game; });
  EXPECT_EQ(loop->run().room().id, RoomId::Tutorial);

  // The pause opens with the button, and a tap on its last line leads back to the title.
  tapOn(controls.center(Button::Back));
  ASSERT_EQ(loop->mode(), GameLoop::Mode::Pause);
  EXPECT_EQ(facts().stage, TouchStage::Pause);
  touchFrames(30);
  tapOn({240 - 56 + 20, 135 + 3 * 20});
  ASSERT_EQ(loop->mode(), GameLoop::Mode::Pause) << "The menu fades out first";
  EXPECT_EQ(loop->pause()->selected(), PauseChoice::Quit);
  framesUntil([&] { return loop->mode() == GameLoop::Mode::Menu; });
}

TEST_F(TouchLoopTest, FingerDragsTheChapters) {
  begin();
  touchFrames(30);
  tapOn({240, 270.0F / 3 - 12 + 66 + 20});
  framesUntil([&] { return loop->menu() && loop->menu()->chapters(); });
  const auto* chapters = loop->menu()->chapters();
  EXPECT_FALSE(facts().arrows) << "The row of chapters needs no buttons";
  EXPECT_TRUE(facts().scrolls);
  touchFrames(30);

  // A slow finger pulls the next chapter in and stops.
  finger(1, Phase::Down, {300, 135});
  for (f32 x = 298; x >= 200; x -= 2) finger(1, Phase::Move, {x, 135});
  touchFrames(10);
  EXPECT_EQ(chapters->chapter(), 0U);
  EXPECT_NEAR(chapters->offset(), 94.0F / 480, 1e-4F) << "The row has come as far as the finger since it began to slide";
  finger(1, Phase::Up, {200, 135});
  touchFrames(40);
  EXPECT_EQ(chapters->chapter(), 0U) << "A page that was not pulled far enough goes back";
  EXPECT_EQ(chapters->offset(), 0);
  EXPECT_FALSE(chapters->details()) << "A drag is no tap";

  // A quick one turns the page.
  finger(1, Phase::Down, {300, 135});
  for (f32 x = 285; x >= 240; x -= 15) finger(1, Phase::Move, {x, 135});
  finger(1, Phase::Up, {240, 135});
  touchFrames(40);
  EXPECT_EQ(chapters->chapter(), 1U);
  EXPECT_EQ(chapters->offset(), 0);
  EXPECT_FALSE(chapters->details());

  tapOn({240, 135});
  touchFrames(2);
  EXPECT_TRUE(chapters->details()) << "A tap anywhere confirms";
  EXPECT_FALSE(facts().scrolls) << "The details stay on their chapter";
  // The lines about the story stand right of the middle.
  ASSERT_FALSE(chapters->intro());
  tapOn({260, 135 + 26});
  touchFrames(2);
  EXPECT_TRUE(chapters->intro());
  EXPECT_TRUE(chapters->details());
}

TEST_F(TouchLoopTest, FingerDragsTheMasksAndTapsOne) {
  begin(RoomId::StationEntrance);
  touchFrames(120);
  ASSERT_TRUE(loop->run().player().choosingMask());
  EXPECT_EQ(facts().stage, TouchStage::Talk);
  EXPECT_TRUE(facts().scrolls);
  const auto selected = [&] { return loop->run().player().maskMenu()->selected(); };
  ASSERT_EQ(selected(), richardMask);
  // The chosen mask stands a little below the middle of the view, in the column on the left.
  const glm::vec2 chosen{80, 155};
  const auto facing = loop->run().player().facing();
  finger(1, Phase::Down, chosen);
  touchFrames(30);
  EXPECT_TRUE(loop->run().player().maskMenu()->choosing()) << "A finger that lands on the chosen mask does not put it on";
  for (f32 y = 5; y <= 100; y += 5) {
    finger(1, Phase::Move, chosen - glm::vec2(0, y));
    EXPECT_FALSE(loop->frame().cursor) << "No crosshair follows the finger";
  }
  touchFrames(10);
  EXPECT_EQ(loop->run().player().facing(), facing) << "The player does not turn to the finger behind the menu";
  EXPECT_EQ(selected(), 1) << "The column follows the finger";
  EXPECT_NEAR(loop->run().player().maskMenu()->scroll(), -95, 0.01F) << "As far as the finger has come since it began to slide";
  finger(1, Phase::Up, chosen - glm::vec2(0, 100));
  touchFrames(120);
  EXPECT_TRUE(loop->run().player().maskMenu()->choosing()) << "A drag that began on the chosen mask does not put it on either";
  EXPECT_EQ(selected(), 1);

  // The mask above the chosen one stands 100 pixels higher.
  tapOn(chosen - glm::vec2(0, 100));
  touchFrames(120);
  EXPECT_EQ(selected(), richardMask) << "A tap on another mask chooses it";
  EXPECT_TRUE(loop->run().player().maskMenu()->choosing());
  tapOn({300, 155});
  touchFrames(5);
  EXPECT_TRUE(loop->run().player().maskMenu()->choosing()) << "A tap beside the column does nothing";
  EXPECT_FALSE(loop->frame().cursor);
  EXPECT_EQ(loop->run().player().facing(), facing);
  tapOn(chosen);
  framesUntil([&] { return !loop->run().player().choosingMask(); });
  EXPECT_EQ(loop->run().player().mask(), richardMask) << "A tap on the chosen mask puts it on";
}

// A player with nothing but a gamepad. The app does the same with the events of SDL.
class PadLoopTest : public GameLoopTest {
protected:
  // The number that SDL gives to the gamepad.
  static constexpr u32 padNumber = 3;
  GamepadControls pad;

  TouchFacts facts() const { return touchFacts(*loop); }

  void padFrames(i32 count) {
    for (i32 index = 0; index < count && !HasFatalFailure(); ++index) {
      host.held = {};
      pad.apply(host.held, *loop);
      ASSERT_TRUE(frame());
      pad.follow(facts());
    }
  }

  void button(SDL_GamepadButton button, bool down) {
    SDL_Event event{};
    event.type = down ? SDL_EVENT_GAMEPAD_BUTTON_DOWN : SDL_EVENT_GAMEPAD_BUTTON_UP;
    event.gbutton.which = padNumber;
    event.gbutton.button = static_cast<Uint8>(button);
    EXPECT_TRUE(pad.takeEvent(event, *loop));
  }

  void axis(SDL_GamepadAxis axis, f32 value) {
    SDL_Event event{};
    event.type = SDL_EVENT_GAMEPAD_AXIS_MOTION;
    event.gaxis.which = padNumber;
    event.gaxis.axis = static_cast<Uint8>(axis);
    event.gaxis.value = static_cast<Sint16>(value * 32'767);
    EXPECT_TRUE(pad.takeEvent(event, *loop));
  }

  void push(SDL_GamepadButton which) {
    button(which, true);
    padFrames(2);
    button(which, false);
    padFrames(2);
  }

  void pull(SDL_GamepadAxis trigger) {
    axis(trigger, 1);
    padFrames(2);
    axis(trigger, 0);
    padFrames(2);
  }

  void leftStick(glm::vec2 way) {
    axis(SDL_GAMEPAD_AXIS_LEFTX, way.x);
    axis(SDL_GAMEPAD_AXIS_LEFTY, way.y);
  }

  void rightStick(glm::vec2 way) {
    axis(SDL_GAMEPAD_AXIS_RIGHTX, way.x);
    axis(SDL_GAMEPAD_AXIS_RIGHTY, way.y);
  }

  // Walks with the left stick alone.
  void walkTo(glm::vec2 point) {
    for (i32 tick = 0; tick < 400 && glm::distance(loop->run().player().position(), point) > 4; ++tick) {
      leftStick(glm::normalize(point - loop->run().player().position()));
      padFrames(1);
    }
    leftStick({0, 0});
    ASSERT_LE(glm::distance(loop->run().player().position(), point), 4);
  }

  static f32 turnBetween(f32 first, f32 second) { return std::abs(std::remainder(first - second, 360.0F)); }
};

TEST_F(PadLoopTest, LeftStickAloneAnswersTheTelephoneAtHome) {
  begin(RoomId::Apartment);
  push(SDL_GAMEPAD_BUTTON_DPAD_LEFT);
  // The date has to go first.
  padFrames(300);
  ASSERT_EQ(facts().stage, TouchStage::Fight);
  EXPECT_TRUE(facts().calm);
  const auto& player = loop->run().player();
  const auto facing = player.facing();
  padFrames(60);
  EXPECT_EQ(player.facing(), facing) << "Nothing turns him while both sticks rest";
  EXPECT_FALSE(loop->showsSystemCursor()) << "No arrow lies over the room, although there is no crosshair";

  for (const auto point : {glm::vec2(464, 384), glm::vec2(456, 366), glm::vec2(456, 312), glm::vec2(265, 312), glm::vec2(265, 184), glm::vec2(262, 172)}) walkTo(point);
  EXPECT_LT(turnBetween(player.facing(), 90), 45) << "He looks where he walks, as objPlayerMouseHouse does";
  push(SDL_GAMEPAD_BUTTON_SOUTH);
  EXPECT_TRUE(player.talking()) << "The telephone is in front of him";
  EXPECT_TRUE(findScene<HomeScene>(player.state().scenes)->home.onPhone);
}

TEST_F(PadLoopTest, RightStickTurnsThePlayerAtHomeUntilHeWalks) {
  begin(RoomId::Apartment);
  push(SDL_GAMEPAD_BUTTON_DPAD_LEFT);
  padFrames(300);
  const auto& player = loop->run().player();
  rightStick({0, -1});
  padFrames(30);
  EXPECT_LT(turnBetween(player.facing(), 90), 0.1F) << "The stick points from him, wherever the view rests";
  rightStick({0, 0});
  padFrames(30);
  EXPECT_LT(turnBetween(player.facing(), 90), 0.1F);
  leftStick({-1, 0});
  padFrames(5);
  EXPECT_LT(turnBetween(player.facing(), 180), 0.1F);
}

TEST_F(PadLoopTest, PlayerKeepsHisAimWhileHeWalksInAFight) {
  play(RoomId::StationEntrance);
  push(SDL_GAMEPAD_BUTTON_DPAD_LEFT);
  EXPECT_FALSE(facts().calm);
  rightStick({0, -1});
  padFrames(3);
  rightStick({0, 0});
  leftStick({1, 0});
  padFrames(10);
  EXPECT_LT(turnBetween(loop->run().player().facing(), 90), 0.1F) << "scrXboxPlayerLook of objPlayerMouse";
}

TEST_F(PadLoopTest, RoomPausesWhenTheGamepadThatPlaysIsGone) {
  const auto unplug = [&](u32 which) {
    SDL_Event event{};
    event.type = SDL_EVENT_GAMEPAD_REMOVED;
    event.gdevice.which = which;
    EXPECT_TRUE(pad.takeEvent(event, *loop));
    padFrames(2);
  };
  play(RoomId::StationEntrance);
  unplug(padNumber);
  EXPECT_EQ(loop->mode(), GameLoop::Mode::Game) << "The mouse plays";
  leftStick({0, -1});
  padFrames(5);
  unplug(padNumber + 1);
  EXPECT_EQ(loop->mode(), GameLoop::Mode::Game) << "That one lay on the table";
  unplug(padNumber);
  EXPECT_EQ(loop->mode(), GameLoop::Mode::Pause);
  EXPECT_EQ(host.held.movement, glm::vec2(0)) << "Nobody holds the stick any more";
  unplug(padNumber);
  EXPECT_EQ(loop->mode(), GameLoop::Mode::Pause) << "A second one does not go on with the game";
}

TEST_F(PadLoopTest, ResultsGoOnOrBeginTheMissionAgain) {
  for (const bool again : {true, false}) {
    play(RoomId::BuildingEntrance);
    host.request.runTrial = RunTrial::Score;
    padFrames(1);
    ASSERT_TRUE(loop->run().results());
    for (i32 tries = 0; tries < 400 && !facts().replays; ++tries) push(SDL_GAMEPAD_BUTTON_SOUTH);
    ASSERT_TRUE(facts().replays);
    padFrames(40);
    push(again ? SDL_GAMEPAD_BUTTON_WEST : SDL_GAMEPAD_BUTTON_SOUTH);
    padFrames(60);
    EXPECT_FALSE(loop->run().results());
    EXPECT_EQ(loop->run().room().id == RoomId::PizzaShop, !again);
  }
}

TEST_F(PadLoopTest, TriggersGoOnInTalksAndSkipThem) {
  begin(RoomId::Tutorial);
  const auto& player = loop->run().player();
  framesUntil([&] { return player.talking(); });
  padFrames(30);
  ASSERT_EQ(player.conversation()->page(), 0u);
  pull(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER);
  EXPECT_EQ(player.conversation()->page(), 1u);
  EXPECT_EQ(player.conversation()->shownPage(player.hud().pad()), "This game is controlled with\nthe left and right stick.");
  EXPECT_EQ(player.conversation()->shownPage({}), "This game is controlled with\nyour {move}-keys and MOUSE.") << "The mouse has its own words";
  padFrames(15);
  push(SDL_GAMEPAD_BUTTON_SOUTH);
  EXPECT_EQ(player.conversation()->page(), 2u);
  axis(SDL_GAMEPAD_AXIS_LEFT_TRIGGER, 1);
  padFrames(20);
  EXPECT_TRUE(player.talking()) << "Only a long pull skips the words";
  padFrames(20);
  EXPECT_FALSE(player.talking());
}

TEST_F(GameLoopTest, StepsDoNotDependOnTheDisplay) {
  for (const u64 rate : {30, 60, 144}) {
    SCOPED_TRACE(rate);
    play(RoomId::StationEntrance);
    const auto before = loop->steps();
    for (u64 index = 0; index < 2 * rate; ++index) ASSERT_TRUE(frame(1'000'000'000 / rate));
    EXPECT_NEAR(static_cast<f32>(loop->steps() - before), 120, 1);
  }
  const auto before = loop->steps();
  ASSERT_TRUE(frame(5'000'000'000));
  EXPECT_LE(loop->steps() - before, GameLoop::maxSteps + 1) << "The game must not jump after a long stop";
}

TEST_F(GameLoopTest, PressBetweenTwoStepsIsNotLost) {
  play(RoomId::StationEntrance);
  frames(60);
  loop->press(GameLoop::Button::Left);
  ASSERT_TRUE(frame(GameLoop::stepTime / 4));
  EXPECT_FALSE(loop->run().player().attacking()) << "No step is due yet";
  ASSERT_TRUE(frame());
  EXPECT_TRUE(loop->run().player().attacking());
}

}
}
