#pragma once

#include <array>
#include <filesystem>
#include <optional>
#include <string_view>

namespace oh {

// The GMX rooms with their own gameplay rules. Every other room is a plain walk-through.
enum class RoomId {
  Other, StationEntrance, StationDownstairs, Alley, Score, Tutorial, Dream, Apartment, ApartmentHall, Store,
  // The second chapter: the same apartment on another day, and the building of the mission.
  SecondHome, SecondHomeHall, BuildingEntrance, BuildingFloor, PizzaShop,
  // The third chapter.
  ThirdHome, ThirdHomeHall, ClinicEntrance, ClinicFloor, VideoStore,
  // The fourth chapter.
  FourthHome, FourthHomeHall, VillaEntrance, VillaFloor, Bar,
  // The fifth chapter: another dream, and a house with a bomb.
  SecondDream, FifthHome, FifthHomeHall, BombHouseEntrance, BombHouseFloor, SecondStore,
  // The sixth chapter, with a secret sewer below the house.
  SixthHome, SixthHomeHall, HouseEntrance, HouseFloor, Sewer, SecondPizzaShop,
  // The seventh chapter, with elevators between its floors.
  SeventhHome, SeventhHomeHall, HotelEntrance, HotelSuite, SecondVideoStore,
  // The eighth chapter: four floors of a house, and then a telephone company.
  EighthHome, EighthHomeHall, CondoFloor1, CondoFloor2, CondoFloor3, CondoFloor4, PhoneCompanyEntrance, PhoneCompanyOffice, SecondBar,
  // The ninth chapter: a third dream and a club with three floors.
  ThirdDream, NinthHome, NinthHomeHall, ClubEntrance, ClubBasement, ClubUpstairs, ThirdStore,
  // The tenth chapter: a den of drug dealers.
  TenthHome, TenthHomeHall, DenEntrance, DenFloor, ThirdPizzaShop,
  // The eleventh chapter: a sauna with four parts.
  EleventhHome, EleventhHomeHall, SaunaEntrance, SaunaLeft, SaunaRight, SaunaUpstairs, ThirdVideoStore,
  // The twelfth chapter: an office with three floors.
  TwelfthHome, TwelfthHomeHall, OfficeEntrance, OfficeFloor2, OfficeFloor3, ThirdBar,
  // The thirteenth chapter: the player comes home to a murderer, dreams in a coma, and leaves the hospital.
  HomecomingHall, Homecoming, Coma, HospitalTalk, HospitalFloor, HospitalEntrance,
  // The fourteenth chapter: a police station with three floors.
  FourteenthHome, FourteenthHomeHall, PoliceEntrance, PoliceFloor2, PoliceFloor3,
  // The fifteenth chapter: the club of the mafia, with three floors.
  FifteenthHome, FifteenthHomeHall, MafiaClubEntrance, MafiaClubFloor2, MafiaClubFloor3,
  // The last chapter: the mansion of the mafia.
  MansionEntrance, MansionHall, MansionBalcony,
  // The biker, two months earlier. The sixteenth chapter: a man in a bar talks, and somebody hides in a restaurant.
  BikerBar, NoodleShop,
  // The seventeenth chapter: his own flat, and an arcade with two floors.
  BikerHome, BikerHomeHall, ArcadeEntrance, ArcadeFloor,
  // The eighteenth chapter: the telephone company again, and somebody comes for the biker.
  SecondBikerHome, SecondBikerHomeHall, PhoneRaidEntrance, PhoneRaidOffice,
  // The nineteenth chapter: the janitors behind all of this, and their hideout in the sewer.
  ThirdBikerHome, ThirdBikerHomeHall, JanitorsHouse, Hideout,
  // Two bonus chapters of the first player. They open together with Showdown.
  BowlingAlley, GameExpo,
  // The game reads only the size and the view of these rooms.
  Startup, ScoreDetails, MaskUnlock, WeaponUnlock
};

// Every room that the player can walk through, in the order of the story. Command-line numbers follow this order.
inline constexpr std::array walkRooms{
    RoomId::Tutorial, RoomId::Dream, RoomId::Apartment, RoomId::ApartmentHall, RoomId::StationEntrance, RoomId::StationDownstairs,
    RoomId::Alley, RoomId::Store, RoomId::SecondHome, RoomId::SecondHomeHall, RoomId::BuildingEntrance, RoomId::BuildingFloor,
    RoomId::PizzaShop, RoomId::ThirdHome, RoomId::ThirdHomeHall, RoomId::ClinicEntrance, RoomId::ClinicFloor, RoomId::VideoStore,
    RoomId::FourthHome, RoomId::FourthHomeHall, RoomId::VillaEntrance, RoomId::VillaFloor, RoomId::Bar,
    RoomId::SecondDream, RoomId::FifthHome, RoomId::FifthHomeHall, RoomId::BombHouseEntrance, RoomId::BombHouseFloor, RoomId::SecondStore,
    RoomId::SixthHome, RoomId::SixthHomeHall, RoomId::HouseEntrance, RoomId::HouseFloor, RoomId::Sewer, RoomId::SecondPizzaShop,
    RoomId::SeventhHome, RoomId::SeventhHomeHall, RoomId::HotelEntrance, RoomId::HotelSuite, RoomId::SecondVideoStore,
    RoomId::EighthHome, RoomId::EighthHomeHall, RoomId::CondoFloor1, RoomId::CondoFloor2, RoomId::CondoFloor3, RoomId::CondoFloor4,
    RoomId::PhoneCompanyEntrance, RoomId::PhoneCompanyOffice, RoomId::SecondBar,
    RoomId::ThirdDream, RoomId::NinthHome, RoomId::NinthHomeHall, RoomId::ClubEntrance, RoomId::ClubBasement, RoomId::ClubUpstairs, RoomId::ThirdStore,
    RoomId::TenthHome, RoomId::TenthHomeHall, RoomId::DenEntrance, RoomId::DenFloor, RoomId::ThirdPizzaShop,
    RoomId::EleventhHome, RoomId::EleventhHomeHall, RoomId::SaunaEntrance, RoomId::SaunaLeft, RoomId::SaunaRight, RoomId::SaunaUpstairs, RoomId::ThirdVideoStore,
    RoomId::TwelfthHome, RoomId::TwelfthHomeHall, RoomId::OfficeEntrance, RoomId::OfficeFloor2, RoomId::OfficeFloor3, RoomId::ThirdBar,
    RoomId::HomecomingHall, RoomId::Homecoming, RoomId::Coma, RoomId::HospitalTalk, RoomId::HospitalFloor, RoomId::HospitalEntrance,
    RoomId::FourteenthHomeHall, RoomId::FourteenthHome, RoomId::PoliceEntrance, RoomId::PoliceFloor2, RoomId::PoliceFloor3,
    RoomId::FifteenthHome, RoomId::FifteenthHomeHall, RoomId::MafiaClubEntrance, RoomId::MafiaClubFloor2, RoomId::MafiaClubFloor3,
    RoomId::MansionEntrance, RoomId::MansionHall, RoomId::MansionBalcony,
    RoomId::BikerBar, RoomId::NoodleShop, RoomId::BikerHome, RoomId::BikerHomeHall, RoomId::ArcadeEntrance, RoomId::ArcadeFloor,
    RoomId::SecondBikerHome, RoomId::SecondBikerHomeHall, RoomId::PhoneRaidEntrance, RoomId::PhoneRaidOffice,
    RoomId::ThirdBikerHome, RoomId::ThirdBikerHomeHall, RoomId::JanitorsHouse, RoomId::Hideout,
    RoomId::BowlingAlley, RoomId::GameExpo};

// The player walks up to three people with masks, who talk to him.
constexpr bool inDream(RoomId room) {
  return room == RoomId::Dream || room == RoomId::SecondDream || room == RoomId::ThirdDream;
}

// The apartment of the player, where a chapter begins, and the floor below it with his car.
constexpr bool atHome(RoomId room) {
  return room == RoomId::Apartment || room == RoomId::SecondHome || room == RoomId::ThirdHome || room == RoomId::FourthHome ||
         room == RoomId::FifthHome || room == RoomId::SixthHome || room == RoomId::SeventhHome || room == RoomId::EighthHome ||
         room == RoomId::NinthHome || room == RoomId::TenthHome || room == RoomId::EleventhHome || room == RoomId::TwelfthHome ||
         room == RoomId::FourteenthHome || room == RoomId::FifteenthHome || room == RoomId::BikerHome ||
         room == RoomId::SecondBikerHome || room == RoomId::ThirdBikerHome;
}
constexpr bool inHomeHall(RoomId room) {
  return room == RoomId::ApartmentHall || room == RoomId::SecondHomeHall || room == RoomId::ThirdHomeHall ||
         room == RoomId::FourthHomeHall || room == RoomId::FifthHomeHall || room == RoomId::SixthHomeHall ||
         room == RoomId::SeventhHomeHall || room == RoomId::EighthHomeHall || room == RoomId::NinthHomeHall ||
         room == RoomId::TenthHomeHall || room == RoomId::EleventhHomeHall || room == RoomId::TwelfthHomeHall ||
         room == RoomId::FourteenthHomeHall || room == RoomId::FifteenthHomeHall || room == RoomId::BikerHomeHall ||
         room == RoomId::SecondBikerHomeHall || room == RoomId::ThirdBikerHomeHall;
}

// The place that the player visits after a mission.
constexpr bool inShop(RoomId room) {
  return room == RoomId::Store || room == RoomId::PizzaShop || room == RoomId::VideoStore || room == RoomId::Bar ||
         room == RoomId::SecondStore || room == RoomId::SecondPizzaShop || room == RoomId::SecondVideoStore ||
         room == RoomId::SecondBar || room == RoomId::ThirdStore || room == RoomId::ThirdPizzaShop || room == RoomId::ThirdVideoStore ||
         room == RoomId::ThirdBar;
}

// The player is the biker. He has his cleaver and three knives, and he takes no other weapon.
constexpr bool withBiker(RoomId room) {
  return room == RoomId::BikerBar || room == RoomId::NoodleShop || room == RoomId::BikerHome || room == RoomId::BikerHomeHall ||
         room == RoomId::ArcadeEntrance || room == RoomId::ArcadeFloor || room == RoomId::SecondBikerHome || room == RoomId::SecondBikerHomeHall ||
         room == RoomId::PhoneRaidEntrance || room == RoomId::PhoneRaidOffice || room == RoomId::ThirdBikerHome || room == RoomId::ThirdBikerHomeHall ||
         room == RoomId::JanitorsHouse || room == RoomId::Hideout;
}

// The player is a patient with a headache, and nobody may see him.
constexpr bool inHospital(RoomId room) {
  return room == RoomId::HospitalTalk || room == RoomId::HospitalFloor || room == RoomId::HospitalEntrance;
}

// The player only walks, looks and listens here. GMX uses objPlayerMouseHouse.
constexpr bool peaceful(RoomId room) {
  return inDream(room) || room == RoomId::Sewer || inShop(room) || atHome(room) || inHomeHall(room) ||
         room == RoomId::HomecomingHall || room == RoomId::Homecoming || room == RoomId::Coma || inHospital(room) || room == RoomId::BikerBar ||
         room == RoomId::JanitorsHouse || room == RoomId::Hideout;
}

// Most buildings have two floors. The car waits at the entrance, and the mission ends upstairs.
constexpr bool inEntrance(RoomId room) {
  return room == RoomId::BuildingEntrance || room == RoomId::ClinicEntrance || room == RoomId::VillaEntrance ||
         room == RoomId::BombHouseEntrance || room == RoomId::HouseEntrance || room == RoomId::HotelEntrance ||
         room == RoomId::CondoFloor1 || room == RoomId::PhoneCompanyEntrance || room == RoomId::ClubEntrance ||
         room == RoomId::DenEntrance || room == RoomId::SaunaEntrance || room == RoomId::OfficeEntrance ||
         room == RoomId::PoliceEntrance || room == RoomId::MafiaClubEntrance || room == RoomId::MansionEntrance ||
         room == RoomId::NoodleShop || room == RoomId::ArcadeEntrance || room == RoomId::PhoneRaidEntrance || room == RoomId::BowlingAlley || room == RoomId::GameExpo;
}
constexpr bool onUpperFloor(RoomId room) {
  return room == RoomId::BuildingFloor || room == RoomId::ClinicFloor || room == RoomId::VillaFloor ||
         room == RoomId::BombHouseFloor || room == RoomId::HouseFloor || room == RoomId::HotelSuite ||
         room == RoomId::ArcadeFloor;
}
// The whole mission happens on this floor.
constexpr bool onOnlyFloor(RoomId room) {
  return room == RoomId::BowlingAlley || room == RoomId::GameExpo;
}
constexpr bool inHotel(RoomId room) {
  return room == RoomId::HotelEntrance || room == RoomId::HotelSuite;
}
// The police storm the upper floor, which ends the mission.
constexpr bool inDen(RoomId room) {
  return room == RoomId::DenEntrance || room == RoomId::DenFloor;
}
// Four floors, one above the other. The mission ends on the last one, with a call.
constexpr bool inCondo(RoomId room) {
  return room == RoomId::CondoFloor1 || room == RoomId::CondoFloor2 || room == RoomId::CondoFloor3 || room == RoomId::CondoFloor4;
}
// Other missions end when every floor of the building is clear, in any order. These are the floors without a car.
constexpr bool onOtherFloor(RoomId room) {
  return room == RoomId::ClubBasement || room == RoomId::ClubUpstairs || room == RoomId::SaunaLeft || room == RoomId::SaunaRight ||
         room == RoomId::SaunaUpstairs || room == RoomId::OfficeFloor2 || room == RoomId::OfficeFloor3 ||
         room == RoomId::PoliceFloor2 || room == RoomId::PoliceFloor3 || room == RoomId::MafiaClubFloor2 || room == RoomId::MafiaClubFloor3 ||
         room == RoomId::MansionHall || room == RoomId::MansionBalcony;
}
constexpr bool inSauna(RoomId room) {
  return room == RoomId::SaunaEntrance || room == RoomId::SaunaLeft || room == RoomId::SaunaRight || room == RoomId::SaunaUpstairs;
}
// Three floors, one above the other. The mission ends on the last one, in the office.
constexpr bool inMafiaClub(RoomId room) {
  return room == RoomId::MafiaClubEntrance || room == RoomId::MafiaClubFloor2 || room == RoomId::MafiaClubFloor3;
}
constexpr bool inBuilding(RoomId room) {
  return inEntrance(room) || onUpperFloor(room) || inCondo(room) || inDen(room) || onOtherFloor(room) || room == RoomId::PhoneCompanyOffice || room == RoomId::PhoneRaidOffice;
}

RoomId roomIdOf(const std::filesystem::path& room);
std::filesystem::path roomPath(const std::filesystem::path& directory, RoomId room);
// For the title of the window, in the current language.
std::string_view roomTitle(RoomId room);
// The short name of a walk room for the command line.
std::string_view roomName(RoomId room);
// Accepts the number or the short name of a walk room, or the name of a chapter for the first room of its mission.
// Case does not matter, and words can be separated by spaces, hyphens or underscores.
std::optional<RoomId> findRoom(std::string_view choice);

}
