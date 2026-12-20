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
inline constexpr std::array storyRooms{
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
