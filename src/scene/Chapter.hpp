#pragma once

#include "RoomId.hpp"
#include "Sound.hpp"
#include "Texts.hpp"

#include <types/types.h>

#include <string>
#include <string_view>
#include <vector>

namespace openhotline {

// The chapters that this port can play, in their order in the game.
enum class Chapter : u8 { Metro, NoTalk, Overdose, Decadence, Tension, FullHouse, CleanHit, Neighbors };
inline constexpr usize playableChapters = 8;

struct ChapterInfo {
  // The fixed name for the command line. The title is for the screen.
  std::string_view name;
  // The story before the mission starts here.
  RoomId intro;
  RoomId mission;
  // The player stops here on his way home.
  RoomId shop;
  Music music;
  // The score that counts as perfect, from scrGetMaxpoints.
  i32 maxPoints;
  // The reward for a good result, and the letter that is hidden in the mission.
  i32 mask;
  usize letter;
  // The title of the part that the chapter opens.
  std::vector<std::string> textdata::TextsT::*part = nullptr;
};

const ChapterInfo& chapterInfo(Chapter chapter);
// The title and the other words of a chapter.
const textdata::ChapterT& chapterText(Chapter chapter);
// The chapter of a room. The rooms before the first mission belong to The Metro.
Chapter chapterOf(RoomId room);

}
