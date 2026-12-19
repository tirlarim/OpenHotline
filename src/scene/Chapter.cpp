#include "Chapter.hpp"

#include "Mask.hpp"

#include <array>

namespace openhotline {

const ChapterInfo& chapterInfo(Chapter chapter) {
  static constexpr std::array<ChapterInfo, playableChapters> chapters{{
      {.number = "PRELUDE", .title = "THE METRO", .street = "Brickell Metro Station", .date = "April 3rd, 1989",
       .intro = RoomId::Dream, .mission = RoomId::StationEntrance, .shop = RoomId::Store, .music = Music::Paris2, .maxPoints = 28'000, .mask = rasmusMask, .letter = 13},
      {.number = "FIRST CHAPTER", .title = "NO TALK", .street = "East 7th St", .date = "April 8th, 1989",
       .intro = RoomId::SecondHome, .mission = RoomId::BuildingEntrance, .shop = RoomId::PizzaShop, .music = Music::Crystals, .maxPoints = 18'000, .mask = tonyMask, .letter = 10},
      {.number = "SECOND CHAPTER", .title = "OVERDOSE", .street = "North West 184th St", .date = "April 16th, 1989",
       .intro = RoomId::ThirdHome, .mission = RoomId::ClinicEntrance, .shop = RoomId::VideoStore, .music = Music::Hotline, .maxPoints = 38'000, .mask = aubreyMask, .letter = 2},
      {.number = "THIRD CHAPTER", .title = "DECADENCE", .street = "South West 53rd Place", .date = "April 25th, 1989",
       .intro = RoomId::FourthHome, .mission = RoomId::VillaEntrance, .shop = RoomId::Bar, .music = Music::Hydrogen, .maxPoints = 47'000, .mask = donJuanMask, .letter = 5}}};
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
    case RoomId::FourthHome:
    case RoomId::FourthHomeHall:
    case RoomId::VillaEntrance:
    case RoomId::VillaFloor:
    case RoomId::Bar: return Chapter::Decadence;
    default: return Chapter::Metro;
  }
}

}
