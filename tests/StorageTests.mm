#include "macos/Storage.hpp"
#include <gtest/gtest.h>

namespace oh::test {
namespace {

// Every test has a store of its own, so nothing touches the progress of a real player.
class StorageTest : public testing::Test {
protected:
  NSString* const name = [@"org.openhotline.test." stringByAppendingString:NSUUID.UUID.UUIDString];
  NSUserDefaults* store = [[NSUserDefaults alloc] initWithSuiteName:name];

  void TearDown() override { [store removePersistentDomainForName:name]; }
};

TEST_F(StorageTest, EmptyStoreGivesANewPlayer) {
  EXPECT_EQ(loadSettings(store), Settings{});
  EXPECT_EQ(loadProgress(store), GameProgress{});
}

TEST_F(StorageTest, SettingsComeBack) {
  Settings settings{.music = 35, .sound = 70, .backgroundSound = true, .skipBossTalk = true, .language = "ru"};
  settings.bind(Control::Restart, keyFor(23));
  saveSettings(store, settings);
  EXPECT_EQ(loadSettings(store), settings);
}

TEST_F(StorageTest, DamagedKeysAreIgnored) {
  Settings settings{.music = 35};
  settings.keys[0] = settings.keys[1];
  saveSettings(store, settings);
  const auto loaded = loadSettings(store);
  EXPECT_EQ(loaded.music, 35);
  EXPECT_EQ(loaded.keys, Settings{}.keys);
}

TEST_F(StorageTest, ProgressComesBack) {
  GameProgress progress{.totalScore = 45'000, .weapons = 7, .mask = tonyMask, .puzzleSolved = true};
  progress.record(Chapter::Metro) = {16'200, 9, true};
  progress.masks.set(tonyMask);
  progress.letters.set(3);
  saveProgress(store, progress);
  EXPECT_EQ(loadProgress(store), progress);
}

// These names are in the profiles of the players, so they stay even if the code calls the things by other names.
TEST_F(StorageTest, ProfilesOfOlderVersionsComeBack) {
  [store setObject:@{@"music": @35, @"sound": @70, @"backgroundSound": @YES, @"skipBossTalk": @YES, @"language": @"ru"} forKey:@"Settings.v1"];
  [store setObject:@{@"totalScore": @45'000, @"weapons": @7, @"mask": @(tonyMask), @"masks": @(1ULL << tonyMask), @"letters": @8, @"puzzleSolved": @YES,
                     @"chapters": @[@{@"highScore": @16'200, @"bestGrade": @9, @"cleared": @YES}]}
            forKey:@"MetroProgress.v1"];
  EXPECT_EQ(loadSettings(store), (Settings{.music = 35, .sound = 70, .backgroundSound = true, .skipBossTalk = true, .language = "ru"}));
  GameProgress progress{.totalScore = 45'000, .weapons = 7, .mask = tonyMask, .puzzleSolved = true};
  progress.chapters[0] = {16'200, 9, true};
  progress.masks.set(tonyMask);
  progress.letters.set(3);
  EXPECT_EQ(loadProgress(store), progress);
}

// The first profiles knew only one chapter and one mask.
TEST_F(StorageTest, FirstProfilesComeBack) {
  [store setObject:@{@"totalScore": @16'200, @"highScore": @16'200, @"bestGrade": @9, @"metroCleared": @YES, @"rasmus": @YES} forKey:@"MetroProgress.v1"];
  const auto progress = loadProgress(store);
  EXPECT_EQ(progress.chapters[0], (ChapterRecord{16'200, 9, true}));
  EXPECT_TRUE(progress.masks.test(rasmusMask));
}

}
}
