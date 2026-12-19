#include "Chapter.hpp"

#include "Mask.hpp"

#include <array>

namespace openhotline {

const ChapterInfo& chapterInfo(Chapter chapter) {
  static constexpr std::array<ChapterInfo, playableChapters> chapters{{
      {.name = "the-metro", .intro = RoomId::Dream, .mission = RoomId::StationEntrance, .shop = RoomId::Store, .music = Music::Paris2, .maxPoints = 28'000, .mask = rasmusMask, .letter = 13, .part = &textdata::TextsT::part_one},
      {.name = "no-talk", .intro = RoomId::SecondHome, .mission = RoomId::BuildingEntrance, .shop = RoomId::PizzaShop, .music = Music::Crystals, .maxPoints = 18'000, .mask = tonyMask, .letter = 10},
      {.name = "overdose", .intro = RoomId::ThirdHome, .mission = RoomId::ClinicEntrance, .shop = RoomId::VideoStore, .music = Music::Hotline, .maxPoints = 38'000, .mask = aubreyMask, .letter = 2},
      {.name = "decadence", .intro = RoomId::FourthHome, .mission = RoomId::VillaEntrance, .shop = RoomId::Bar, .music = Music::Hydrogen, .maxPoints = 47'000, .mask = donJuanMask, .letter = 5},
      {.name = "tension", .intro = RoomId::SecondDream, .mission = RoomId::BombHouseEntrance, .shop = RoomId::SecondStore, .music = Music::Paris2, .maxPoints = 50'000, .mask = grahamMask, .letter = 15, .part = &textdata::TextsT::part_two},
      {.name = "full-house", .intro = RoomId::SixthHome, .mission = RoomId::HouseEntrance, .shop = RoomId::SecondPizzaShop, .music = Music::Crystals, .maxPoints = 60'000, .mask = dennisMask, .letter = 12},
      {.name = "clean-hit", .intro = RoomId::SeventhHome, .mission = RoomId::HotelEntrance, .shop = RoomId::SecondVideoStore, .music = Music::Hotline, .maxPoints = 34'000, .mask = georgeMask, .letter = 8},
      {.name = "neighbors", .intro = RoomId::EighthHome, .mission = RoomId::CondoFloor1, .shop = RoomId::SecondBar, .music = Music::Hydrogen, .maxPoints = 58'000, .mask = tedMask, .letter = 9}}};
  return chapters.at(static_cast<usize>(chapter));
}

const textdata::ChapterT& chapterText(Chapter chapter) {
  return *texts().chapters.at(static_cast<usize>(chapter));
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
    case RoomId::SecondDream:
    case RoomId::FifthHome:
    case RoomId::FifthHomeHall:
    case RoomId::BombHouseEntrance:
    case RoomId::BombHouseFloor:
    case RoomId::SecondStore: return Chapter::Tension;
    case RoomId::SixthHome:
    case RoomId::SixthHomeHall:
    case RoomId::HouseEntrance:
    case RoomId::HouseFloor:
    case RoomId::Sewer:
    case RoomId::SecondPizzaShop: return Chapter::FullHouse;
    case RoomId::SeventhHome:
    case RoomId::SeventhHomeHall:
    case RoomId::HotelEntrance:
    case RoomId::HotelSuite:
    case RoomId::SecondVideoStore: return Chapter::CleanHit;
    case RoomId::EighthHome:
    case RoomId::EighthHomeHall:
    case RoomId::CondoFloor1:
    case RoomId::CondoFloor2:
    case RoomId::CondoFloor3:
    case RoomId::CondoFloor4:
    case RoomId::PhoneCompanyEntrance:
    case RoomId::PhoneCompanyOffice:
    case RoomId::SecondBar: return Chapter::Neighbors;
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
