#pragma once

#include "RoomId.hpp"
#include "Sound.hpp"

#include <types/types.h>

#include <string_view>

namespace openhotline {

// The chapters that this port can play, in their order in the game.
enum class Chapter : u8 { Metro, NoTalk, Overdose };
inline constexpr usize playableChapters = 3;

struct ChapterInfo {
  // The fixed name for the command line. The title is for the screen.
  std::string_view name;
  std::string_view number;
  std::string_view title;
  // The street name that opens the mission.
  std::string_view street;
  // The morning before the mission.
  std::string_view date;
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
};

const ChapterInfo& chapterInfo(Chapter chapter);
// The chapter of a room. The rooms before the first mission belong to The Metro.
Chapter chapterOf(RoomId room);

}
