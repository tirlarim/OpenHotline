#include "RoomId.hpp"

#include "Chapter.hpp"
#include "Texts.hpp"
#include "errors/RuntimeError.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <string>
#include <system_error>

namespace oh {
namespace {

struct RoomName {
  RoomId room;
  std::string_view file;
  // Only the rooms that the player walks through have a name and a title.
  std::string_view name = {};
  std::string textdata::RoomsT::*title = nullptr;
};

constexpr std::array roomNames{
    RoomName{RoomId::StationEntrance, "rmTrainstationEntrance", "station", &textdata::RoomsT::station_entrance},
    RoomName{RoomId::StationDownstairs, "rmTrainstationDownstairs", "station-downstairs", &textdata::RoomsT::station_downstairs},
    RoomName{RoomId::Alley, "rmAlley", "alley", &textdata::RoomsT::alley},
    RoomName{RoomId::Tutorial, "rmTutorial", "tutorial", &textdata::RoomsT::tutorial},
    RoomName{RoomId::Dream, "rmDream1", "dream", &textdata::RoomsT::dream},
    RoomName{RoomId::Apartment, "rmSequence1", "apartment", &textdata::RoomsT::apartment},
    RoomName{RoomId::ApartmentHall, "rmSequence1Downstairs", "apartment-hall", &textdata::RoomsT::apartment_downstairs},
    RoomName{RoomId::Store, "rmStore1", "store", &textdata::RoomsT::store},
    RoomName{RoomId::SecondHome, "rmSequence2", "apartment-2", &textdata::RoomsT::apartment},
    RoomName{RoomId::SecondHomeHall, "rmSequence2Downstairs", "apartment-2-hall", &textdata::RoomsT::apartment_downstairs},
    RoomName{RoomId::BuildingEntrance, "rmApartment1Entrance", "building", &textdata::RoomsT::building_entrance},
    RoomName{RoomId::BuildingFloor, "rmApartment1Upstairs", "building-upstairs", &textdata::RoomsT::building_upstairs},
    RoomName{RoomId::PizzaShop, "rmPizzaHut1", "pizza-shop", &textdata::RoomsT::pizza_shop},
    RoomName{RoomId::ThirdHome, "rmSequence3", "apartment-3", &textdata::RoomsT::apartment},
    RoomName{RoomId::ThirdHomeHall, "rmSequence3Downstairs", "apartment-3-hall", &textdata::RoomsT::apartment_downstairs},
    RoomName{RoomId::ClinicEntrance, "rmApartment2Entrance", "clinic", &textdata::RoomsT::clinic_entrance},
    RoomName{RoomId::ClinicFloor, "rmApartment2Upstairs", "clinic-upstairs", &textdata::RoomsT::clinic_upstairs},
    RoomName{RoomId::VideoStore, "rmVideoStore1", "video-store", &textdata::RoomsT::video_store},
    RoomName{RoomId::FourthHome, "rmSequence4", "apartment-4", &textdata::RoomsT::apartment},
    RoomName{RoomId::FourthHomeHall, "rmSequence4Downstairs", "apartment-4-hall", &textdata::RoomsT::apartment_downstairs},
    RoomName{RoomId::VillaEntrance, "rmHouse1Downstairs", "villa", &textdata::RoomsT::villa_entrance},
    RoomName{RoomId::VillaFloor, "rmHouse1Upstairs", "villa-upstairs", &textdata::RoomsT::villa_upstairs},
    RoomName{RoomId::Bar, "rmBar1", "bar", &textdata::RoomsT::bar},
    RoomName{RoomId::SecondDream, "rmDream2", "dream-2", &textdata::RoomsT::dream},
    RoomName{RoomId::FifthHome, "rmSequence5", "apartment-5", &textdata::RoomsT::apartment},
    RoomName{RoomId::FifthHomeHall, "rmSequence5Downstairs", "apartment-5-hall", &textdata::RoomsT::apartment_downstairs},
    RoomName{RoomId::BombHouseEntrance, "rmHouse5Downstairs", "bomb-house", &textdata::RoomsT::bomb_house_entrance},
    RoomName{RoomId::BombHouseFloor, "rmHouse5Upstairs", "bomb-house-upstairs", &textdata::RoomsT::bomb_house_upstairs},
    RoomName{RoomId::SecondStore, "rmStore2", "store-2", &textdata::RoomsT::store},
    RoomName{RoomId::SixthHome, "rmSequence6", "apartment-6", &textdata::RoomsT::apartment},
    RoomName{RoomId::SixthHomeHall, "rmSequence6Downstairs", "apartment-6-hall", &textdata::RoomsT::apartment_downstairs},
    RoomName{RoomId::HouseEntrance, "rmHouse2Downstairs", "house", &textdata::RoomsT::house_entrance},
    RoomName{RoomId::HouseFloor, "rmHouse2Upstairs", "house-upstairs", &textdata::RoomsT::house_upstairs},
    RoomName{RoomId::Sewer, "rmSecretSewer", "sewer", &textdata::RoomsT::sewer},
    RoomName{RoomId::SecondPizzaShop, "rmPizzaHut2", "pizza-shop-2", &textdata::RoomsT::pizza_shop},
    RoomName{RoomId::SeventhHome, "rmSequence7", "apartment-7", &textdata::RoomsT::apartment},
    RoomName{RoomId::SeventhHomeHall, "rmSequence7Downstairs", "apartment-7-hall", &textdata::RoomsT::apartment_downstairs},
    RoomName{RoomId::HotelEntrance, "rmHotelEntrance", "hotel", &textdata::RoomsT::hotel_entrance},
    RoomName{RoomId::HotelSuite, "rmHotelSuite", "hotel-suite", &textdata::RoomsT::hotel_suite},
    RoomName{RoomId::SecondVideoStore, "rmVideoStore2", "video-store-2", &textdata::RoomsT::video_store},
    RoomName{RoomId::EighthHome, "rmSequence8", "apartment-8", &textdata::RoomsT::apartment},
    RoomName{RoomId::EighthHomeHall, "rmSequence8Downstairs", "apartment-8-hall", &textdata::RoomsT::apartment_downstairs},
    RoomName{RoomId::CondoFloor1, "rmBuildingFloor1", "condo", &textdata::RoomsT::condo_1},
    RoomName{RoomId::CondoFloor2, "rmBuildingFloor2", "condo-2", &textdata::RoomsT::condo_2},
    RoomName{RoomId::CondoFloor3, "rmBuildingFloor3", "condo-3", &textdata::RoomsT::condo_3},
    RoomName{RoomId::CondoFloor4, "rmBuildingFloor4", "condo-4", &textdata::RoomsT::condo_4},
    RoomName{RoomId::PhoneCompanyEntrance, "rmPhoneHomEntrance", "phone-company", &textdata::RoomsT::phone_company_entrance},
    RoomName{RoomId::PhoneCompanyOffice, "rmPhoneHomUpstairs", "phone-company-office", &textdata::RoomsT::phone_company_office},
    RoomName{RoomId::SecondBar, "rmBar2", "bar-2", &textdata::RoomsT::bar},
    RoomName{RoomId::ThirdDream, "rmDream3", "dream-3", &textdata::RoomsT::dream},
    RoomName{RoomId::NinthHome, "rmSequence9", "apartment-9", &textdata::RoomsT::apartment},
    RoomName{RoomId::NinthHomeHall, "rmSequence9Downstairs", "apartment-9-hall", &textdata::RoomsT::apartment_downstairs},
    RoomName{RoomId::ClubEntrance, "rmHouse3Downstairs", "club", &textdata::RoomsT::club_entrance},
    RoomName{RoomId::ClubBasement, "rmHouse3Basement", "club-basement", &textdata::RoomsT::club_basement},
    RoomName{RoomId::ClubUpstairs, "rmHouse3Upstairs", "club-upstairs", &textdata::RoomsT::club_upstairs},
    RoomName{RoomId::ThirdStore, "rmStore3", "store-3", &textdata::RoomsT::store},
    RoomName{RoomId::TenthHome, "rmSequence10", "apartment-10", &textdata::RoomsT::apartment},
    RoomName{RoomId::TenthHomeHall, "rmSequence10Downstairs", "apartment-10-hall", &textdata::RoomsT::apartment_downstairs},
    RoomName{RoomId::DenEntrance, "rmSwatDownstairs", "den", &textdata::RoomsT::den_entrance},
    RoomName{RoomId::DenFloor, "rmSwatUpstairs", "den-upstairs", &textdata::RoomsT::den_upstairs},
    RoomName{RoomId::ThirdPizzaShop, "rmPizzaHut3", "pizza-shop-3", &textdata::RoomsT::pizza_shop},
    RoomName{RoomId::EleventhHome, "rmSequence11", "apartment-11", &textdata::RoomsT::apartment},
    RoomName{RoomId::EleventhHomeHall, "rmSequence11Downstairs", "apartment-11-hall", &textdata::RoomsT::apartment_downstairs},
    RoomName{RoomId::SaunaEntrance, "rmHouse4Middle", "sauna", &textdata::RoomsT::sauna_entrance},
    RoomName{RoomId::SaunaLeft, "rmHouse4Left", "sauna-left", &textdata::RoomsT::sauna_left},
    RoomName{RoomId::SaunaRight, "rmHouse4Right", "sauna-right", &textdata::RoomsT::sauna_right},
    RoomName{RoomId::SaunaUpstairs, "rmHouse4Upstairs", "sauna-upstairs", &textdata::RoomsT::sauna_upstairs},
    RoomName{RoomId::ThirdVideoStore, "rmVideoStore3", "video-store-3", &textdata::RoomsT::video_store},
    RoomName{RoomId::TwelfthHome, "rmSequence12", "apartment-12", &textdata::RoomsT::apartment},
    RoomName{RoomId::TwelfthHomeHall, "rmSequence12Downstairs", "apartment-12-hall", &textdata::RoomsT::apartment_downstairs},
    RoomName{RoomId::OfficeEntrance, "rmOfficeEntrance", "office", &textdata::RoomsT::office_entrance},
    RoomName{RoomId::OfficeFloor2, "rmOfficeFloor2", "office-2", &textdata::RoomsT::office_2},
    RoomName{RoomId::OfficeFloor3, "rmOfficeFloor3", "office-3", &textdata::RoomsT::office_3},
    RoomName{RoomId::ThirdBar, "rmBar3", "bar-3", &textdata::RoomsT::bar},
    RoomName{RoomId::HomecomingHall, "rmSequence12bDownstairs", "homecoming-hall", &textdata::RoomsT::apartment_downstairs},
    RoomName{RoomId::Homecoming, "rmSequence12b", "homecoming", &textdata::RoomsT::apartment},
    RoomName{RoomId::Coma, "rmSequence12c", "coma", &textdata::RoomsT::coma},
    RoomName{RoomId::HospitalTalk, "rmHospitalCutscene", "hospital-talk", &textdata::RoomsT::hospital_room},
    RoomName{RoomId::HospitalFloor, "rmHospitalTopFloor", "hospital", &textdata::RoomsT::hospital_upstairs},
    RoomName{RoomId::HospitalEntrance, "rmHospitalEntrance", "hospital-entrance", &textdata::RoomsT::hospital_entrance},
    RoomName{RoomId::FourteenthHome, "rmSequence13", "apartment-14", &textdata::RoomsT::apartment},
    RoomName{RoomId::FourteenthHomeHall, "rmSequence13Downstairs", "apartment-14-hall", &textdata::RoomsT::apartment_downstairs},
    RoomName{RoomId::PoliceEntrance, "rmPoliceHQFloor1", "police", &textdata::RoomsT::police_1},
    RoomName{RoomId::PoliceFloor2, "rmPoliceHQFloor2", "police-2", &textdata::RoomsT::police_2},
    RoomName{RoomId::PoliceFloor3, "rmPoliceHQFloor3", "police-3", &textdata::RoomsT::police_3},
    RoomName{RoomId::FifteenthHome, "rmSequence14", "apartment-15", &textdata::RoomsT::apartment},
    RoomName{RoomId::FifteenthHomeHall, "rmSequence14Downstairs", "apartment-15-hall", &textdata::RoomsT::apartment_downstairs},
    RoomName{RoomId::MafiaClubEntrance, "rmBossClubFloor1", "mafia-club", &textdata::RoomsT::mafia_club_1},
    RoomName{RoomId::MafiaClubFloor2, "rmBossClubFloor2", "mafia-club-2", &textdata::RoomsT::mafia_club_2},
    RoomName{RoomId::MafiaClubFloor3, "rmBossClubFloor3", "mafia-club-3", &textdata::RoomsT::mafia_club_3},
    RoomName{RoomId::MansionEntrance, "rmMansionEntrance", "mansion", &textdata::RoomsT::mansion_entrance},
    RoomName{RoomId::MansionHall, "rmMansionMainHall", "mansion-hall", &textdata::RoomsT::mansion_hall},
    RoomName{RoomId::MansionBalcony, "rmMansionBalcony", "mansion-balcony", &textdata::RoomsT::mansion_balcony},
    RoomName{RoomId::Score, "rmScore"},
    RoomName{RoomId::BikerBar, "rmMCBar", "biker-bar", &textdata::RoomsT::biker_bar},
    RoomName{RoomId::NoodleShop, "rmNoodleShop", "noodle-shop", &textdata::RoomsT::noodle_shop},
    RoomName{RoomId::BikerHome, "rmMCSequence2", "biker-apartment", &textdata::RoomsT::biker_apartment},
    RoomName{RoomId::BikerHomeHall, "rmMCSequence2Downstairs", "biker-apartment-hall", &textdata::RoomsT::biker_apartment_downstairs},
    RoomName{RoomId::ArcadeEntrance, "rmArcadeDownstairs", "arcade", &textdata::RoomsT::arcade_entrance},
    RoomName{RoomId::ArcadeFloor, "rmArcadeUpstairs", "arcade-upstairs", &textdata::RoomsT::arcade_upstairs},
    RoomName{RoomId::SecondBikerHome, "rmMCSequence3", "biker-apartment-2", &textdata::RoomsT::biker_apartment_2},
    RoomName{RoomId::SecondBikerHomeHall, "rmMCSequence3Downstairs", "biker-apartment-2-hall", &textdata::RoomsT::biker_apartment_2_downstairs},
    RoomName{RoomId::PhoneRaidEntrance, "rmPhoneHomEntranceBiker", "phone-raid", &textdata::RoomsT::phone_raid_entrance},
    RoomName{RoomId::PhoneRaidOffice, "rmPhoneHomUpstairsBiker", "phone-raid-office", &textdata::RoomsT::phone_raid_office},
    RoomName{RoomId::ThirdBikerHome, "rmMCSequence4", "biker-apartment-3", &textdata::RoomsT::biker_apartment_3},
    RoomName{RoomId::ThirdBikerHomeHall, "rmMCSequence4Downstairs", "biker-apartment-3-hall", &textdata::RoomsT::biker_apartment_3_downstairs},
    RoomName{RoomId::JanitorsHouse, "rmJanitors", "janitors", &textdata::RoomsT::janitors},
    RoomName{RoomId::Hideout, "rmHideout", "hideout", &textdata::RoomsT::hideout},
    RoomName{RoomId::BowlingAlley, "rmHighballer", "bowling-alley", &textdata::RoomsT::bowling_alley},
    RoomName{RoomId::GameExpo, "rmEurogamer", "game-expo", &textdata::RoomsT::game_expo},
    RoomName{RoomId::Startup, "rmEnableSteam"},
    RoomName{RoomId::ScoreDetails, "rmScoreDetails"},
    RoomName{RoomId::MaskUnlock, "rmUnlock"},
    RoomName{RoomId::WeaponUnlock, "rmWeaponUnlock"},
};

const RoomName& recordOf(RoomId room) {
  const auto* const found = std::ranges::find(roomNames, room, &RoomName::room);
  if (found == roomNames.end()) throw RuntimeError("This room has no fixed name");
  return *found;
}

// "No Talk" and "no_talk" become "no-talk".
std::string normalized(std::string_view text) {
  std::string result(text);
  for (auto& character : result) {
    if (character == ' ' || character == '_') character = '-';
    else if (character >= 'A' && character <= 'Z') character = static_cast<char>(character - 'A' + 'a');
  }
  return result;
}

}

RoomId roomIdOf(const std::filesystem::path& room) {
  if (room.extension() != ".room") return RoomId::Other;
  const auto name = room.stem().string();
  const auto* const found = std::ranges::find(roomNames, name, &RoomName::file);
  return found == roomNames.end() ? RoomId::Other : found->room;
}

std::filesystem::path roomPath(const std::filesystem::path& directory, RoomId room) {
  return directory / fmt::format("{}.room", recordOf(room).file);
}

std::string_view roomTitle(RoomId room) {
  const auto& record = recordOf(room);
  return record.title ? std::string_view((*texts().window->rooms).*record.title) : record.file;
}

std::string_view roomName(RoomId room) {
  return recordOf(room).name;
}

std::optional<RoomId> findRoom(std::string_view choice) {
  usize number = 0;
  const auto* const end = choice.data() + choice.size();
  if (const auto parsed = std::from_chars(choice.data(), end, number); parsed.ec == std::errc{} && parsed.ptr == end) {
    return number >= 1 && number <= walkRooms.size() ? std::optional(walkRooms[number - 1]) : std::nullopt;
  }
  const auto name = normalized(choice);
  for (const auto room : walkRooms) {
    if (name == roomName(room)) return room;
  }
  for (usize index = 0; index < playableChapters; ++index) {
    const auto& chapter = chapterInfo(static_cast<Chapter>(index));
    if (name == chapter.name) return chapter.mission;
  }
  return std::nullopt;
}

}
