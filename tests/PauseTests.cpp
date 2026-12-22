#include "TestSupport.hpp"
#include "gmx/RoomFile.hpp"
#include "scene/PauseMenu.hpp"

namespace oh::test {
namespace {

// Steps the menu without input and returns the first choice that it carries out.
std::optional<PauseChoice> settle(PauseMenu& menu, i32 steps) {
  for (i32 tick = 0; tick < steps; ++tick) {
    if (const auto choice = menu.step({})) return choice;
  }
  return std::nullopt;
}

TEST(PauseMenuTest, ResumesAfterTheMenuHasLeft) {
  for (const bool key : {false, true}) {
    PauseMenu menu;
    EXPECT_FALSE(settle(menu, 60));
    EXPECT_FLOAT_EQ(menu.volume(), 0.5F);
    EXPECT_FALSE(menu.step({.confirm = !key, .back = key}));
    i32 closing = 1;
    while (menu.step({}) != PauseChoice::Resume && closing < 100) ++closing;
    EXPECT_NEAR(closing, 20, 1);
    EXPECT_NEAR(menu.volume(), 1, 0.001F);
    EXPECT_EQ(menu.picture().tint, glm::vec3(1));
  }
}

TEST(PauseMenuTest, SelectsOneChoicePerPress) {
  PauseMenu menu;
  for (i32 tick = 0; tick < 5; ++tick) menu.step({.vertical = 1});
  EXPECT_EQ(menu.selected(), PauseChoice::Resume) << "The player held the key when the game stopped";
  menu.step({});
  for (i32 tick = 0; tick < 5; ++tick) menu.step({.vertical = 1});
  EXPECT_EQ(menu.selected(), PauseChoice::Restart);
  menu.step({.vertical = -1});
  EXPECT_EQ(menu.selected(), PauseChoice::Resume);
  menu.step({});
  menu.step({.vertical = -1});
  EXPECT_EQ(menu.selected(), PauseChoice::Quit);
  menu.step({.vertical = 1});
  EXPECT_EQ(menu.selected(), PauseChoice::Resume);
}

TEST(PauseMenuTest, RestartsAtOnceAndQuitsAfterTheFade) {
  PauseMenu restart;
  restart.step({});
  restart.step({.vertical = 1});
  EXPECT_EQ(restart.step({.confirm = true}), PauseChoice::Restart);

  PauseMenu quit;
  quit.step({});
  quit.step({.vertical = -1});
  EXPECT_FALSE(quit.step({.confirm = true}));
  quit.step({.back = true});
  EXPECT_EQ(settle(quit, 60), PauseChoice::Quit) << "Nothing stops the fade";
  EXPECT_EQ(quit.volume(), 0);
}

TEST_F(GameTest, PauseMenuFillsEveryWindowShape) {
  const auto art = loadPauseArt(rooms);
  for (const glm::vec2 view : {glm::vec2{480, 270}, glm::vec2{900.4F, 270}, glm::vec2{480, 600}}) {
    PauseMenu menu;
    EXPECT_FALSE(settle(menu, 30));
    const auto scene = menu.scene(art, view);
    EXPECT_EQ(scene.clearColor, 0u) << "The frozen game shows through";
    EXPECT_GE(static_cast<f32>(scene.camera.width), view.x);
    EXPECT_GE(static_cast<f32>(scene.camera.height), view.y);
    const auto letters = [&](const Font& font) {
      return std::ranges::any_of(scene.draws, [&](const SpriteDraw& draw) { return draw.texture == font.texture; });
    };
    EXPECT_TRUE(letters(art.title));
    EXPECT_TRUE(letters(art.menu));
  }
}

TEST_F(GameTest, RestartFromThePauseBeginsTheMissionAgain) {
  GameRun run(rooms / "rmTrainstationEntrance.room");
  run.startWithMaskMenu();
  startTrial(run, RunTrial::Car);
  bool alley = false;
  for (i32 tick = 0; tick < 400 && !alley; ++tick) alley = run.step({.movement = {0, 1}});
  ASSERT_EQ(run.room().id, RoomId::Alley);
  run.restartMission();
  EXPECT_EQ(run.room().id, RoomId::StationEntrance);
  EXPECT_TRUE(run.player().choosingMask());
  EXPECT_FALSE(run.trial());
  EXPECT_EQ(run.elapsedSteps(), 0);
}

// The title belongs to the new chapter. The mission before it is over.
TEST_F(GameTest, RestartDuringTheTitleShowsItAgain) {
  GameRun run(rooms / "rmTrainstationEntrance.room");
  run.startWithMaskMenu();
  run.startChapter(Chapter::Deadline);
  for (i32 tick = 0; tick < 100; ++tick) run.step({});
  run.restartMission();
  ASSERT_TRUE(run.chapterTitle());
  for (i32 tick = 0; tick < 2'000 && run.chapterTitle(); ++tick) run.step({.attackPressed = tick % 2 == 0});
  EXPECT_EQ(run.room().id, RoomId::OfficeEntrance);
}

FoundLetters found(std::initializer_list<usize> letters) {
  FoundLetters result;
  for (const auto letter : letters) result.set(letter);
  return result;
}

// Drags one letter with the mouse and lets it go.
void drag(LetterPuzzle& puzzle, usize letter, glm::vec2 target) {
  const auto start = puzzle.letters().at(letter).position;
  puzzle.step({.pointer = start, .pressed = true, .held = true});
  puzzle.step({.pointer = (start + target) * 0.5F, .held = true});
  puzzle.step({.pointer = target, .held = true});
  puzzle.step({.pointer = target});
}

TEST(LetterPuzzleTest, LettersFitOnlyTheirOwnPlaces) {
  LetterPuzzle puzzle(found({13}));
  ASSERT_EQ(puzzle.letters().size(), 1u);
  drag(puzzle, 0, LetterPuzzle::place(2) + glm::vec2(5, 4));
  ASSERT_EQ(puzzle.letters().size(), 1u);
  EXPECT_EQ(puzzle.letters().front().position, LetterPuzzle::place(2)) << "A wrong letter lies in the place but stays loose";
  EXPECT_TRUE(puzzle.placed().none());
  drag(puzzle, 0, LetterPuzzle::place(5) + glm::vec2(0, 60));
  EXPECT_TRUE(puzzle.placed().none());
  drag(puzzle, 0, LetterPuzzle::place(13) + glm::vec2(-6, 8));
  EXPECT_TRUE(puzzle.letters().empty());
  EXPECT_EQ(puzzle.placed(), found({13}));
}

TEST(LetterPuzzleTest, EqualLettersFitBothPlacesButNotTheSameOne) {
  LetterPuzzle puzzle(found({2, 15}));
  drag(puzzle, 1, LetterPuzzle::place(2));
  EXPECT_EQ(puzzle.placed(), found({2}));
  drag(puzzle, 0, LetterPuzzle::place(2));
  EXPECT_EQ(puzzle.letters().size(), 1u);
  drag(puzzle, 0, LetterPuzzle::place(15));
  EXPECT_EQ(puzzle.placed(), found({2, 15}));
}

TEST_F(GameTest, EveryLetterOfTheSentenceHidesInSomeRoom) {
  // The sentence glows only when all of them are found, so each one needs a room.
  FoundLetters hidden;
  for (const auto& path : std::filesystem::directory_iterator(rooms)) {
    const gmx::RoomFile room(path.path());
    for (const auto* placement : *room.data().objects()) {
      if (placement->object()->string_view() != "objToken") continue;
      ASSERT_LT(static_cast<usize>(placement->letter()), letterCount) << path.path().filename();
      hidden.set(static_cast<usize>(placement->letter()));
    }
  }
  EXPECT_TRUE(hidden.all()) << hidden.to_string();
}

TEST(LetterPuzzleTest, AllLettersCompleteTheSentence) {
  LetterPuzzle puzzle(FoundLetters{}.set());
  for (usize letter = 0; letter < letterCount; ++letter) {
    // Take the letters from the top, where no other one covers them.
    const auto top = puzzle.letters().size() - 1;
    drag(puzzle, top, LetterPuzzle::place(letterCount - 1 - letter));
  }
  EXPECT_TRUE(puzzle.placed().all());
}

TEST(LetterPuzzleTest, SolvedSentenceWritesItselfAgain) {
  LetterPuzzle puzzle(FoundLetters{}.set(), true);
  EXPECT_TRUE(puzzle.letters().empty());
  usize written = 0;
  for (i32 tick = 0; tick < 200 && !puzzle.solved(); ++tick) {
    puzzle.step({});
    written += puzzle.writes();
  }
  EXPECT_TRUE(puzzle.solved());
  EXPECT_EQ(written, letterCount);
  puzzle.step({});
  EXPECT_FALSE(puzzle.writes());
}

TEST(PauseMenuTest, MenuRemembersTheSolvedPuzzle) {
  PauseMenu menu(FoundLetters{}.set());
  const auto step = [&](glm::vec2 pointer, bool pressed, bool held) { menu.step({.pointer = pointer, .pressed = pressed, .held = held}); };
  settle(menu, 30);
  menu.step({.vertical = 1});
  menu.step({.confirm = true});
  settle(menu, 30);
  ASSERT_TRUE(menu.puzzle());
  while (!menu.puzzle()->letters().empty()) {
    EXPECT_FALSE(menu.solved());
    const auto place = LetterPuzzle::place(menu.puzzle()->letters().size() - 1);
    const auto letter = menu.puzzle()->letters().back().position;
    step(letter, true, true);
    step(place, false, true);
    step(place, false, false);
  }
  EXPECT_TRUE(menu.solved());
  menu.step({.back = true});
  settle(menu, 60);
  menu.step({.confirm = true});
  settle(menu, 30);
  ASSERT_TRUE(menu.puzzle());
  EXPECT_TRUE(menu.puzzle()->letters().empty()) << "The letters are not loose any more";
}

TEST(PauseMenuTest, PuzzleNeedsALetterAndReturnsToTheMenu) {
  PauseMenu empty;
  empty.step({});
  empty.step({.vertical = 1});
  EXPECT_EQ(empty.selected(), PauseChoice::Restart) << "The gray choice is skipped";

  PauseMenu menu(found({13}));
  EXPECT_FALSE(settle(menu, 30));
  menu.step({.vertical = 1});
  ASSERT_EQ(menu.selected(), PauseChoice::Puzzle);
  EXPECT_FALSE(menu.step({.confirm = true}));
  EXPECT_FALSE(settle(menu, 30));
  ASSERT_TRUE(menu.puzzle());
  EXPECT_EQ(menu.puzzle()->letters().size(), 1u);
  EXPECT_FALSE(menu.step({.confirm = true, .pointer = glm::vec2(0, 0), .pressed = true, .held = true}));
  menu.step({.back = true});
  EXPECT_FALSE(settle(menu, 60));
  EXPECT_FALSE(menu.puzzle());
  menu.step({.back = true});
  EXPECT_EQ(settle(menu, 30), PauseChoice::Resume);
}

}
}
