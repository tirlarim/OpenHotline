#include "TestSupport.hpp"
#include "scene/FrontEnd.hpp"

namespace openhotline::test {
namespace {

class FrontEndTest : public MetroTest {
protected:
  void SetUp() override {
    MetroTest::SetUp();
    if (!IsSkipped()) art = loadFrontEndArt(rooms);
  }

  // Waits without input until the front end ends or another page has faded in.
  static std::optional<FrontEndChoice> settle(FrontEnd& front, i32 steps = 60) {
    for (i32 tick = 0; tick < steps; ++tick) {
      if (const auto choice = front.step({})) return choice;
    }
    return std::nullopt;
  }

  static constexpr MenuInput confirm{.confirm = true};
  static constexpr MenuInput back{.back = true};
  static constexpr MenuInput down{.direction = {0, 1}};
  static constexpr MenuInput right{.direction = {1, 0}};

  FrontEndArt art;
};

TEST_F(FrontEndTest, StartGameFadesOutWithTheMusic) {
  FrontEnd front(art, {});
  EXPECT_FALSE(settle(front));
  ASSERT_TRUE(front.title());
  EXPECT_EQ(front.title()->selected(), TitleChoice::NewGame);
  EXPECT_EQ(front.volume(), 1);
  front.step(confirm);
  i32 steps = 1;
  while (!front.step({}) && steps < 100) ++steps;
  EXPECT_EQ(steps, 36);
  EXPECT_EQ(front.volume(), 1) << "The next front end starts at full volume";
}

TEST_F(FrontEndTest, ContinueOffersOnlyTheUnlockedChapter) {
  FrontEnd front(art, {.highScore = 16'200, .bestGrade = 9});
  settle(front);
  front.step(down);
  front.step(confirm);
  EXPECT_FALSE(settle(front));
  ASSERT_TRUE(front.chapters());
  EXPECT_EQ(front.volume(), 1);
  EXPECT_FALSE(front.chapters()->locked());

  front.step(right);
  ASSERT_EQ(front.chapters()->chapter(), 1u);
  EXPECT_TRUE(front.chapters()->locked());
  front.step(confirm);
  EXPECT_TRUE(front.chapters()->details());
  front.step({});
  front.step(confirm);
  EXPECT_FALSE(settle(front)) << "A locked chapter does not start";
  ASSERT_TRUE(front.chapters());
  front.step(back);
  EXPECT_FALSE(front.chapters()->details());

  front.step({.direction = {-1, 0}});
  ASSERT_EQ(front.chapters()->chapter(), 0u);
  front.step(confirm);
  front.step(confirm);
  EXPECT_EQ(settle(front), FrontEndChoice::Chapter);
}

TEST_F(FrontEndTest, ChapterCanStartWithItsStory) {
  FrontEnd front(art, {});
  settle(front);
  front.step(down);
  front.step(confirm);
  settle(front);
  front.step(confirm);
  front.step(right);
  ASSERT_TRUE(front.chapters()->intro());
  EXPECT_EQ(front.chapters()->chapter(), 0u) << "The details stay on their chapter";
  front.step(confirm);
  EXPECT_EQ(settle(front), FrontEndChoice::ChapterWithIntro);
}

TEST_F(FrontEndTest, EscapeReturnsToTheTitleAndThenToTheCredits) {
  FrontEnd front(art, {});
  settle(front);
  front.step(down);
  front.step(confirm);
  settle(front);
  ASSERT_TRUE(front.chapters());
  front.step(back);
  EXPECT_FALSE(settle(front));
  ASSERT_TRUE(front.title());
  EXPECT_EQ(front.title()->selected(), TitleChoice::Continue);
  front.step(back);
  EXPECT_FALSE(settle(front));
  ASSERT_TRUE(front.credits());

  FrontEnd skipped = front;
  skipped.step(back);
  EXPECT_EQ(settle(skipped), FrontEndChoice::Quit) << "A key skips the credits";

  i32 steps = 0;
  auto choice = front.step({});
  while (!choice && steps < 2'000) {
    choice = front.step({});
    ++steps;
  }
  EXPECT_EQ(choice, FrontEndChoice::Quit);
  EXPECT_GT(steps, 9 * 80) << "All musicians appear";
}

TEST_F(FrontEndTest, ScenesFillWideWindows) {
  for (const f32 width : {480.0F, 900.5F}) {
    FrontEnd front(art, {.rasmus = true});
    settle(front);
    const auto scene = front.scene(1, width);
    EXPECT_GE(static_cast<f32>(scene.camera.width), width);
    EXPECT_EQ(scene.camera.height, 270);
    EXPECT_TRUE(std::ranges::any_of(scene.draws, [](const SpriteDraw& draw) { return draw.additive; })) << "The palms glow";
  }
}

TEST_F(MetroTest, AnotherMissionStartsFromItsFirstRoom) {
  WalkRun run(rooms / "rmAlley.room.gmx");
  run.startWithMaskMenu();
  run.startMission(rooms / "rmTrainstationEntrance.room.gmx");
  EXPECT_EQ(run.room().id, RoomId::StationEntrance);
  EXPECT_TRUE(run.player().choosingMask());
  EXPECT_FALSE(run.trial());
}

}
}
