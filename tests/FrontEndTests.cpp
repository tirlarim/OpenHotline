#include "TestSupport.hpp"
#include "scene/ChapterTitle.hpp"
#include "scene/CityDrive.hpp"
#include "scene/FrontEnd.hpp"
#include "scene/Palette.hpp"
#include "scene/WalkHome.hpp"

namespace oh::test {
namespace {

class FrontEndTest : public GameTest {
protected:
  void SetUp() override {
    GameTest::SetUp();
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

TEST_F(FrontEndTest, LogosLeadToTheTitle) {
  FrontEnd front(art, {}, {}, FrontEnd::Start::Splash);
  ASSERT_TRUE(front.splash());
  i32 publisher = 0;
  for (; front.splash()->logo() == SplashScreen::Logo::Publisher && publisher < 1'000; ++publisher) {
    front.step({});
    EXPECT_TRUE(front.sounds().empty());
  }
  // objDevolver: alarm[0]=110, 18 steps until the picture is black, and one to change the room.
  EXPECT_EQ(publisher, 128);

  std::vector<std::pair<i32, Sound>> heard;
  i32 studio = 0;
  while (front.splash() && studio < 1'000) {
    EXPECT_FALSE(front.step({}));
    ++studio;
    for (const auto sound : front.sounds()) heard.emplace_back(studio, sound);
  }
  EXPECT_EQ(studio, 185);
  const std::vector<std::pair<i32, Sound>> expected{
      {16, Sound::Splash}, {16, Sound::IntroShells}, {45, Sound::IntroWave}, {51, Sound::IntroLogo}, {164, Sound::Noise}};
  EXPECT_EQ(heard, expected);
  ASSERT_TRUE(front.title());
  EXPECT_EQ(front.title()->line(), 0u);
}

TEST_F(FrontEndTest, EachPressSkipsOneLogo) {
  for (const auto& press : {confirm, back}) {
    FrontEnd front(art, {}, {}, FrontEnd::Start::Splash);
    settle(front, 50);
    front.step(press);
    settle(front, 20);
    ASSERT_TRUE(front.splash());
    EXPECT_EQ(front.splash()->logo(), SplashScreen::Logo::Studio);
    front.step(press);
    ASSERT_TRUE(front.title()) << "The press does not reach the menu";
    settle(front);
    EXPECT_EQ(front.title()->menu(), TitleScreen::Menu::Main);
    EXPECT_TRUE(front.title());
  }
}

TEST_F(FrontEndTest, LogosFillEveryWindow) {
  for (const f32 width : {480.0F, 900.5F}) {
    FrontEnd front(art, {}, {}, FrontEnd::Start::Splash);
    while (front.splash()) {
      const auto scene = front.scene(0.5F, {width, 270});
      ASSERT_FALSE(scene.draws.empty());
      const auto& backdrop = scene.draws.front();
      EXPECT_EQ(backdrop.position, glm::vec2(0, 0));
      EXPECT_EQ(backdrop.scale, glm::vec2(scene.camera.width, scene.camera.height));
      front.step({});
    }
  }
}

// GMX has black bars above and below the logos and the title. The port fills the whole screen there.
TEST_F(FrontEndTest, LogosAndTitleHaveNoBars) {
  constexpr glm::vec2 view{480, 270};
  const auto expectNoBars = [&](const GmxScene& scene) {
    for (const auto& draw : scene.draws) {
      const bool strip = draw.rotation == 0 && draw.position.x <= 0 && draw.position.x + draw.scale.x >= view.x && draw.scale.y < view.y;
      const bool edge = draw.position.y <= 0 || draw.position.y + draw.scale.y >= view.y;
      EXPECT_FALSE(draw.color == gm::pack(gm::black) && draw.source.height == 1 && strip && edge) << "A black bar lies at y " << draw.position.y;
    }
  };
  FrontEnd front(art, {}, {}, FrontEnd::Start::Splash);
  for (i32 tick = 0; front.splash() && tick < 1'000; ++tick) {
    expectNoBars(front.scene(0.5F, view));
    front.step({});
  }
  ASSERT_TRUE(front.title());
  settle(front);
  expectNoBars(front.scene(1, view));
}

TEST_F(FrontEndTest, StartGameFadesOutWithTheMusic) {
  FrontEnd front(art, {});
  EXPECT_FALSE(settle(front));
  ASSERT_TRUE(front.title());
  EXPECT_EQ(front.title()->line(), 0u);
  EXPECT_EQ(front.volume(), 1);
  front.step(confirm);
  i32 steps = 1;
  while (!front.step({}) && steps < 100) ++steps;
  EXPECT_EQ(steps, 36);
  EXPECT_EQ(front.volume(), 1) << "The next front end starts at full volume";
}

TEST_F(FrontEndTest, ContinueOffersOnlyTheUnlockedChapter) {
  FrontEnd front(art, {.chapters = {{{16'200, 9}}}});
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

// A finger on the row of chapters, in a view that is 480 pixels wide. It tells every step how far it has slid.
class ChapterRowTest : public testing::Test {
protected:
  ChapterScreen screen{GameProgress{}};

  void drag(f32 x) { screen.step({.drag = glm::vec2(x, 0)}); }
  // The finger slides on from a place to another one, this far in each step, and rests there for a moment if it is slow.
  void slide(f32 from, f32 to, f32 speed) {
    for (auto x = from; (to - x) * (to - from) > 0; x += to > from ? speed : -speed) drag(x);
    drag(to);
  }
  void rest(f32 at) {
    for (i32 step = 0; step < 10; ++step) drag(at);
  }
  // The finger leaves. Returns the steps until the row stands still, and checks that it only comes nearer to its chapter.
  i32 letGo() {
    i32 steps = 0;
    screen.step({});
    for (auto last = std::abs(screen.offset()); screen.offset() != 0 && steps < 100; ++steps) {
      const auto side = screen.offset() > 0;
      screen.step({});
      EXPECT_LE(std::abs(screen.offset()), last) << "step " << steps;
      EXPECT_TRUE(screen.offset() == 0 || (screen.offset() > 0) == side) << "The row swings past its chapter in step " << steps;
      last = std::abs(screen.offset());
    }
    return steps;
  }
};

TEST_F(ChapterRowTest, RowFollowsTheFinger) {
  drag(0);
  EXPECT_EQ(screen.offset(), 0);
  drag(-48);
  EXPECT_FLOAT_EQ(screen.offset(), 0.1F) << "A finger that drags to the left pulls the next chapter in by as much";
  drag(-192);
  EXPECT_FLOAT_EQ(screen.offset(), 0.4F);
  EXPECT_EQ(screen.chapter(), 0U);
  drag(-264);
  EXPECT_EQ(screen.chapter(), 1U) << "The chapter that is nearer to the middle is the chosen one";
  EXPECT_NEAR(screen.offset(), -0.45F, 1e-5F) << "The row stays where it is under the finger";
  drag(-480);
  EXPECT_EQ(screen.chapter(), 1U);
  EXPECT_NEAR(screen.offset(), 0, 1e-5F);
  drag(-960);
  EXPECT_EQ(screen.chapter(), 2U) << "A finger that goes on drags more chapters";
  drag(-800);
  EXPECT_NEAR(screen.offset(), -1.0F / 3, 1e-5F) << "And back";
  EXPECT_FALSE(screen.details()) << "A drag confirms nothing";
}

TEST_F(ChapterRowTest, RowComesToRestOnTheNearestChapter) {
  slide(0, -200, 2);
  rest(-200);
  EXPECT_EQ(screen.chapter(), 0U);
  EXPECT_LT(letGo(), 30) << "Less than half a page takes less than half a second";
  EXPECT_EQ(screen.chapter(), 0U) << "A page that was not pulled far enough goes back";

  slide(0, -280, 2);
  rest(-280);
  EXPECT_EQ(screen.chapter(), 1U);
  EXPECT_LT(letGo(), 30);
  EXPECT_EQ(screen.chapter(), 1U);

  // The next finger begins at zero again.
  slide(0, 280, 2);
  rest(280);
  letGo();
  EXPECT_EQ(screen.chapter(), 0U) << "To the right comes the chapter before";
}

TEST_F(ChapterRowTest, QuickFingerTurnsOnePage) {
  slide(0, -40, 10);
  EXPECT_EQ(screen.chapter(), 0U);
  EXPECT_LT(letGo(), 30);
  EXPECT_EQ(screen.chapter(), 1U) << "A flick turns the page that it has begun to pull in";

  slide(0, 60, 20);
  letGo();
  EXPECT_EQ(screen.chapter(), 0U);
  slide(0, 60, 20);
  letGo();
  EXPECT_EQ(screen.chapter(), chapterCount - 1) << "The row is a ring";
  slide(0, -300, 60);
  letGo();
  EXPECT_EQ(screen.chapter(), 0U) << "A flick that has crossed the middle turns no second page";

  // The finger pulls the next chapter in and flicks it back out.
  slide(0, -150, 2);
  slide(-150, -110, 10);
  screen.step({});
  EXPECT_EQ(screen.chapter(), 0U) << "A flick back keeps the chapter";
  for (i32 step = 0; step < 60; ++step) screen.step({});
  EXPECT_EQ(screen.chapter(), 0U);
  EXPECT_EQ(screen.offset(), 0);
}

TEST_F(ChapterRowTest, NextFingerCatchesTheMovingRow) {
  // Where the row stands, in pages from the first chapter.
  const auto place = [&] { return static_cast<f32>(screen.chapter()) + screen.offset(); };
  slide(0, -40, 10);
  screen.step({});
  screen.step({});
  ASSERT_EQ(screen.chapter(), 1U) << "The quick finger has chosen the next chapter";
  const auto early = place();
  ASSERT_LT(early, 0.5F) << "The row has most of the page to go";
  drag(0);
  EXPECT_NEAR(place(), early, 1e-5F) << "It stops under the finger without a jump";
  EXPECT_EQ(screen.chapter(), 0U) << "Under a finger the nearest chapter is the chosen one";
  rest(0);
  EXPECT_NEAR(place(), early, 1e-5F);
  letGo();
  EXPECT_EQ(screen.chapter(), 0U);

  slide(0, -40, 10);
  for (i32 step = 0; step < 6; ++step) screen.step({});
  const auto late = place();
  ASSERT_GT(late, 0.5F);
  ASSERT_LT(late, 1);
  drag(0);
  EXPECT_NEAR(place(), late, 1e-5F);
  rest(0);
  letGo();
  EXPECT_EQ(screen.chapter(), 1U);
}

TEST_F(ChapterRowTest, KeysTurnThePagesAtOnce) {
  slide(0, -100, 2);
  screen.step({.direction = {1, 0}, .drag = glm::vec2(-100, 0)});
  EXPECT_EQ(screen.chapter(), 1U);
  EXPECT_EQ(screen.offset(), 0) << "A key leaves nothing between two chapters";
  screen.step({.direction = {1, 0}});
  screen.step({});
  screen.step({.direction = {-1, 0}});
  EXPECT_EQ(screen.chapter(), 0U);
  screen.step({});
  screen.step({.direction = {-1, 0}});
  EXPECT_EQ(screen.chapter(), chapterCount - 1);
}

TEST_F(ChapterRowTest, DetailsStayOnTheirChapter) {
  screen.step({.click = glm::vec2(0, 60)});
  ASSERT_TRUE(screen.details());
  slide(0, -300, 20);
  EXPECT_EQ(screen.chapter(), 0U);
  EXPECT_EQ(screen.offset(), 0);
  screen.step({});

  // A tap on the lines about the story says whether the chapter starts with it. They stand right of the middle.
  screen.step({.click = glm::vec2(20, 26)});
  EXPECT_TRUE(screen.intro());
  screen.step({.click = glm::vec2(150, 14)});
  EXPECT_FALSE(screen.intro());
  EXPECT_TRUE(screen.details());
  EXPECT_EQ(screen.step({.click = glm::vec2(20, 60)}), ChapterScreen::Choice::Play) << "A tap anywhere else plays the chapter";
}

TEST_F(FrontEndTest, NextChapterComesInBesideTheChosenOne) {
  ChapterScreen screen{GameProgress{}};
  const glm::vec2 view{480, 270};
  // The lowest layer of the building of a chapter, if the picture shows it.
  const auto building = [&](usize chapter, f32 amount = 1) -> std::optional<f32> {
    std::vector<SpriteDraw> draws;
    screen.append(draws, art.chapters, view, amount);
    const auto& texture = art.chapters.maps[chapter].front().texture;
    const auto found = std::ranges::find_if(draws, [&](const SpriteDraw& draw) { return draw.texture == texture && draw.color != 0xff000000; });
    return found == draws.end() ? std::nullopt : std::optional(found->position.x);
  };
  const auto layers = [&](usize chapter) {
    std::vector<SpriteDraw> draws;
    screen.append(draws, art.chapters, view, 1);
    const auto& map = art.chapters.maps[chapter];
    return std::ranges::count_if(draws, [&](const SpriteDraw& draw) {
      return draw.color != 0xff000000 && std::ranges::any_of(map, [&](const SpriteDraw& layer) { return layer.texture == draw.texture; });
    });
  };
  screen.step({});
  EXPECT_EQ(building(0), 240);
  EXPECT_FALSE(building(1)) << "A chapter at rest has the view to itself";
  EXPECT_FALSE(building(chapterCount - 1));

  screen.step({.drag = glm::vec2(0, 0)});
  screen.step({.drag = glm::vec2(-120, 0)});
  EXPECT_EQ(building(0), 120);
  EXPECT_EQ(building(1), 600) << "The next chapter stands a view further to the right";
  EXPECT_FALSE(building(chapterCount - 1));
  EXPECT_EQ(building(0, 0.5F), 180) << "The frames between two steps move with the finger";
  EXPECT_EQ(building(1, 0.5F), 660);
  // The first building has just begun to grow, and the one that comes in is complete.
  EXPECT_LT(layers(0), 4);
  EXPECT_EQ(layers(1), 8);

  screen.step({.drag = glm::vec2(-360, 0)});
  ASSERT_EQ(screen.chapter(), 1U);
  EXPECT_EQ(building(0), -120);
  EXPECT_EQ(building(1), 360);
  EXPECT_EQ(building(0, 0.5F), 0) << "The chapter that the finger drags across the middle does not jump";
  EXPECT_LT(layers(0), 4) << "And it keeps its building";
  EXPECT_EQ(layers(1), 8);

  screen.step({.drag = glm::vec2(-600, 0)});
  EXPECT_FALSE(building(0));
  EXPECT_EQ(building(1), 120);
  EXPECT_EQ(building(2), 600);
}

TEST_F(FrontEndTest, NamesOfTheMusiciansFitIntoTheView) {
  const auto names = nameLines(art.credits.bands);
  ASSERT_EQ(names.size(), 9u);
  for (const auto& name : names) expectFits(art.credits.names, name);
  EXPECT_FALSE(names.front().starts_with("& "));
  EXPECT_TRUE(names.back().starts_with("& "));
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
  EXPECT_EQ(front.title()->line(), 1u);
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

TEST_F(FrontEndTest, TitleHasNoWayOutWhereTheSystemEndsTheGame) {
  // On iPadOS the player leaves through the home screen. A game that ends itself only turns the screen black.
  FrontEnd front(art, {}, {}, FrontEnd::Start::Title, false);
  settle(front);
  ASSERT_TRUE(front.title());
  EXPECT_EQ(front.title()->lines(front.settings()).size(), 3u) << "The title has no Exit from its first step";
  for (i32 line = 0; line < 3; ++line) {
    front.step(down);
    settle(front, 20);
  }
  EXPECT_EQ(front.title()->line(), 0u) << "Three lines and no Exit after Options";
  front.step(back);
  for (i32 tick = 0; tick < 60; ++tick) EXPECT_FALSE(front.step({}));
  EXPECT_TRUE(front.title()) << "The way back leads nowhere from the title";
}

TEST_F(FrontEndTest, TitleShowsNoExitWhileItFadesOut) {
  // The page that fades takes no more orders, but it is still the same device.
  FrontEnd front(art, {}, {}, FrontEnd::Start::Splash, false);
  for (i32 tick = 0; tick < 2'000 && !front.title(); ++tick) front.step(confirm);
  ASSERT_TRUE(front.title());
  settle(front);
  front.step(down);
  front.step({});
  front.step(confirm);
  for (i32 tick = 0; tick < 60 && front.title(); ++tick) {
    ASSERT_EQ(front.title()->lines(front.settings()).size(), 3u) << "Step " << tick << " of the fade";
    front.step({});
  }
  ASSERT_TRUE(front.chapters());
  front.step(back);
  while (!front.title()) front.step({});
  EXPECT_EQ(front.title()->lines(front.settings()).size(), 3u) << "The title that comes back has no Exit either";
}

TEST_F(FrontEndTest, OptionsOfATouchScreenKeepTheirLinesWhileTheyFadeOut) {
  FrontEnd front(art, {});
  const MenuInput idle{.touch = true};
  const auto press = [&](MenuInput input) {
    input.touch = true;
    front.step(input);
    front.step(idle);
  };
  settle(front);
  for (i32 line = 0; line < 2; ++line) press(down);
  press(confirm);
  ASSERT_EQ(front.title()->menu(), TitleScreen::Menu::Options);
  const auto count = front.title()->lines(front.settings()).size();
  press(confirm);
  for (i32 tick = 0; tick < 60 && front.title(); ++tick) {
    ASSERT_EQ(front.title()->lines(front.settings()).size(), count) << "Step " << tick << " of the fade";
    front.step(idle);
  }
  EXPECT_TRUE(front.controls());
}

TEST_F(FrontEndTest, SecondChapterOpensAfterTheFirst) {
  FrontEnd front(art, {.chapters = {{{16'200, 9, true}}}});
  settle(front);
  front.step(down);
  front.step(confirm);
  EXPECT_FALSE(settle(front));
  front.step(right);
  ASSERT_EQ(front.chapters()->chapter(), 1u);
  EXPECT_FALSE(front.chapters()->locked());
  front.step(confirm);
  front.step({});
  front.step(confirm);
  EXPECT_EQ(settle(front), FrontEndChoice::Chapter);
  EXPECT_EQ(front.chapter(), Chapter::NoTalk);
}

// The screen of a MacBook is taller than 16:9.
TEST_F(FrontEndTest, PagesFillTallWindows) {
  constexpr glm::vec2 tall{480, 400};
  const auto expectCovered = [&](const GmxScene& scene) {
    EXPECT_EQ(scene.camera.width, tall.x);
    EXPECT_EQ(scene.camera.height, tall.y);
    const auto lowest = std::ranges::max(scene.draws | std::views::filter([](const SpriteDraw& draw) { return draw.rotation == 0 && draw.source.height == 1; }) |
                                         std::views::transform([](const SpriteDraw& draw) { return draw.position.y + draw.scale.y; }));
    EXPECT_GE(lowest, tall.y) << "The lower bar lies at the edge of the window";
  };
  FrontEnd front(art, {.chapters = {{{16'200, 9}}}});
  settle(front);
  front.step(down);
  front.step(confirm);
  settle(front);
  ASSERT_TRUE(front.chapters());
  expectCovered(front.scene(1, tall));
  CityDrive drive(loadCityArt(rooms));
  for (i32 tick = 0; tick < 60; ++tick) drive.step();
  const auto street = drive.scene(1, tall);
  expectCovered(street);
  for (const auto& draw : street.draws) {
    if (!draw.texture.string().starts_with("sprHouse_")) continue;
    EXPECT_LT(draw.position.y, 60) << "The bar hides every roof, as in GMX";
    EXPECT_GT(draw.position.y + 255 * draw.scale.y, tall.y - 60);
  }
  ChapterTitle title(loadChapterTitleArt(rooms), Chapter::Metro);
  for (i32 tick = 0; tick < 60; ++tick) title.step();
  expectCovered(title.scene(1, tall));
}

TEST_F(FrontEndTest, EyesCloseInTallWindows) {
  constexpr glm::vec2 tall{480, 600};
  WalkHome walk(loadCityArt(rooms));
  for (i32 tick = 0; tick < 5'000 && !walk.finished(); ++tick) walk.step();
  ASSERT_TRUE(walk.finished());
  const auto scene = walk.scene(1, tall);
  ASSERT_GE(scene.draws.size(), 2u);
  const auto& upper = scene.draws[scene.draws.size() - 2];
  const auto& lower = scene.draws.back();
  EXPECT_GE(upper.position.y + upper.scale.y, lower.position.y) << "No light comes between the eyelids";
}

TEST_F(FrontEndTest, ScenesFillWideWindows) {
  for (const f32 width : {480.0F, 900.5F}) {
    FrontEnd front(art, {.masks = 0b11});
    settle(front);
    const auto scene = front.scene(1, {width, 270});
    EXPECT_GE(static_cast<f32>(scene.camera.width), width);
    EXPECT_EQ(scene.camera.height, 270);
    EXPECT_TRUE(std::ranges::any_of(scene.draws, [](const SpriteDraw& draw) { return draw.additive; })) << "The palms glow";
  }
}

TEST_F(GameTest, KeysChangePlacesAndReservedKeysStayFree) {
  Settings settings;
  settings.bind(Control::Execute, {9, "F"});
  EXPECT_EQ(settings.key(Control::Execute).name, "F");
  settings.bind(Control::Up, {7, "D"});
  EXPECT_EQ(settings.key(Control::Up).name, "D");
  EXPECT_EQ(settings.key(Control::Right).name, "W") << "The right key must not be lost";
  EXPECT_FALSE(Settings::bindable({41, "Escape"}));
  EXPECT_FALSE(Settings::bindable({40, "Return"}));
  EXPECT_FALSE(Settings::bindable({100, "\xC2\xA7"})) << "The fonts have no such letter";
  EXPECT_TRUE(Settings::bindable({82, "Up"}));
  EXPECT_EQ(withKeys("your {move}-keys, {execute}, {look}, {lock}, {restart}", {}), "your WASD-keys, Space, Shift, E, R");
  Settings arrows;
  arrows.keys[0] = {82, "Up"};
  arrows.keys[1] = {80, "Left"};
  EXPECT_EQ(withKeys("{move}", arrows), "Up/Left/S/D");
}

TEST_F(FrontEndTest, VolumeChangesWhileTheKeyIsDown) {
  FrontEnd front(art, {});
  settle(front);
  const auto choose = [&](i32 line) {
    for (i32 press = 0; press < line; ++press) {
      front.step(down);
      front.step({});
    }
    front.step(confirm);
    front.step({});
  };
  choose(2);
  ASSERT_EQ(front.title()->menu(), TitleScreen::Menu::Options);
  choose(1);
  ASSERT_EQ(front.title()->menu(), TitleScreen::Menu::Volume);
  for (i32 tick = 0; tick < 60; ++tick) front.step({.direction = {-1, 0}});
  EXPECT_EQ(front.settings().music, 70);
  EXPECT_EQ(front.settings().sound, 100);
  front.step(down);
  usize heard = 0;
  for (i32 tick = 0; tick < 400; ++tick) {
    front.step({.direction = {-1, 0}});
    heard += front.sounds().size();
  }
  EXPECT_EQ(front.settings().sound, 0);
  EXPECT_EQ(heard, 10u) << "The player hears every tenth percent";
  front.step({});
  front.step(down);
  EXPECT_FALSE(front.settings().backgroundSound) << "The game is silent behind other apps";
  for (i32 tick = 0; tick < 30; ++tick) front.step({.direction = {1, 0}});
  EXPECT_TRUE(front.settings().backgroundSound) << "A held key counts once";
  front.step(confirm);
  EXPECT_FALSE(front.settings().backgroundSound);
  front.step(back);
  EXPECT_EQ(front.title()->menu(), TitleScreen::Menu::Options);
  front.step({});
  front.step(back);
  EXPECT_EQ(front.title()->menu(), TitleScreen::Menu::Main);
  EXPECT_EQ(front.title()->line(), 2u);
}

TEST_F(FrontEndTest, OptionsOfATouchScreenChooseWhenAGunFires) {
  FrontEnd front(art, {});
  settle(front);
  const MenuInput idle{.touch = true};
  const auto press = [&](MenuInput input) {
    input.touch = true;
    front.step(input);
    front.step(idle);
  };
  for (i32 line = 0; line < 2; ++line) press(down);
  press(confirm);
  ASSERT_EQ(front.title()->menu(), TitleScreen::Menu::Options);
  for (i32 line = 0; line < 4; ++line) press(down);
  EXPECT_EQ(front.settings().gunFire, GunFire::OnRelease) << "A shot is loud, so the player aims first";
  press(confirm);
  EXPECT_EQ(front.settings().gunFire, GunFire::OnTouch);
  EXPECT_EQ(front.title()->menu(), TitleScreen::Menu::Options) << "The menu stays open";
  press({.direction = {1, 0}});
  EXPECT_EQ(front.settings().gunFire, GunFire::AtRim);
  press({.direction = {-1, 0}});
  EXPECT_EQ(front.settings().gunFire, GunFire::OnTouch) << "To the left the choices go back";
  press(confirm);
  press(confirm);
  EXPECT_EQ(front.settings().gunFire, GunFire::OnRelease) << "After the last choice comes the first";
  press(down);
  press(down);
  press(confirm);
  EXPECT_EQ(front.title()->menu(), TitleScreen::Menu::Main) << "The last line leads back, after the gamepad";
}

TEST_F(FrontEndTest, BossesRepeatThemselvesUnlessTheOptionsSayNo) {
  FrontEnd front(art, {});
  settle(front);
  for (const i32 line : {2, 3}) {
    for (i32 press = 0; press < line; ++press) {
      front.step(down);
      front.step({});
    }
    if (line == 2) front.step(confirm);
    front.step({});
  }
  ASSERT_EQ(front.title()->menu(), TitleScreen::Menu::Options);
  EXPECT_FALSE(front.settings().skipBossTalk) << "As in the source";
  front.step(confirm);
  EXPECT_TRUE(front.settings().skipBossTalk);
  EXPECT_FALSE(settle(front));
  EXPECT_EQ(front.title()->menu(), TitleScreen::Menu::Options) << "The menu stays open";
  for (i32 tick = 0; tick < 30; ++tick) front.step({.direction = {1, 0}});
  EXPECT_FALSE(front.settings().skipBossTalk) << "A held key counts once";
  front.step({});
  for (i32 line = 0; line < 2; ++line) {
    front.step(down);
    front.step({});
  }
  front.step(confirm);
  EXPECT_EQ(front.title()->menu(), TitleScreen::Menu::Main) << "The last line leads back, after the gamepad";
}

TEST_F(FrontEndTest, GamepadPageBindsTheButtonsAnew) {
  FrontEnd front(art, {});
  settle(front);
  const auto press = [&](MenuInput input) {
    front.step(input);
    front.step({});
  };
  for (i32 line = 0; line < 2; ++line) press(down);
  press(confirm);
  ASSERT_EQ(front.title()->menu(), TitleScreen::Menu::Options);
  for (i32 line = 0; line < 4; ++line) press(down);
  press(confirm);
  ASSERT_EQ(front.title()->menu(), TitleScreen::Menu::Gamepad);
  EXPECT_EQ(front.title()->lines(front.settings()).size(), padActionCount + 1);
  EXPECT_EQ(front.title()->lines(front.settings()).front(), "ATTACK: RT");
  press({.pad = PadBrand::PlayStation});
  EXPECT_EQ(front.title()->lines(front.settings()).front(), "ATTACK: R2") << "The names are those of the gamepad in the hands";
  press({.pad = PadBrand::Xbox});

  // A, which also confirms, picks the line and does not bind it at once.
  press({.confirm = true, .button = PadInput::South});
  ASSERT_EQ(front.title()->binding(), PadAction::Attack);
  EXPECT_EQ(front.settings().button(PadAction::Attack), PadInput::RightTrigger);
  EXPECT_EQ(front.title()->lines(front.settings()).front(), "ATTACK: PRESS A BUTTON");
  press({.confirm = true, .button = PadInput::South});
  EXPECT_FALSE(front.title()->binding());
  EXPECT_EQ(front.settings().button(PadAction::Attack), PadInput::South);
  EXPECT_EQ(front.settings().button(PadAction::Finish), PadInput::RightTrigger) << "The two actions change places";

  press(down);
  press(confirm);
  ASSERT_EQ(front.title()->binding(), PadAction::Take);
  press({.button = PadInput::RightShoulder});
  EXPECT_EQ(front.settings().button(PadAction::Take), PadInput::RightShoulder) << "The free shoulder takes now";
  press(confirm);
  press(back);
  EXPECT_FALSE(front.title()->binding()) << "Escape lets it be";
  EXPECT_EQ(front.settings().button(PadAction::Take), PadInput::RightShoulder);

  press(back);
  ASSERT_EQ(front.title()->menu(), TitleScreen::Menu::Options);
  EXPECT_EQ(front.title()->line(), 4u) << "The way back lands on the line of the gamepad";
}

TEST_F(FrontEndTest, LanguageChangesInTheOptions) {
  FrontEnd front(art, {});
  settle(front);
  for (const i32 line : {2, 2}) {
    for (i32 press = 0; press < line; ++press) {
      front.step(down);
      front.step({});
    }
    front.step(confirm);
    front.step({});
  }
  EXPECT_EQ(front.title()->menu(), TitleScreen::Menu::Options) << "The menu stays open";
  EXPECT_NE(front.settings().language, language());
  for (usize count = 1; count < languages().size(); ++count) {
    loadTexts(rooms.parent_path(), front.settings().language);
    EXPECT_NE(language(), "en");
    EXPECT_FALSE(front.scene(1, {480, 270}).draws.empty());
    front.step({});
    front.step(confirm);
  }
  EXPECT_EQ(front.settings().language, "en") << "After the last language comes the first one";
  loadTexts(rooms.parent_path(), "en");
}

TEST_F(FrontEndTest, LanguageOfTheStartLastsUntilTheNextChoice) {
  ASSERT_EQ(language(), "en");
  // The language of the player comes right after the one of the start, so the choice leaves it as it is.
  const auto next = *(std::ranges::find(languages(), "en") + 1);
  FrontEnd front(art, {}, {.language = next, .startLanguage = "en"});
  settle(front);
  const auto press = [&](MenuInput input) {
    front.step(input);
    front.step({});
  };
  for (i32 line = 0; line < 2; ++line) press(down);
  press(confirm);
  ASSERT_EQ(front.title()->menu(), TitleScreen::Menu::Options);

  for (i32 line = 0; line < 3; ++line) press(down);
  press(confirm);
  EXPECT_TRUE(front.settings().skipBossTalk);
  EXPECT_EQ(front.settings().startLanguage, "en") << "Another line does not end it";
  EXPECT_EQ(front.settings().language, next);

  press({.direction = {0, -1}});
  press(confirm);
  EXPECT_TRUE(front.settings().startLanguage.empty());
  EXPECT_EQ(front.settings().language, next);
}

TEST_F(FrontEndTest, ControlsGetNewKeysOneAfterTheOther) {
  FrontEnd front(art, {});
  settle(front);
  for (i32 press = 0; press < 2; ++press) {
    front.step(down);
    front.step({});
  }
  front.step(confirm);
  front.step({});
  front.step(confirm);
  EXPECT_FALSE(settle(front));
  ASSERT_TRUE(front.controls());

  front.step({.confirm = true, .key = Key{40, "Return"}});
  ASSERT_EQ(front.controls()->editing(), Control::Up);
  front.step({.key = Key{43, "Tab"}});
  EXPECT_EQ(front.controls()->editing(), Control::Up) << "Tab opens the inspector";
  for (const auto& key : {Key{12, "I"}, Key{13, "J"}, Key{14, "K"}}) front.step({.key = key});
  EXPECT_EQ(front.controls()->editing(), Control::Right);
  front.step({.direction = {1, 0}, .key = Key{15, "L"}});
  EXPECT_FALSE(front.controls()->editing());
  for (i32 tick = 0; tick < 30; ++tick) front.step({.direction = {1, 0}});
  EXPECT_EQ(front.controls()->page(), 0u) << "The new key does not turn the page while it is still down";
  EXPECT_EQ(front.settings().key(Control::Down).name, "K");

  // Escape brings the old keys back.
  front.step({});
  front.step(confirm);
  front.step({.key = Key{20, "Q"}});
  EXPECT_EQ(front.settings().key(Control::Up).name, "Q");
  front.step(back);
  EXPECT_EQ(front.settings().key(Control::Up).name, "I");
  for (i32 tick = 0; tick < 12; ++tick) front.step({});

  front.step(right);
  front.step(confirm);
  EXPECT_FALSE(front.controls()->editing()) << "The mouse buttons stay";
  front.step({});
  front.step(back);
  EXPECT_FALSE(settle(front));
  ASSERT_TRUE(front.title());
  EXPECT_EQ(front.title()->menu(), TitleScreen::Menu::Options);
}

TEST_F(FrontEndTest, ControlsNameTheButtonsOfTheGamepadThatPlays) {
  ControlsScreen controls;
  Settings settings;
  const MenuInput hands{.pad = PadBrand::PlayStation};
  controls.step(hands, settings);
  std::vector<std::string> pages;
  do {
    pages.push_back(controls.input(settings));
    controls.step({.direction = {1, 0}, .pad = PadBrand::PlayStation}, settings);
    controls.step(hands, settings);
  } while (controls.page() != 0);
  EXPECT_EQ(pages, (std::vector<std::string>{"Left Stick", "R2/L2", "R2", "L2", "R2", "R2", "L2", "Hold L2", "X", "L1", "R3", "X/R2", "Hold L2", "OPTIONS", "OPTIONS/X"}));

  controls.step({.confirm = true, .pad = PadBrand::PlayStation}, settings);
  EXPECT_FALSE(controls.editing()) << "A gamepad cannot press a key";
  controls.step({}, settings);
  EXPECT_EQ(controls.input(settings), "W, A, S, D") << "The keys come back with the keyboard";
  controls.step(confirm, settings);
  EXPECT_EQ(controls.editing(), Control::Up);
}

TEST_F(GameTest, HintsNameTheBoundKeys) {
  GameRun run(rooms / "rmTrainstationEntrance.room");
  run.step({});
  const auto letters = [&] {
    std::vector<SpriteDraw> draws;
    run.view(1).appendHudDraws(draws, {480, 270}, std::nullopt);
    return draws.size();
  };
  const auto before = letters();
  Settings settings;
  settings.bind(Control::Look, {10, "G"});
  run.setSettings(settings);
  EXPECT_EQ(before - letters(), 2u * 4) << "[SHIFT] became [G] in both layers";
}

TEST_F(GameTest, AnotherMissionStartsFromItsFirstRoom) {
  GameRun run(rooms / "rmAlley.room");
  run.startWithMaskMenu();
  run.startMission(rooms / "rmTrainstationEntrance.room");
  EXPECT_EQ(run.room().id, RoomId::StationEntrance);
  EXPECT_TRUE(run.player().choosingMask());
  EXPECT_FALSE(run.trial());
}

}
}
