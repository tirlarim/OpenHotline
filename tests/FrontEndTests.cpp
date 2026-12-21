#include "TestSupport.hpp"
#include "scene/ChapterTitle.hpp"
#include "scene/CityDrive.hpp"
#include "scene/FrontEnd.hpp"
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
  FrontEnd front(art, {});
  settle(front);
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
  EXPECT_TRUE(front.settings().fireOnRelease) << "A shot is loud, so the player aims first";
  press(confirm);
  EXPECT_FALSE(front.settings().fireOnRelease);
  EXPECT_EQ(front.title()->menu(), TitleScreen::Menu::Options) << "The menu stays open";
  press({.direction = {1, 0}});
  EXPECT_TRUE(front.settings().fireOnRelease);
  press(down);
  press(confirm);
  EXPECT_EQ(front.title()->menu(), TitleScreen::Menu::Main) << "The last line leads back";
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
  front.step(down);
  front.step({});
  front.step(confirm);
  EXPECT_EQ(front.title()->menu(), TitleScreen::Menu::Main) << "The last line leads back";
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
