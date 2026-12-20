#include "Chapter.hpp"

#include "Mask.hpp"

#include <array>

namespace oh {

const ChapterInfo& chapterInfo(Chapter chapter) {
  static constexpr std::array club{RoomId::ClubEntrance, RoomId::ClubBasement, RoomId::ClubUpstairs};
  static constexpr std::array sauna{RoomId::SaunaEntrance, RoomId::SaunaLeft, RoomId::SaunaRight, RoomId::SaunaUpstairs};
  static constexpr std::array office{RoomId::OfficeEntrance, RoomId::OfficeFloor2, RoomId::OfficeFloor3};
  static constexpr std::array<ChapterInfo, static_cast<usize>(Chapter::Exposed) + 1> chapters{{
      {.name = "the-metro", .intro = RoomId::Dream, .mission = RoomId::StationEntrance, .shop = RoomId::Store, .music = Music::Paris2, .maxPoints = 28'000, .mask = rasmusMask, .letter = 13, .part = &textdata::TextsT::part_one},
      {.name = "no-talk", .intro = RoomId::SecondHome, .mission = RoomId::BuildingEntrance, .shop = RoomId::PizzaShop, .music = Music::Crystals, .maxPoints = 18'000, .mask = tonyMask, .letter = 10},
      {.name = "overdose", .intro = RoomId::ThirdHome, .mission = RoomId::ClinicEntrance, .shop = RoomId::VideoStore, .music = Music::Hotline, .maxPoints = 38'000, .mask = aubreyMask, .letter = 2},
      {.name = "decadence", .intro = RoomId::FourthHome, .mission = RoomId::VillaEntrance, .shop = RoomId::Bar, .music = Music::Hydrogen, .maxPoints = 47'000, .mask = donJuanMask, .letter = 5},
      {.name = "tension", .intro = RoomId::SecondDream, .mission = RoomId::BombHouseEntrance, .shop = RoomId::SecondStore, .music = Music::Paris2, .maxPoints = 50'000, .mask = grahamMask, .letter = 15, .part = &textdata::TextsT::part_two},
      {.name = "full-house", .intro = RoomId::SixthHome, .mission = RoomId::HouseEntrance, .shop = RoomId::SecondPizzaShop, .music = Music::Crystals, .maxPoints = 60'000, .mask = dennisMask, .letter = 12},
      {.name = "clean-hit", .intro = RoomId::SeventhHome, .mission = RoomId::HotelEntrance, .shop = RoomId::SecondVideoStore, .music = Music::Hotline, .maxPoints = 34'000, .mask = georgeMask, .letter = 8},
      {.name = "neighbors", .intro = RoomId::EighthHome, .mission = RoomId::CondoFloor1, .shop = RoomId::SecondBar, .music = Music::Hydrogen, .maxPoints = 58'000, .mask = tedMask, .letter = 9},
      {.name = "push-it", .intro = RoomId::ThirdDream, .mission = RoomId::ClubEntrance, .shop = RoomId::ThirdStore, .music = Music::Perturbator, .maxPoints = 70'000, .mask = rufusMask, .letter = 6, .part = &textdata::TextsT::part_three, .floors = club},
      {.name = "crackdown", .intro = RoomId::TenthHome, .mission = RoomId::DenEntrance, .shop = RoomId::ThirdPizzaShop, .music = Music::Crystals, .maxPoints = 68'000, .mask = ramiMask, .letter = 14},
      {.name = "hot-and-heavy", .intro = RoomId::EleventhHome, .mission = RoomId::SaunaEntrance, .shop = RoomId::ThirdVideoStore, .music = Music::Hotline, .maxPoints = 138'000, .mask = willemMask, .letter = 0, .floors = sauna},
      {.name = "deadline", .intro = RoomId::TwelfthHome, .mission = RoomId::OfficeEntrance, .shop = RoomId::ThirdBar, .music = Music::Hydrogen, .maxPoints = 74'000, .mask = peterMask, .letter = 7, .floors = office},
      // Nobody counts points in the hospital.
      {.name = "trauma", .intro = RoomId::HomecomingHall, .mission = RoomId::HospitalTalk, .shop = RoomId::Other, .music = Music::Flatline, .maxPoints = 0, .mask = noMask, .letter = 1, .part = &textdata::TextsT::part_four},
      {.name = "assault", .intro = RoomId::FourteenthHomeHall, .mission = RoomId::PoliceEntrance, .shop = RoomId::Other, .music = Music::Knock, .maxPoints = 100'000, .mask = zackMask, .letter = 3},
      {.name = "vengeance", .intro = RoomId::FifteenthHome, .mission = RoomId::MafiaClubEntrance, .shop = RoomId::Other, .music = Music::InnerAnimal, .maxPoints = 74'000, .mask = oscarMask, .letter = 4},
      // This chapter has no morning and ends with the credits.
      {.name = "showdown", .intro = RoomId::MansionEntrance, .mission = RoomId::MansionEntrance, .shop = RoomId::Other, .music = Music::TurfMain, .maxPoints = 0, .mask = noMask, .letter = 11},
      {.name = "safehouse", .intro = RoomId::BikerBar, .mission = RoomId::NoodleShop, .shop = RoomId::Other, .music = Music::ToTheTop, .maxPoints = 18'000, .mask = rickMask, .letter = {}, .part = &textdata::TextsT::part_five},
      {.name = "fun-and-games", .intro = RoomId::BikerHome, .mission = RoomId::ArcadeEntrance, .shop = RoomId::Other, .music = Music::Musikk2, .maxPoints = 50'000, .mask = brandonMask, .letter = {}},
      {.name = "prank-call", .intro = RoomId::SecondBikerHome, .mission = RoomId::PhoneRaidEntrance, .shop = RoomId::Other, .music = Music::Knock, .maxPoints = 0, .mask = noMask, .letter = {}},
      {.name = "resolution", .intro = RoomId::ThirdBikerHome, .mission = RoomId::JanitorsHouse, .shop = RoomId::Other, .music = Music::InnerAnimal, .maxPoints = 0, .mask = noMask, .letter = {}},
      {.name = "highball", .intro = RoomId::BowlingAlley, .mission = RoomId::BowlingAlley, .shop = RoomId::Other, .music = Music::Perturbator, .maxPoints = 0, .mask = noMask, .letter = {}, .bonus = true},
      {.name = "exposed", .intro = RoomId::GameExpo, .mission = RoomId::GameExpo, .shop = RoomId::Other, .music = Music::ToTheTop, .maxPoints = 0, .mask = noMask, .letter = {}, .bonus = true}}};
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
    case RoomId::ThirdDream:
    case RoomId::NinthHome:
    case RoomId::NinthHomeHall:
    case RoomId::ClubEntrance:
    case RoomId::ClubBasement:
    case RoomId::ClubUpstairs:
    case RoomId::ThirdStore: return Chapter::PushIt;
    case RoomId::TenthHome:
    case RoomId::TenthHomeHall:
    case RoomId::DenEntrance:
    case RoomId::DenFloor:
    case RoomId::ThirdPizzaShop: return Chapter::Crackdown;
    case RoomId::EleventhHome:
    case RoomId::EleventhHomeHall:
    case RoomId::SaunaEntrance:
    case RoomId::SaunaLeft:
    case RoomId::SaunaRight:
    case RoomId::SaunaUpstairs:
    case RoomId::ThirdVideoStore: return Chapter::HotAndHeavy;
    case RoomId::TwelfthHome:
    case RoomId::TwelfthHomeHall:
    case RoomId::OfficeEntrance:
    case RoomId::OfficeFloor2:
    case RoomId::OfficeFloor3:
    case RoomId::ThirdBar: return Chapter::Deadline;
    case RoomId::HomecomingHall:
    case RoomId::Homecoming:
    case RoomId::Coma:
    case RoomId::HospitalTalk:
    case RoomId::HospitalFloor:
    case RoomId::HospitalEntrance: return Chapter::Trauma;
    case RoomId::FourteenthHome:
    case RoomId::FourteenthHomeHall:
    case RoomId::PoliceEntrance:
    case RoomId::PoliceFloor2:
    case RoomId::PoliceFloor3: return Chapter::Assault;
    case RoomId::FifteenthHome:
    case RoomId::FifteenthHomeHall:
    case RoomId::MafiaClubEntrance:
    case RoomId::MafiaClubFloor2:
    case RoomId::MafiaClubFloor3: return Chapter::Vengeance;
    case RoomId::MansionEntrance:
    case RoomId::MansionHall:
    case RoomId::MansionBalcony: return Chapter::Showdown;
    case RoomId::BikerBar:
    case RoomId::NoodleShop: return Chapter::Safehouse;
    case RoomId::BikerHome:
    case RoomId::BikerHomeHall:
    case RoomId::ArcadeEntrance:
    case RoomId::ArcadeFloor: return Chapter::FunAndGames;
    case RoomId::SecondBikerHome:
    case RoomId::SecondBikerHomeHall:
    case RoomId::PhoneRaidEntrance:
    case RoomId::PhoneRaidOffice: return Chapter::PrankCall;
    case RoomId::ThirdBikerHome:
    case RoomId::ThirdBikerHomeHall:
    case RoomId::JanitorsHouse:
    case RoomId::Hideout: return Chapter::Resolution;
    case RoomId::BowlingAlley: return Chapter::Highball;
    case RoomId::GameExpo: return Chapter::Exposed;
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
