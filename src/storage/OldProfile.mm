#include "OldProfile.hpp"
#include "storage/Storage.hpp"
#include <algorithm>
#include <array>
#include <limits>

namespace oh {
namespace {

Settings oldSettings(const NSDictionary* saved) {
  Settings settings;
  settings.music = std::clamp([saved[@"music"] intValue], 0, 100);
  settings.sound = std::clamp([saved[@"sound"] intValue], 0, 100);
  settings.backgroundSound = [saved[@"backgroundSound"] boolValue] != NO;
  settings.skipBossTalk = [saved[@"skipBossTalk"] boolValue] != NO;
  if (NSString* const code = saved[@"language"]) settings.language = code.UTF8String;
  const NSArray<NSNumber*>* numbers = saved[@"keys"];
  if (numbers.count != controlCount) return settings;
  std::array<i32, controlCount> codes{};
  for (usize index = 0; index < controlCount; ++index) codes[index] = numbers[index].intValue;
  if (auto keys = keysFor(codes)) settings.keys = *std::move(keys);
  return settings;
}

GameProgress oldProgress(const NSDictionary* saved) {
  GameProgress progress{.totalScore = std::clamp<i64>([saved[@"totalScore"] longLongValue], 0, std::numeric_limits<i64>::max() / 2),
                        .weapons = std::clamp([saved[@"weapons"] intValue], 0, weaponLimit),
                        .mask = std::clamp([saved[@"mask"] intValue], 0, maskCount - 1),
                        .letters = FoundLetters([saved[@"letters"] unsignedLongLongValue]),
                        .puzzleSolved = [saved[@"puzzleSolved"] boolValue] != NO};
  const auto read = [](const NSDictionary* record, NSString* cleared) {
    return ChapterRecord{std::max(0, [record[@"highScore"] intValue]), std::clamp([record[@"bestGrade"] intValue], 0, 15),
                         [record[cleared] boolValue] != NO};
  };
  // The first profiles knew only The Metro and the mask of Rasmus.
  const NSArray<NSDictionary*>* chapters = saved[@"chapters"];
  progress.chapters[0] = read(saved, @"metroCleared");
  for (usize index = 0; index < std::min<usize>(chapters.count, playableChapters); ++index) {
    progress.chapters[index] = read(chapters[index], @"cleared");
  }
  progress.masks |= UnlockedMasks([saved[@"masks"] unsignedLongLongValue]);
  if ([saved[@"rasmus"] boolValue]) progress.masks.set(rasmusMask);
  return progress;
}

}

void importOldProfile(NSUserDefaults* defaults, const Storage& storage) {
  const NSDictionary* settings = [defaults dictionaryForKey:@"Settings.v1"];
  if (settings && !storage.hasSettings()) storage.save(oldSettings(settings));
  const NSDictionary* progress = [defaults dictionaryForKey:@"MetroProgress.v1"];
  if (progress && !storage.hasProgress()) storage.save(oldProgress(progress));
}

}
