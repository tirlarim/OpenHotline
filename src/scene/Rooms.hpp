#pragma once

#include "Chapter.hpp"
#include "RoomId.hpp"
#include "Sound.hpp"
#include "Texts.hpp"

#include <types/types.h>

#include <array>
#include <string>
#include <string_view>
#include <variant>

namespace oh {

// The part that a room has in the story or in a mission.
enum class RoomKind : u8 {
  // None of the kinds below, such as the rooms of the first mission and the screens.
  Plain,
  // The player walks up to three people with masks, who talk to him.
  Dream,
  // The apartment of the player, where a chapter begins, and the floor below it with his car.
  Home, HomeHall,
  // The place that the player visits after a mission.
  Shop,
  // The player is a patient with a headache, and nobody may see him.
  Hospital,
  // Any other place where the player only walks, looks and listens.
  Quiet,
  // Most buildings have two floors. The car waits at the entrance, and the mission ends upstairs.
  Entrance, UpperFloor,
  // The whole mission happens on this floor, which is also the entrance.
  OnlyFloor,
  // Other missions end when every floor of the building is clear, in any order. These are the floors without a car.
  OtherFloor,
  // The other floors of the buildings where the mission ends in a way of its own.
  SpecialFloor
};

// The buildings with rules that cover all of their floors.
enum class Building : u8 {
  Other,
  Hotel,
  // Four floors, one above the other. The mission ends on the last one, with a call.
  Condo,
  // The police storm the upper floor, which ends the mission.
  Den,
  Sauna,
  // Three floors, one above the other. The mission ends on the last one, in the office.
  MafiaClub
};

// The track of the chapter. In most missions it stops when the mission is done.
enum class ChapterMusic : u8 { Always, UntilDone };

struct RoomRecord {
  RoomId room;
  // The name of the GMX file. Only RoomId::Other has none.
  std::string_view file;
  // Only the rooms that the player walks through have a name and a title.
  std::string_view name = {};
  std::string textdata::RoomsT::*title = nullptr;
  // The rooms before the first mission and the screens belong to The Metro.
  Chapter chapter;
  RoomKind kind;
  Building building = Building::Other;
  // The player is the biker. He has his cleaver and three knives, and he takes no other weapon.
  bool biker = false;
  // Without anything, the room has no music. WalkRun::music() knows the scenes that change the track.
  std::variant<std::monostate, Music, ChapterMusic> music;
};

// One row for every RoomId, in the same order: RoomId.cpp checks this. A row that leaves out a field without a default
// value does not compile either.
#pragma clang diagnostic push
#pragma clang diagnostic error "-Wmissing-designated-field-initializers"
inline constexpr std::array roomTable{
    RoomRecord{.room = RoomId::Other, .file = "", .chapter = Chapter::Metro, .kind = RoomKind::Plain, .music = {}},
    RoomRecord{.room = RoomId::StationEntrance, .file = "rmTrainstationEntrance", .name = "station", .title = &textdata::RoomsT::station_entrance, .chapter = Chapter::Metro, .kind = RoomKind::Plain, .music = ChapterMusic::Always},
    RoomRecord{.room = RoomId::StationDownstairs, .file = "rmTrainstationDownstairs", .name = "station-downstairs", .title = &textdata::RoomsT::station_downstairs, .chapter = Chapter::Metro, .kind = RoomKind::Plain, .music = ChapterMusic::Always},
    RoomRecord{.room = RoomId::Alley, .file = "rmAlley", .name = "alley", .title = &textdata::RoomsT::alley, .chapter = Chapter::Metro, .kind = RoomKind::Plain, .music = Music::Static},
    RoomRecord{.room = RoomId::Score, .file = "rmScore", .chapter = Chapter::Metro, .kind = RoomKind::Plain, .music = {}},
    RoomRecord{.room = RoomId::Tutorial, .file = "rmTutorial", .name = "tutorial", .title = &textdata::RoomsT::tutorial, .chapter = Chapter::Metro, .kind = RoomKind::Plain, .music = Music::Static},
    RoomRecord{.room = RoomId::Dream, .file = "rmDream1", .name = "dream", .title = &textdata::RoomsT::dream, .chapter = Chapter::Metro, .kind = RoomKind::Dream, .music = Music::SilverLights},
    RoomRecord{.room = RoomId::Apartment, .file = "rmSequence1", .name = "apartment", .title = &textdata::RoomsT::apartment, .chapter = Chapter::Metro, .kind = RoomKind::Home, .music = Music::DeepCover},
    RoomRecord{.room = RoomId::ApartmentHall, .file = "rmSequence1Downstairs", .name = "apartment-hall", .title = &textdata::RoomsT::apartment_downstairs, .chapter = Chapter::Metro, .kind = RoomKind::HomeHall, .music = Music::DeepCover},
    RoomRecord{.room = RoomId::Store, .file = "rmStore1", .name = "store", .title = &textdata::RoomsT::store, .chapter = Chapter::Metro, .kind = RoomKind::Shop, .music = Music::Daisuke},
    RoomRecord{.room = RoomId::SecondHome, .file = "rmSequence2", .name = "apartment-2", .title = &textdata::RoomsT::apartment, .chapter = Chapter::NoTalk, .kind = RoomKind::Home, .music = Music::DeepCover},
    RoomRecord{.room = RoomId::SecondHomeHall, .file = "rmSequence2Downstairs", .name = "apartment-2-hall", .title = &textdata::RoomsT::apartment_downstairs, .chapter = Chapter::NoTalk, .kind = RoomKind::HomeHall, .music = Music::DeepCover},
    RoomRecord{.room = RoomId::BuildingEntrance, .file = "rmApartment1Entrance", .name = "building", .title = &textdata::RoomsT::building_entrance, .chapter = Chapter::NoTalk, .kind = RoomKind::Entrance, .music = ChapterMusic::UntilDone},
    RoomRecord{.room = RoomId::BuildingFloor, .file = "rmApartment1Upstairs", .name = "building-upstairs", .title = &textdata::RoomsT::building_upstairs, .chapter = Chapter::NoTalk, .kind = RoomKind::UpperFloor, .music = ChapterMusic::UntilDone},
    RoomRecord{.room = RoomId::PizzaShop, .file = "rmPizzaHut1", .name = "pizza-shop", .title = &textdata::RoomsT::pizza_shop, .chapter = Chapter::NoTalk, .kind = RoomKind::Shop, .music = Music::Daisuke},
    RoomRecord{.room = RoomId::ThirdHome, .file = "rmSequence3", .name = "apartment-3", .title = &textdata::RoomsT::apartment, .chapter = Chapter::Overdose, .kind = RoomKind::Home, .music = Music::DeepCover},
    RoomRecord{.room = RoomId::ThirdHomeHall, .file = "rmSequence3Downstairs", .name = "apartment-3-hall", .title = &textdata::RoomsT::apartment_downstairs, .chapter = Chapter::Overdose, .kind = RoomKind::HomeHall, .music = Music::DeepCover},
    RoomRecord{.room = RoomId::ClinicEntrance, .file = "rmApartment2Entrance", .name = "clinic", .title = &textdata::RoomsT::clinic_entrance, .chapter = Chapter::Overdose, .kind = RoomKind::Entrance, .music = ChapterMusic::UntilDone},
    RoomRecord{.room = RoomId::ClinicFloor, .file = "rmApartment2Upstairs", .name = "clinic-upstairs", .title = &textdata::RoomsT::clinic_upstairs, .chapter = Chapter::Overdose, .kind = RoomKind::UpperFloor, .music = ChapterMusic::UntilDone},
    RoomRecord{.room = RoomId::VideoStore, .file = "rmVideoStore1", .name = "video-store", .title = &textdata::RoomsT::video_store, .chapter = Chapter::Overdose, .kind = RoomKind::Shop, .music = Music::Daisuke},
    RoomRecord{.room = RoomId::FourthHome, .file = "rmSequence4", .name = "apartment-4", .title = &textdata::RoomsT::apartment, .chapter = Chapter::Decadence, .kind = RoomKind::Home, .music = Music::DeepCover},
    RoomRecord{.room = RoomId::FourthHomeHall, .file = "rmSequence4Downstairs", .name = "apartment-4-hall", .title = &textdata::RoomsT::apartment_downstairs, .chapter = Chapter::Decadence, .kind = RoomKind::HomeHall, .music = Music::DeepCover},
    RoomRecord{.room = RoomId::VillaEntrance, .file = "rmHouse1Downstairs", .name = "villa", .title = &textdata::RoomsT::villa_entrance, .chapter = Chapter::Decadence, .kind = RoomKind::Entrance, .music = ChapterMusic::UntilDone},
    RoomRecord{.room = RoomId::VillaFloor, .file = "rmHouse1Upstairs", .name = "villa-upstairs", .title = &textdata::RoomsT::villa_upstairs, .chapter = Chapter::Decadence, .kind = RoomKind::UpperFloor, .music = ChapterMusic::UntilDone},
    RoomRecord{.room = RoomId::Bar, .file = "rmBar1", .name = "bar", .title = &textdata::RoomsT::bar, .chapter = Chapter::Decadence, .kind = RoomKind::Shop, .music = Music::Daisuke},
    RoomRecord{.room = RoomId::SecondDream, .file = "rmDream2", .name = "dream-2", .title = &textdata::RoomsT::dream, .chapter = Chapter::Tension, .kind = RoomKind::Dream, .music = Music::SilverLights},
    RoomRecord{.room = RoomId::FifthHome, .file = "rmSequence5", .name = "apartment-5", .title = &textdata::RoomsT::apartment, .chapter = Chapter::Tension, .kind = RoomKind::Home, .music = Music::DeepCover},
    RoomRecord{.room = RoomId::FifthHomeHall, .file = "rmSequence5Downstairs", .name = "apartment-5-hall", .title = &textdata::RoomsT::apartment_downstairs, .chapter = Chapter::Tension, .kind = RoomKind::HomeHall, .music = Music::DeepCover},
    RoomRecord{.room = RoomId::BombHouseEntrance, .file = "rmHouse5Downstairs", .name = "bomb-house", .title = &textdata::RoomsT::bomb_house_entrance, .chapter = Chapter::Tension, .kind = RoomKind::Entrance, .music = ChapterMusic::UntilDone},
    RoomRecord{.room = RoomId::BombHouseFloor, .file = "rmHouse5Upstairs", .name = "bomb-house-upstairs", .title = &textdata::RoomsT::bomb_house_upstairs, .chapter = Chapter::Tension, .kind = RoomKind::UpperFloor, .music = ChapterMusic::UntilDone},
    RoomRecord{.room = RoomId::SecondStore, .file = "rmStore2", .name = "store-2", .title = &textdata::RoomsT::store, .chapter = Chapter::Tension, .kind = RoomKind::Shop, .music = Music::Daisuke},
    RoomRecord{.room = RoomId::SixthHome, .file = "rmSequence6", .name = "apartment-6", .title = &textdata::RoomsT::apartment, .chapter = Chapter::FullHouse, .kind = RoomKind::Home, .music = Music::DeepCover},
    RoomRecord{.room = RoomId::SixthHomeHall, .file = "rmSequence6Downstairs", .name = "apartment-6-hall", .title = &textdata::RoomsT::apartment_downstairs, .chapter = Chapter::FullHouse, .kind = RoomKind::HomeHall, .music = Music::DeepCover},
    RoomRecord{.room = RoomId::HouseEntrance, .file = "rmHouse2Downstairs", .name = "house", .title = &textdata::RoomsT::house_entrance, .chapter = Chapter::FullHouse, .kind = RoomKind::Entrance, .music = ChapterMusic::UntilDone},
    RoomRecord{.room = RoomId::HouseFloor, .file = "rmHouse2Upstairs", .name = "house-upstairs", .title = &textdata::RoomsT::house_upstairs, .chapter = Chapter::FullHouse, .kind = RoomKind::UpperFloor, .music = ChapterMusic::UntilDone},
    RoomRecord{.room = RoomId::Sewer, .file = "rmSecretSewer", .name = "sewer", .title = &textdata::RoomsT::sewer, .chapter = Chapter::FullHouse, .kind = RoomKind::Quiet, .music = Music::Static},
    RoomRecord{.room = RoomId::SecondPizzaShop, .file = "rmPizzaHut2", .name = "pizza-shop-2", .title = &textdata::RoomsT::pizza_shop, .chapter = Chapter::FullHouse, .kind = RoomKind::Shop, .music = Music::Daisuke},
    RoomRecord{.room = RoomId::SeventhHome, .file = "rmSequence7", .name = "apartment-7", .title = &textdata::RoomsT::apartment, .chapter = Chapter::CleanHit, .kind = RoomKind::Home, .music = Music::DeepCover},
    RoomRecord{.room = RoomId::SeventhHomeHall, .file = "rmSequence7Downstairs", .name = "apartment-7-hall", .title = &textdata::RoomsT::apartment_downstairs, .chapter = Chapter::CleanHit, .kind = RoomKind::HomeHall, .music = Music::DeepCover},
    RoomRecord{.room = RoomId::HotelEntrance, .file = "rmHotelEntrance", .name = "hotel", .title = &textdata::RoomsT::hotel_entrance, .chapter = Chapter::CleanHit, .kind = RoomKind::Entrance, .building = Building::Hotel, .music = ChapterMusic::UntilDone},
    RoomRecord{.room = RoomId::HotelSuite, .file = "rmHotelSuite", .name = "hotel-suite", .title = &textdata::RoomsT::hotel_suite, .chapter = Chapter::CleanHit, .kind = RoomKind::UpperFloor, .building = Building::Hotel, .music = ChapterMusic::UntilDone},
    RoomRecord{.room = RoomId::SecondVideoStore, .file = "rmVideoStore2", .name = "video-store-2", .title = &textdata::RoomsT::video_store, .chapter = Chapter::CleanHit, .kind = RoomKind::Shop, .music = Music::Daisuke},
    RoomRecord{.room = RoomId::EighthHome, .file = "rmSequence8", .name = "apartment-8", .title = &textdata::RoomsT::apartment, .chapter = Chapter::Neighbors, .kind = RoomKind::Home, .music = Music::DeepCover},
    RoomRecord{.room = RoomId::EighthHomeHall, .file = "rmSequence8Downstairs", .name = "apartment-8-hall", .title = &textdata::RoomsT::apartment_downstairs, .chapter = Chapter::Neighbors, .kind = RoomKind::HomeHall, .music = Music::DeepCover},
    RoomRecord{.room = RoomId::CondoFloor1, .file = "rmBuildingFloor1", .name = "condo", .title = &textdata::RoomsT::condo_1, .chapter = Chapter::Neighbors, .kind = RoomKind::Entrance, .building = Building::Condo, .music = ChapterMusic::Always},
    RoomRecord{.room = RoomId::CondoFloor2, .file = "rmBuildingFloor2", .name = "condo-2", .title = &textdata::RoomsT::condo_2, .chapter = Chapter::Neighbors, .kind = RoomKind::SpecialFloor, .building = Building::Condo, .music = ChapterMusic::Always},
    RoomRecord{.room = RoomId::CondoFloor3, .file = "rmBuildingFloor3", .name = "condo-3", .title = &textdata::RoomsT::condo_3, .chapter = Chapter::Neighbors, .kind = RoomKind::SpecialFloor, .building = Building::Condo, .music = ChapterMusic::Always},
    RoomRecord{.room = RoomId::CondoFloor4, .file = "rmBuildingFloor4", .name = "condo-4", .title = &textdata::RoomsT::condo_4, .chapter = Chapter::Neighbors, .kind = RoomKind::SpecialFloor, .building = Building::Condo, .music = ChapterMusic::Always},
    RoomRecord{.room = RoomId::PhoneCompanyEntrance, .file = "rmPhoneHomEntrance", .name = "phone-company", .title = &textdata::RoomsT::phone_company_entrance, .chapter = Chapter::Neighbors, .kind = RoomKind::Entrance, .music = Music::Static},
    RoomRecord{.room = RoomId::PhoneCompanyOffice, .file = "rmPhoneHomUpstairs", .name = "phone-company-office", .title = &textdata::RoomsT::phone_company_office, .chapter = Chapter::Neighbors, .kind = RoomKind::SpecialFloor, .music = Music::Static},
    RoomRecord{.room = RoomId::SecondBar, .file = "rmBar2", .name = "bar-2", .title = &textdata::RoomsT::bar, .chapter = Chapter::Neighbors, .kind = RoomKind::Shop, .music = Music::Daisuke},
    RoomRecord{.room = RoomId::ThirdDream, .file = "rmDream3", .name = "dream-3", .title = &textdata::RoomsT::dream, .chapter = Chapter::PushIt, .kind = RoomKind::Dream, .music = Music::SilverLights},
    RoomRecord{.room = RoomId::NinthHome, .file = "rmSequence9", .name = "apartment-9", .title = &textdata::RoomsT::apartment, .chapter = Chapter::PushIt, .kind = RoomKind::Home, .music = Music::DeepCover},
    RoomRecord{.room = RoomId::NinthHomeHall, .file = "rmSequence9Downstairs", .name = "apartment-9-hall", .title = &textdata::RoomsT::apartment_downstairs, .chapter = Chapter::PushIt, .kind = RoomKind::HomeHall, .music = Music::DeepCover},
    RoomRecord{.room = RoomId::ClubEntrance, .file = "rmHouse3Downstairs", .name = "club", .title = &textdata::RoomsT::club_entrance, .chapter = Chapter::PushIt, .kind = RoomKind::Entrance, .music = ChapterMusic::UntilDone},
    RoomRecord{.room = RoomId::ClubBasement, .file = "rmHouse3Basement", .name = "club-basement", .title = &textdata::RoomsT::club_basement, .chapter = Chapter::PushIt, .kind = RoomKind::OtherFloor, .music = ChapterMusic::UntilDone},
    RoomRecord{.room = RoomId::ClubUpstairs, .file = "rmHouse3Upstairs", .name = "club-upstairs", .title = &textdata::RoomsT::club_upstairs, .chapter = Chapter::PushIt, .kind = RoomKind::OtherFloor, .music = ChapterMusic::UntilDone},
    RoomRecord{.room = RoomId::ThirdStore, .file = "rmStore3", .name = "store-3", .title = &textdata::RoomsT::store, .chapter = Chapter::PushIt, .kind = RoomKind::Shop, .music = Music::Daisuke},
    RoomRecord{.room = RoomId::TenthHome, .file = "rmSequence10", .name = "apartment-10", .title = &textdata::RoomsT::apartment, .chapter = Chapter::Crackdown, .kind = RoomKind::Home, .music = Music::DeepCover},
    RoomRecord{.room = RoomId::TenthHomeHall, .file = "rmSequence10Downstairs", .name = "apartment-10-hall", .title = &textdata::RoomsT::apartment_downstairs, .chapter = Chapter::Crackdown, .kind = RoomKind::HomeHall, .music = Music::DeepCover},
    RoomRecord{.room = RoomId::DenEntrance, .file = "rmSwatDownstairs", .name = "den", .title = &textdata::RoomsT::den_entrance, .chapter = Chapter::Crackdown, .kind = RoomKind::Entrance, .building = Building::Den, .music = ChapterMusic::UntilDone},
    RoomRecord{.room = RoomId::DenFloor, .file = "rmSwatUpstairs", .name = "den-upstairs", .title = &textdata::RoomsT::den_upstairs, .chapter = Chapter::Crackdown, .kind = RoomKind::SpecialFloor, .building = Building::Den, .music = ChapterMusic::UntilDone},
    RoomRecord{.room = RoomId::ThirdPizzaShop, .file = "rmPizzaHut3", .name = "pizza-shop-3", .title = &textdata::RoomsT::pizza_shop, .chapter = Chapter::Crackdown, .kind = RoomKind::Shop, .music = Music::Daisuke},
    RoomRecord{.room = RoomId::EleventhHome, .file = "rmSequence11", .name = "apartment-11", .title = &textdata::RoomsT::apartment, .chapter = Chapter::HotAndHeavy, .kind = RoomKind::Home, .music = Music::DeepCover},
    RoomRecord{.room = RoomId::EleventhHomeHall, .file = "rmSequence11Downstairs", .name = "apartment-11-hall", .title = &textdata::RoomsT::apartment_downstairs, .chapter = Chapter::HotAndHeavy, .kind = RoomKind::HomeHall, .music = Music::DeepCover},
    RoomRecord{.room = RoomId::SaunaEntrance, .file = "rmHouse4Middle", .name = "sauna", .title = &textdata::RoomsT::sauna_entrance, .chapter = Chapter::HotAndHeavy, .kind = RoomKind::Entrance, .building = Building::Sauna, .music = ChapterMusic::UntilDone},
    RoomRecord{.room = RoomId::SaunaLeft, .file = "rmHouse4Left", .name = "sauna-left", .title = &textdata::RoomsT::sauna_left, .chapter = Chapter::HotAndHeavy, .kind = RoomKind::OtherFloor, .building = Building::Sauna, .music = ChapterMusic::UntilDone},
    RoomRecord{.room = RoomId::SaunaRight, .file = "rmHouse4Right", .name = "sauna-right", .title = &textdata::RoomsT::sauna_right, .chapter = Chapter::HotAndHeavy, .kind = RoomKind::OtherFloor, .building = Building::Sauna, .music = ChapterMusic::UntilDone},
    RoomRecord{.room = RoomId::SaunaUpstairs, .file = "rmHouse4Upstairs", .name = "sauna-upstairs", .title = &textdata::RoomsT::sauna_upstairs, .chapter = Chapter::HotAndHeavy, .kind = RoomKind::OtherFloor, .building = Building::Sauna, .music = ChapterMusic::UntilDone},
    RoomRecord{.room = RoomId::ThirdVideoStore, .file = "rmVideoStore3", .name = "video-store-3", .title = &textdata::RoomsT::video_store, .chapter = Chapter::HotAndHeavy, .kind = RoomKind::Shop, .music = Music::Daisuke},
    RoomRecord{.room = RoomId::TwelfthHome, .file = "rmSequence12", .name = "apartment-12", .title = &textdata::RoomsT::apartment, .chapter = Chapter::Deadline, .kind = RoomKind::Home, .music = Music::DeepCover},
    RoomRecord{.room = RoomId::TwelfthHomeHall, .file = "rmSequence12Downstairs", .name = "apartment-12-hall", .title = &textdata::RoomsT::apartment_downstairs, .chapter = Chapter::Deadline, .kind = RoomKind::HomeHall, .music = Music::DeepCover},
    RoomRecord{.room = RoomId::OfficeEntrance, .file = "rmOfficeEntrance", .name = "office", .title = &textdata::RoomsT::office_entrance, .chapter = Chapter::Deadline, .kind = RoomKind::Entrance, .music = ChapterMusic::UntilDone},
    RoomRecord{.room = RoomId::OfficeFloor2, .file = "rmOfficeFloor2", .name = "office-2", .title = &textdata::RoomsT::office_2, .chapter = Chapter::Deadline, .kind = RoomKind::OtherFloor, .music = ChapterMusic::UntilDone},
    RoomRecord{.room = RoomId::OfficeFloor3, .file = "rmOfficeFloor3", .name = "office-3", .title = &textdata::RoomsT::office_3, .chapter = Chapter::Deadline, .kind = RoomKind::OtherFloor, .music = ChapterMusic::UntilDone},
    RoomRecord{.room = RoomId::ThirdBar, .file = "rmBar3", .name = "bar-3", .title = &textdata::RoomsT::bar, .chapter = Chapter::Deadline, .kind = RoomKind::Shop, .music = Music::Daisuke},
    RoomRecord{.room = RoomId::HomecomingHall, .file = "rmSequence12bDownstairs", .name = "homecoming-hall", .title = &textdata::RoomsT::apartment_downstairs, .chapter = Chapter::Trauma, .kind = RoomKind::Quiet, .music = Music::TurfIntro},
    RoomRecord{.room = RoomId::Homecoming, .file = "rmSequence12b", .name = "homecoming", .title = &textdata::RoomsT::apartment, .chapter = Chapter::Trauma, .kind = RoomKind::Quiet, .music = Music::TurfIntro},
    RoomRecord{.room = RoomId::Coma, .file = "rmSequence12c", .name = "coma", .title = &textdata::RoomsT::coma, .chapter = Chapter::Trauma, .kind = RoomKind::Quiet, .music = Music::SilverLights},
    RoomRecord{.room = RoomId::HospitalTalk, .file = "rmHospitalCutscene", .name = "hospital-talk", .title = &textdata::RoomsT::hospital_room, .chapter = Chapter::Trauma, .kind = RoomKind::Hospital, .music = ChapterMusic::Always},
    RoomRecord{.room = RoomId::HospitalFloor, .file = "rmHospitalTopFloor", .name = "hospital", .title = &textdata::RoomsT::hospital_upstairs, .chapter = Chapter::Trauma, .kind = RoomKind::Hospital, .music = ChapterMusic::Always},
    RoomRecord{.room = RoomId::HospitalEntrance, .file = "rmHospitalEntrance", .name = "hospital-entrance", .title = &textdata::RoomsT::hospital_entrance, .chapter = Chapter::Trauma, .kind = RoomKind::Hospital, .music = ChapterMusic::Always},
    // The same track leads from the hospital to this morning.
    RoomRecord{.room = RoomId::FourteenthHome, .file = "rmSequence13", .name = "apartment-14", .title = &textdata::RoomsT::apartment, .chapter = Chapter::Assault, .kind = RoomKind::Home, .music = Music::TurfIntro},
    RoomRecord{.room = RoomId::FourteenthHomeHall, .file = "rmSequence13Downstairs", .name = "apartment-14-hall", .title = &textdata::RoomsT::apartment_downstairs, .chapter = Chapter::Assault, .kind = RoomKind::HomeHall, .music = Music::TurfIntro},
    RoomRecord{.room = RoomId::PoliceEntrance, .file = "rmPoliceHQFloor1", .name = "police", .title = &textdata::RoomsT::police_1, .chapter = Chapter::Assault, .kind = RoomKind::Entrance, .music = ChapterMusic::UntilDone},
    RoomRecord{.room = RoomId::PoliceFloor2, .file = "rmPoliceHQFloor2", .name = "police-2", .title = &textdata::RoomsT::police_2, .chapter = Chapter::Assault, .kind = RoomKind::OtherFloor, .music = ChapterMusic::UntilDone},
    RoomRecord{.room = RoomId::PoliceFloor3, .file = "rmPoliceHQFloor3", .name = "police-3", .title = &textdata::RoomsT::police_3, .chapter = Chapter::Assault, .kind = RoomKind::OtherFloor, .music = ChapterMusic::UntilDone},
    RoomRecord{.room = RoomId::FifteenthHome, .file = "rmSequence14", .name = "apartment-15", .title = &textdata::RoomsT::apartment, .chapter = Chapter::Vengeance, .kind = RoomKind::Home, .music = Music::DeepCover},
    RoomRecord{.room = RoomId::FifteenthHomeHall, .file = "rmSequence14Downstairs", .name = "apartment-15-hall", .title = &textdata::RoomsT::apartment_downstairs, .chapter = Chapter::Vengeance, .kind = RoomKind::HomeHall, .music = Music::DeepCover},
    RoomRecord{.room = RoomId::MafiaClubEntrance, .file = "rmBossClubFloor1", .name = "mafia-club", .title = &textdata::RoomsT::mafia_club_1, .chapter = Chapter::Vengeance, .kind = RoomKind::Entrance, .building = Building::MafiaClub, .music = ChapterMusic::UntilDone},
    RoomRecord{.room = RoomId::MafiaClubFloor2, .file = "rmBossClubFloor2", .name = "mafia-club-2", .title = &textdata::RoomsT::mafia_club_2, .chapter = Chapter::Vengeance, .kind = RoomKind::OtherFloor, .building = Building::MafiaClub, .music = ChapterMusic::UntilDone},
    RoomRecord{.room = RoomId::MafiaClubFloor3, .file = "rmBossClubFloor3", .name = "mafia-club-3", .title = &textdata::RoomsT::mafia_club_3, .chapter = Chapter::Vengeance, .kind = RoomKind::OtherFloor, .building = Building::MafiaClub, .music = ChapterMusic::UntilDone},
    RoomRecord{.room = RoomId::MansionEntrance, .file = "rmMansionEntrance", .name = "mansion", .title = &textdata::RoomsT::mansion_entrance, .chapter = Chapter::Showdown, .kind = RoomKind::Entrance, .music = ChapterMusic::UntilDone},
    RoomRecord{.room = RoomId::MansionHall, .file = "rmMansionMainHall", .name = "mansion-hall", .title = &textdata::RoomsT::mansion_hall, .chapter = Chapter::Showdown, .kind = RoomKind::OtherFloor, .music = ChapterMusic::Always},
    RoomRecord{.room = RoomId::MansionBalcony, .file = "rmMansionBalcony", .name = "mansion-balcony", .title = &textdata::RoomsT::mansion_balcony, .chapter = Chapter::Showdown, .kind = RoomKind::OtherFloor, .music = Music::Static},
    RoomRecord{.room = RoomId::BikerBar, .file = "rmMCBar", .name = "biker-bar", .title = &textdata::RoomsT::biker_bar, .chapter = Chapter::Safehouse, .kind = RoomKind::Quiet, .biker = true, .music = Music::ItsSafeNow},
    RoomRecord{.room = RoomId::NoodleShop, .file = "rmNoodleShop", .name = "noodle-shop", .title = &textdata::RoomsT::noodle_shop, .chapter = Chapter::Safehouse, .kind = RoomKind::Entrance, .biker = true, .music = ChapterMusic::UntilDone},
    RoomRecord{.room = RoomId::BikerHome, .file = "rmMCSequence2", .name = "biker-apartment", .title = &textdata::RoomsT::biker_apartment, .chapter = Chapter::FunAndGames, .kind = RoomKind::Home, .biker = true, .music = Music::ItsSafeNow},
    RoomRecord{.room = RoomId::BikerHomeHall, .file = "rmMCSequence2Downstairs", .name = "biker-apartment-hall", .title = &textdata::RoomsT::biker_apartment_downstairs, .chapter = Chapter::FunAndGames, .kind = RoomKind::HomeHall, .biker = true, .music = Music::ItsSafeNow},
    RoomRecord{.room = RoomId::ArcadeEntrance, .file = "rmArcadeDownstairs", .name = "arcade", .title = &textdata::RoomsT::arcade_entrance, .chapter = Chapter::FunAndGames, .kind = RoomKind::Entrance, .biker = true, .music = ChapterMusic::UntilDone},
    RoomRecord{.room = RoomId::ArcadeFloor, .file = "rmArcadeUpstairs", .name = "arcade-upstairs", .title = &textdata::RoomsT::arcade_upstairs, .chapter = Chapter::FunAndGames, .kind = RoomKind::UpperFloor, .biker = true, .music = ChapterMusic::UntilDone},
    RoomRecord{.room = RoomId::SecondBikerHome, .file = "rmMCSequence3", .name = "biker-apartment-2", .title = &textdata::RoomsT::biker_apartment_2, .chapter = Chapter::PrankCall, .kind = RoomKind::Home, .biker = true, .music = Music::ItsSafeNow},
    RoomRecord{.room = RoomId::SecondBikerHomeHall, .file = "rmMCSequence3Downstairs", .name = "biker-apartment-2-hall", .title = &textdata::RoomsT::biker_apartment_2_downstairs, .chapter = Chapter::PrankCall, .kind = RoomKind::HomeHall, .biker = true, .music = Music::ItsSafeNow},
    RoomRecord{.room = RoomId::PhoneRaidEntrance, .file = "rmPhoneHomEntranceBiker", .name = "phone-raid", .title = &textdata::RoomsT::phone_raid_entrance, .chapter = Chapter::PrankCall, .kind = RoomKind::Entrance, .biker = true, .music = ChapterMusic::UntilDone},
    RoomRecord{.room = RoomId::PhoneRaidOffice, .file = "rmPhoneHomUpstairsBiker", .name = "phone-raid-office", .title = &textdata::RoomsT::phone_raid_office, .chapter = Chapter::PrankCall, .kind = RoomKind::SpecialFloor, .biker = true, .music = ChapterMusic::UntilDone},
    RoomRecord{.room = RoomId::ThirdBikerHome, .file = "rmMCSequence4", .name = "biker-apartment-3", .title = &textdata::RoomsT::biker_apartment_3, .chapter = Chapter::Resolution, .kind = RoomKind::Home, .biker = true, .music = Music::ItsSafeNow},
    RoomRecord{.room = RoomId::ThirdBikerHomeHall, .file = "rmMCSequence4Downstairs", .name = "biker-apartment-3-hall", .title = &textdata::RoomsT::biker_apartment_3_downstairs, .chapter = Chapter::Resolution, .kind = RoomKind::HomeHall, .biker = true, .music = Music::ItsSafeNow},
    RoomRecord{.room = RoomId::JanitorsHouse, .file = "rmJanitors", .name = "janitors", .title = &textdata::RoomsT::janitors, .chapter = Chapter::Resolution, .kind = RoomKind::Quiet, .biker = true, .music = ChapterMusic::UntilDone},
    RoomRecord{.room = RoomId::Hideout, .file = "rmHideout", .name = "hideout", .title = &textdata::RoomsT::hideout, .chapter = Chapter::Resolution, .kind = RoomKind::Quiet, .biker = true, .music = ChapterMusic::UntilDone},
    RoomRecord{.room = RoomId::BowlingAlley, .file = "rmHighballer", .name = "bowling-alley", .title = &textdata::RoomsT::bowling_alley, .chapter = Chapter::Highball, .kind = RoomKind::OnlyFloor, .music = ChapterMusic::UntilDone},
    RoomRecord{.room = RoomId::GameExpo, .file = "rmEurogamer", .name = "game-expo", .title = &textdata::RoomsT::game_expo, .chapter = Chapter::Exposed, .kind = RoomKind::OnlyFloor, .music = ChapterMusic::UntilDone},
    RoomRecord{.room = RoomId::Startup, .file = "rmEnableSteam", .chapter = Chapter::Metro, .kind = RoomKind::Plain, .music = {}},
    RoomRecord{.room = RoomId::ScoreDetails, .file = "rmScoreDetails", .chapter = Chapter::Metro, .kind = RoomKind::Plain, .music = {}},
    RoomRecord{.room = RoomId::MaskUnlock, .file = "rmUnlock", .chapter = Chapter::Metro, .kind = RoomKind::Plain, .music = {}},
    RoomRecord{.room = RoomId::WeaponUnlock, .file = "rmWeaponUnlock", .chapter = Chapter::Metro, .kind = RoomKind::Plain, .music = {}},
};
#pragma clang diagnostic pop

constexpr const RoomRecord& recordOf(RoomId room) {
  return roomTable[static_cast<usize>(room)];
}

constexpr bool inDream(RoomId room) { return recordOf(room).kind == RoomKind::Dream; }
constexpr bool atHome(RoomId room) { return recordOf(room).kind == RoomKind::Home; }
constexpr bool inHomeHall(RoomId room) { return recordOf(room).kind == RoomKind::HomeHall; }
constexpr bool inShop(RoomId room) { return recordOf(room).kind == RoomKind::Shop; }
constexpr bool inHospital(RoomId room) { return recordOf(room).kind == RoomKind::Hospital; }
constexpr bool withBiker(RoomId room) { return recordOf(room).biker; }

// The player only walks, looks and listens here. GMX uses objPlayerMouseHouse.
constexpr bool peaceful(RoomId room) {
  return inDream(room) || atHome(room) || inHomeHall(room) || inShop(room) || inHospital(room) || recordOf(room).kind == RoomKind::Quiet;
}

constexpr bool onOnlyFloor(RoomId room) { return recordOf(room).kind == RoomKind::OnlyFloor; }
constexpr bool inEntrance(RoomId room) { return recordOf(room).kind == RoomKind::Entrance || onOnlyFloor(room); }
constexpr bool onUpperFloor(RoomId room) { return recordOf(room).kind == RoomKind::UpperFloor; }
constexpr bool onOtherFloor(RoomId room) { return recordOf(room).kind == RoomKind::OtherFloor; }
constexpr bool inBuilding(RoomId room) {
  return inEntrance(room) || onUpperFloor(room) || onOtherFloor(room) || recordOf(room).kind == RoomKind::SpecialFloor;
}

constexpr bool inHotel(RoomId room) { return recordOf(room).building == Building::Hotel; }
constexpr bool inCondo(RoomId room) { return recordOf(room).building == Building::Condo; }
constexpr bool inDen(RoomId room) { return recordOf(room).building == Building::Den; }
constexpr bool inSauna(RoomId room) { return recordOf(room).building == Building::Sauna; }
constexpr bool inMafiaClub(RoomId room) { return recordOf(room).building == Building::MafiaClub; }

}
