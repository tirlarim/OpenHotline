#include "Storage.hpp"

#include <SDL3/SDL_keyboard.h>

#include <algorithm>
#include <limits>

namespace oh {
namespace {

NSString* const settingsKey = @"Settings.v1";
NSString* const progressKey = @"MetroProgress.v1";

}

bool isShift(i32 code) { return code == SDL_SCANCODE_LSHIFT || code == SDL_SCANCODE_RSHIFT; }

Key keyFor(i32 code) {
  return {code, isShift(code) ? "Shift" : SDL_GetScancodeName(static_cast<SDL_Scancode>(code))};
}

Settings loadSettings(NSUserDefaults* store) {
  Settings settings;
  const auto* saved = [store dictionaryForKey:settingsKey];
  if (!saved) return settings;
  settings.music = std::clamp([saved[@"music"] intValue], 0, 100);
  settings.sound = std::clamp([saved[@"sound"] intValue], 0, 100);
  settings.backgroundSound = [saved[@"backgroundSound"] boolValue] != NO;
  settings.skipBossTalk = [saved[@"skipBossTalk"] boolValue] != NO;
  if (NSString* const code = saved[@"language"]) settings.language = code.UTF8String;
  const NSArray<NSNumber*>* codes = saved[@"keys"];
  if (codes.count != controlCount) return settings;
  Settings changed = settings;
  for (usize index = 0; index < controlCount; ++index) changed.keys[index] = keyFor(codes[index].intValue);
  // Ignore damaged keys, which could leave a control without one.
  for (usize index = 0; index < controlCount; ++index) {
    if (!Settings::bindable(changed.keys[index]) || std::ranges::count(changed.keys, changed.keys[index].code, &Key::code) != 1) return settings;
  }
  return changed;
}

void saveSettings(NSUserDefaults* store, const Settings& settings) {
  auto* codes = [NSMutableArray<NSNumber*> array];
  for (const auto& key : settings.keys) [codes addObject:@(key.code)];
  [store setObject:@{@"music": @(settings.music), @"sound": @(settings.sound), @"backgroundSound": @(settings.backgroundSound),
                                                  @"skipBossTalk": @(settings.skipBossTalk),
                                                  @"keys": codes, @"language": @(settings.language.c_str())}
                                          forKey:settingsKey];
}

GameProgress loadProgress(NSUserDefaults* store) {
  const auto* saved = [store dictionaryForKey:progressKey];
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

void saveProgress(NSUserDefaults* store, const GameProgress& progress) {
  auto* chapters = [NSMutableArray<NSDictionary*> array];
  for (const auto& record : progress.chapters) {
    [chapters addObject:@{@"highScore": @(record.highScore), @"bestGrade": @(record.bestGrade), @"cleared": @(record.cleared)}];
  }
  [store setObject:@{
    @"totalScore": @(progress.totalScore),
    @"weapons": @(progress.weapons),
    @"chapters": chapters,
    @"masks": @(progress.masks.to_ullong()),
    @"mask": @(progress.mask),
    @"letters": @(progress.letters.to_ullong()),
    @"puzzleSolved": @(progress.puzzleSolved)
  } forKey:progressKey];
}

}
