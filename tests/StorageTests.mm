#include "errors/RuntimeError.hpp"
#include "gmx/BinaryFile.hpp"
#include "storage/OldProfile.hpp"
#include "storage/Storage.hpp"
#include <gtest/gtest.h>
#include <filesystem>
#include <string>
#include <string_view>

namespace oh::test {
namespace {

// Every test has a directory of its own, so nothing touches the progress of a real player.
class StorageTest : public testing::Test {
protected:
  const std::filesystem::path directory = std::filesystem::temp_directory_path() / NSUUID.UUID.UUIDString.UTF8String;
  const Storage storage{directory};

  void SetUp() override { std::filesystem::create_directory(directory); }
  void TearDown() override { std::filesystem::remove_all(directory); }

  void write(std::string_view file, std::string_view text) const {
    gmx::writeBinaryFile(directory / file, {reinterpret_cast<const u8*>(text.data()), text.size()});
  }
  std::string read(std::string_view file) const {
    const auto bytes = gmx::readBinaryFile(directory / file);
    return {bytes.begin(), bytes.end()};
  }
  bool has(std::string_view file) const { return std::filesystem::exists(directory / file); }
};

TEST_F(StorageTest, EmptyDirectoryGivesANewPlayer) {
  EXPECT_EQ(storage.loadSettings(), Settings{});
  EXPECT_EQ(storage.loadProgress(), GameProgress{});
  EXPECT_TRUE(std::filesystem::is_empty(directory));
}

TEST_F(StorageTest, SettingsComeBack) {
  Settings settings{.music = 35, .sound = 0, .backgroundSound = true, .skipBossTalk = true, .gunFire = GunFire::AtRim, .language = "ru"};
  settings.bind(Control::Restart, keyFor(23));
  settings.bind(PadAction::Take, PadInput::RightShoulder);
  settings.bind(PadAction::Attack, PadInput::South);
  storage.save(settings);
  EXPECT_EQ(storage.loadSettings(), settings);
}

TEST_F(StorageTest, LanguageOfOneStartIsNotSaved) {
  for (const auto* language : {"", "de"}) {
    storage.save(Settings{.music = 35, .language = language, .startLanguage = "ru"});
    EXPECT_EQ(storage.loadSettings(), (Settings{.music = 35, .language = language}));
  }
}

TEST_F(StorageTest, ProgressComesBack) {
  GameProgress progress{.totalScore = 5'000'000'000, .weapons = 7, .mask = tonyMask, .puzzleSolved = true};
  progress.record(Chapter::Metro) = {16'200, 9, true};
  progress.record(Chapter::Exposed) = {0, 0, true};
  progress.masks.set(tonyMask);
  progress.masks.set(richterMask);
  progress.letters.set(0);
  progress.letters.set(15);
  storage.save(progress);
  EXPECT_EQ(storage.loadProgress(), progress);
}

TEST_F(StorageTest, NewPlayerGetsTheFullScreen) {
  EXPECT_EQ(storage.loadWindow(), WindowPlace{});
  EXPECT_TRUE(storage.loadWindow().fullScreen);
  EXPECT_FALSE(storage.hasWindow());
}

TEST_F(StorageTest, WindowComesBack) {
  for (const WindowPlace window : {WindowPlace{.fullScreen = false, .size = std::pair(1'000, 600), .position = std::pair(-1'200, 40)},
                                   WindowPlace{.fullScreen = true, .size = std::pair(900, 506), .position = std::pair(10, 30)}}) {
    storage.save(window);
    EXPECT_EQ(storage.loadWindow(), window);
  }
  EXPECT_TRUE(storage.hasWindow());
  EXPECT_FALSE(storage.hasSettings()) << "The window has a file of its own";
}

TEST_F(StorageTest, WindowWithoutASizeGetsOneFromTheGame) {
  write("window.json", R"({"version": 1, "full_screen": false, "width": 0, "height": 600, "x": 5})");
  const auto window = storage.loadWindow();
  EXPECT_FALSE(window.fullScreen);
  EXPECT_FALSE(window.size);
  EXPECT_FALSE(window.position);
}

TEST_F(StorageTest, NextSaveReplacesTheFile) {
  storage.save(Settings{.music = 35});
  storage.save(Settings{.music = 40});
  EXPECT_EQ(storage.loadSettings().music, 40);
  EXPECT_FALSE(has("settings.json.new"));
}

// The files have names instead of numbers, so a new chapter or mask in the middle does not move the others.
TEST_F(StorageTest, FilesNameChaptersAndMasks) {
  GameProgress progress{.mask = tonyMask};
  progress.masks.set(tonyMask);
  storage.save(progress);
  const auto text = read("progress.json");
  for (const std::string_view part : {"\"version\": 1", "\"chapter\": \"the-metro\"", "\"richard\"", "\"mask\": \"tony\""}) {
    EXPECT_TRUE(text.contains(part)) << part << " is not in\n" << text;
  }
}

// These names are in the files of the players, so they stay even if the code calls the things by other names.
TEST_F(StorageTest, FilesOfTheFirstFormatComeBack) {
  write("settings.json", R"({"version": 1, "music": 35, "sound": 70, "background_sound": true, "skip_boss_talk": true, "language": "ru",
    "keys": {"up": 26, "left": 4, "down": 22, "right": 7, "look": 225, "execute": 44, "lock": 8, "restart": 23}})");
  write("progress.json", R"({"version": 1, "total_score": 45000, "weapons": 7, "mask": "tony", "masks": ["richard", "tony"], "letters": [3],
    "puzzle_solved": true, "chapters": [{"chapter": "no-talk", "high_score": 16200, "best_grade": 9, "cleared": true}]})");
  Settings settings{.music = 35, .sound = 70, .backgroundSound = true, .skipBossTalk = true, .language = "ru"};
  settings.bind(Control::Restart, keyFor(23));
  EXPECT_EQ(storage.loadSettings(), settings);
  GameProgress progress{.totalScore = 45'000, .weapons = 7, .mask = tonyMask, .puzzleSolved = true};
  progress.record(Chapter::NoTalk) = {16'200, 9, true};
  progress.masks.set(tonyMask);
  progress.letters.set(3);
  EXPECT_EQ(storage.loadProgress(), progress);
}

TEST_F(StorageTest, MissingValuesStayAsInANewGame) {
  write("settings.json", R"({"sound": 70, "keys": {"restart": 23}})");
  write("progress.json", "{}");
  Settings settings{.sound = 70};
  settings.bind(Control::Restart, keyFor(23));
  EXPECT_EQ(storage.loadSettings(), settings);
  EXPECT_EQ(storage.loadProgress(), GameProgress{});
}

// A player can go back to an older version of the game.
TEST_F(StorageTest, UnknownValuesAreIgnored) {
  write("settings.json", R"({"music": 35, "brightness": {"left": [1, 2]}})");
  write("progress.json", R"({"total_score": 100, "masks": ["nobody", "tony"], "mask": "nobody", "letters": [3, 200],
    "chapters": [{"chapter": "nowhere", "high_score": 5}, {"high_score": 6}]})");
  EXPECT_EQ(storage.loadSettings(), Settings{.music = 35});
  GameProgress progress{.totalScore = 100};
  progress.masks.set(tonyMask);
  progress.letters.set(3);
  EXPECT_EQ(storage.loadProgress(), progress);
}

TEST_F(StorageTest, ImpossibleValuesAreLimited) {
  write("settings.json", R"({"music": 900, "sound": -5})");
  write("progress.json", R"({"total_score": -1, "weapons": 99, "chapters": [{"chapter": "the-metro", "high_score": -1, "best_grade": 99}]})");
  EXPECT_EQ(storage.loadSettings(), (Settings{.music = 100, .sound = 0}));
  const auto progress = storage.loadProgress();
  EXPECT_EQ(progress.totalScore, 0);
  EXPECT_EQ(progress.weapons, weaponLimit);
  EXPECT_EQ(progress.record(Chapter::Metro), (ChapterRecord{0, 15, false}));
}

TEST_F(StorageTest, UnusableButtonsAreIgnored) {
  write("settings.json", R"({"pad_buttons": {"take": "RightShoulder"}})");
  Settings moved;
  moved.bind(PadAction::Take, PadInput::RightShoulder);
  EXPECT_EQ(storage.loadSettings(), moved) << "The other actions keep their buttons";
  // Two actions with one button, and a button that this game does not know.
  for (const std::string_view buttons : {R"({"take": "RightTrigger"})", R"({"lock": 40})"}) {
    write("settings.json", fmt::format(R"({{"music": 35, "pad_buttons": {}}})", buttons));
    EXPECT_EQ(storage.loadSettings(), Settings{.music = 35}) << buttons;
  }
}

TEST_F(StorageTest, UnusableKeysAreIgnored) {
  // Two controls with one key, a key that opens a menu, and a key that does not exist.
  for (const std::string_view keys : {R"({"up": 4})", R"({"up": 41})", R"({"up": -7})", R"({"up": 100000})"}) {
    write("settings.json", fmt::format(R"({{"music": 35, "keys": {}}})", keys));
    EXPECT_EQ(storage.loadSettings(), Settings{.music = 35}) << keys;
  }
}

TEST_F(StorageTest, DamagedFileMovesAside) {
  for (const std::string_view text : {"", "{\"music\": 35", "{\"music\": [1]}", "[]", "\x01\x02\xff"}) {
    write("settings.json", text);
    EXPECT_EQ(storage.loadSettings(), Settings{}) << text;
    EXPECT_FALSE(has("settings.json")) << text;
    EXPECT_EQ(read("settings.damaged.json"), text);
  }
  write("progress.json", "{\"total_score\": \"many\"}");
  EXPECT_EQ(storage.loadProgress(), GameProgress{});
  EXPECT_TRUE(has("progress.damaged.json"));
}

TEST_F(StorageTest, GameGoesOnWithoutTheDisk) {
  std::filesystem::remove_all(directory);
  EXPECT_NO_THROW(storage.save(Settings{}));
  EXPECT_NO_THROW(storage.save(GameProgress{}));
}

// The profiles of the versions that kept everything in the defaults of macOS.
class OldProfileTest : public StorageTest {
protected:
  // Holds the values in memory only: a real suite leaves an empty file in the library of the user after each test.
  void import(NSDictionary* values) const {
    NSUserDefaults* defaults = [[NSUserDefaults alloc] initWithSuiteName:@"org.openhotline.test"];
    [defaults setVolatileDomain:values forName:NSArgumentDomain];
    importOldProfile(defaults, storage);
    [defaults removeVolatileDomainForName:NSArgumentDomain];
  }
};

TEST_F(OldProfileTest, ComesBack) {
  import(@{
    @"Settings.v1": @{@"music": @35, @"sound": @70, @"backgroundSound": @YES, @"skipBossTalk": @YES, @"language": @"ru",
                      @"keys": @[@26, @4, @22, @7, @225, @44, @8, @23]},
    @"MetroProgress.v1": @{@"totalScore": @45'000, @"weapons": @7, @"mask": @(tonyMask), @"masks": @(1ULL << tonyMask), @"letters": @8, @"puzzleSolved": @YES,
                           @"chapters": @[@{@"highScore": @16'200, @"bestGrade": @9, @"cleared": @YES}]}
  });
  Settings settings{.music = 35, .sound = 70, .backgroundSound = true, .skipBossTalk = true, .language = "ru"};
  settings.bind(Control::Restart, keyFor(23));
  EXPECT_EQ(storage.loadSettings(), settings);
  GameProgress progress{.totalScore = 45'000, .weapons = 7, .mask = tonyMask, .puzzleSolved = true};
  progress.chapters[0] = {16'200, 9, true};
  progress.masks.set(tonyMask);
  progress.letters.set(3);
  EXPECT_EQ(storage.loadProgress(), progress);
}

// The first profiles knew only one chapter and one mask.
TEST_F(OldProfileTest, FirstVersionComesBack) {
  import(@{@"MetroProgress.v1": @{@"totalScore": @16'200, @"highScore": @16'200, @"bestGrade": @9, @"metroCleared": @YES, @"rasmus": @YES}});
  const auto progress = storage.loadProgress();
  EXPECT_EQ(progress.chapters[0], (ChapterRecord{16'200, 9, true}));
  EXPECT_TRUE(progress.masks.test(rasmusMask));
}

TEST_F(OldProfileTest, DoesNotReplaceTheFiles) {
  storage.save(Settings{.music = 35});
  storage.save(GameProgress{.totalScore = 100});
  import(@{@"Settings.v1": @{@"music": @70}, @"MetroProgress.v1": @{@"totalScore": @50}});
  EXPECT_EQ(storage.loadSettings().music, 35);
  EXPECT_EQ(storage.loadProgress().totalScore, 100);
}

TEST_F(OldProfileTest, NewPlayerGetsNoFiles) {
  import(@{});
  EXPECT_FALSE(storage.hasSettings());
  EXPECT_FALSE(storage.hasProgress());
}

}
}
