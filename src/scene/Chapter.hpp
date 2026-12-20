#pragma once

#include "RoomId.hpp"
#include "Sound.hpp"
#include "Texts.hpp"

#include <types/types.h>

#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oh {

// In their order in the game.
enum class Chapter : u8 { Metro, NoTalk, Overdose, Decadence, Tension, FullHouse, CleanHit, Neighbors, PushIt, Crackdown, HotAndHeavy, Deadline, Trauma, Assault, Vengeance, Showdown, Safehouse, FunAndGames, PrankCall, Resolution, Highball, Exposed };
// The chapters that the player can choose, from the first one on.
inline constexpr usize playableChapters = 22;

struct ChapterInfo {
  // The fixed name for the command line. The title is for the screen.
  std::string_view name;
  // The story before the mission starts here.
  RoomId intro;
  RoomId mission;
  // The player stops here on his way home. Without a shop, the next chapter follows the results at once.
  RoomId shop;
  Music music;
  // The score that counts as perfect, from scrGetMaxpoints. A chapter without one has no results.
  i32 maxPoints;
  // The reward for a good result, if there is one, and the letter that is hidden in the mission. The biker finds none.
  i32 mask;
  std::optional<usize> letter;
  // The title of the part that the chapter opens.
  std::vector<std::string> textdata::TextsT::*part = nullptr;
  // A mission with a list of floors ends when all of them are clear. Other missions have an end of their own.
  std::span<const RoomId> floors = {};
  // It belongs to no story. Nothing follows it, and it opens together with Showdown.
  bool bonus = false;
};

const ChapterInfo& chapterInfo(Chapter chapter);
// The title and the other words of a chapter.
const textdata::ChapterT& chapterText(Chapter chapter);
// The chapter of a room. The rooms before the first mission belong to The Metro.
Chapter chapterOf(RoomId room);

}
