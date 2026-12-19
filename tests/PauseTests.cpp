#include "TestSupport.hpp"
#include "scene/PauseMenu.hpp"

namespace openhotline::test {
namespace {

// Steps the menu without input and returns the first choice that it carries out.
std::optional<PauseChoice> settle(PauseMenu& menu, i32 steps) {
  for (i32 tick = 0; tick < steps; ++tick) {
    if (const auto choice = menu.step(0, false, false)) return choice;
  }
  return std::nullopt;
}

TEST(PauseMenuTest, ResumesAfterTheMenuHasLeft) {
  for (const bool key : {false, true}) {
    PauseMenu menu;
    EXPECT_FALSE(settle(menu, 60));
    EXPECT_FLOAT_EQ(menu.volume(), 0.5F);
    EXPECT_FALSE(menu.step(0, !key, key));
    i32 closing = 1;
    while (menu.step(0, false, false) != PauseChoice::Resume && closing < 100) ++closing;
    EXPECT_NEAR(closing, 20, 1);
    EXPECT_NEAR(menu.volume(), 1, 0.001F);
    EXPECT_EQ(menu.picture().tint, glm::vec3(1));
  }
}

TEST(PauseMenuTest, SelectsOneChoicePerPress) {
  PauseMenu menu;
  for (i32 tick = 0; tick < 5; ++tick) menu.step(1, false, false);
  EXPECT_EQ(menu.selected(), PauseChoice::Resume) << "The player held the key when the game stopped";
  menu.step(0, false, false);
  for (i32 tick = 0; tick < 5; ++tick) menu.step(1, false, false);
  EXPECT_EQ(menu.selected(), PauseChoice::Restart);
  menu.step(-1, false, false);
  EXPECT_EQ(menu.selected(), PauseChoice::Resume);
  menu.step(0, false, false);
  menu.step(-1, false, false);
  EXPECT_EQ(menu.selected(), PauseChoice::Quit);
  menu.step(1, false, false);
  EXPECT_EQ(menu.selected(), PauseChoice::Resume);
}

TEST(PauseMenuTest, RestartsAtOnceAndQuitsAfterTheFade) {
  PauseMenu restart;
  restart.step(0, false, false);
  restart.step(1, false, false);
  EXPECT_EQ(restart.step(0, true, false), PauseChoice::Restart);

  PauseMenu quit;
  quit.step(0, false, false);
  quit.step(-1, false, false);
  EXPECT_FALSE(quit.step(0, true, false));
  quit.step(0, false, true);
  EXPECT_EQ(settle(quit, 60), PauseChoice::Quit) << "Nothing stops the fade";
  EXPECT_EQ(quit.volume(), 0);
}

TEST_F(MetroTest, PauseMenuFillsEveryWindowShape) {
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

TEST_F(MetroTest, RestartFromThePauseBeginsTheMissionAgain) {
  WalkRun run(rooms / "rmTrainstationEntrance.room.gmx");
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

}
}
