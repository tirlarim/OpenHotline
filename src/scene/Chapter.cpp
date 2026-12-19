#include "Chapter.hpp"

#include "Mask.hpp"

#include <array>

namespace openhotline {

const ChapterInfo& chapterInfo(Chapter chapter) {
  static constexpr std::array<ChapterInfo, playableChapters> chapters{{
      {.name = "the-metro", .number = "PRELUDE", .title = "THE METRO", .street = "Brickell Metro Station", .date = "April 3rd, 1989",
       .intro = RoomId::Dream, .mission = RoomId::StationEntrance, .shop = RoomId::Store, .music = Music::Paris2, .maxPoints = 28'000, .mask = rasmusMask, .letter = 13},
      {.name = "no-talk", .number = "FIRST CHAPTER", .title = "NO TALK", .street = "East 7th St", .date = "April 8th, 1989",
       .intro = RoomId::SecondHome, .mission = RoomId::BuildingEntrance, .shop = RoomId::PizzaShop, .music = Music::Crystals, .maxPoints = 18'000, .mask = tonyMask, .letter = 10},
      {.name = "overdose", .number = "SECOND CHAPTER", .title = "OVERDOSE", .street = "North West 184th St", .date = "April 16th, 1989",
       .intro = RoomId::ThirdHome, .mission = RoomId::ClinicEntrance, .shop = RoomId::VideoStore, .music = Music::Hotline, .maxPoints = 38'000, .mask = aubreyMask, .letter = 2}}};
  return chapters.at(static_cast<usize>(chapter));
}

Chapter chapterOf(RoomId room) {
  switch (room) {
    case RoomId::SecondHome:
    case RoomId::SecondHomeHall:
    case RoomId::BuildingEntrance:
    case RoomId::BuildingFloor:
    case RoomId::PizzaShop: return Chapter::NoTalk;
    case RoomId::ThirdHome:
    case RoomId::ThirdHomeHall:
    case RoomId::ClinicEntrance:
    case RoomId::ClinicFloor:
    case RoomId::VideoStore: return Chapter::Overdose;
    // Without a default, the compiler asks for the chapter of every new room.
    case RoomId::Other:
    case RoomId::Tutorial:
    case RoomId::Dream:
    case RoomId::Apartment:
    case RoomId::ApartmentHall:
    case RoomId::StationEntrance:
    case RoomId::StationDownstairs:
    case RoomId::Alley:
    case RoomId::Store:
    case RoomId::Score:
    case RoomId::Startup:
    case RoomId::ScoreDetails:
    case RoomId::MaskUnlock:
    case RoomId::WeaponUnlock: return Chapter::Metro;
  }
  return Chapter::Metro;
}

}
