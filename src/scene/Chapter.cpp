#include "Chapter.hpp"

#include "Mask.hpp"
#include "Rooms.hpp"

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
  return recordOf(room).chapter;
}

}
