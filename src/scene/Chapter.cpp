#include "Chapter.hpp"

#include "Mask.hpp"

#include <array>

namespace openhotline {

const ChapterInfo& chapterInfo(Chapter chapter) {
  static constexpr std::array<ChapterInfo, playableChapters> chapters{{
      {.number = "PRELUDE", .title = "THE METRO", .street = "Brickell Metro Station", .date = "April 3rd, 1989",
       .intro = RoomId::Dream, .mission = RoomId::StationEntrance, .shop = RoomId::Store, .music = Music::Paris2, .maxPoints = 28'000, .mask = rasmusMask, .letter = 13},
      {.number = "FIRST CHAPTER", .title = "NO TALK", .street = "East 7th St", .date = "April 8th, 1989",
       .intro = RoomId::SecondHome, .mission = RoomId::BuildingEntrance, .shop = RoomId::PizzaShop, .music = Music::Crystals, .maxPoints = 18'000, .mask = tonyMask, .letter = 10}}};
  return chapters.at(static_cast<usize>(chapter));
}

Chapter chapterOf(RoomId room) {
  return inBuilding(room) || room == RoomId::SecondHome || room == RoomId::SecondHomeHall || room == RoomId::PizzaShop ? Chapter::NoTalk : Chapter::Metro;
}

}
