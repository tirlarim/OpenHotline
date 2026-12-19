#include "RoomId.hpp"

#include "Chapter.hpp"
#include "errors/RuntimeError.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <string>
#include <system_error>

namespace openhotline {
namespace {

struct RoomName {
  RoomId room;
  std::string_view file;
  std::string_view title;
  std::string_view name = {};
};

constexpr std::array roomNames{
    RoomName{RoomId::StationEntrance, "rmTrainstationEntrance", "The Metro — Station entrance", "station"},
    RoomName{RoomId::StationDownstairs, "rmTrainstationDownstairs", "The Metro — Downstairs", "station-downstairs"},
    RoomName{RoomId::Alley, "rmAlley", "The Metro — Alley", "alley"},
    RoomName{RoomId::Tutorial, "rmTutorial", "Tutorial", "tutorial"},
    RoomName{RoomId::Dream, "rmDream1", "Dream", "dream"},
    RoomName{RoomId::Apartment, "rmSequence1", "Apartment", "apartment"},
    RoomName{RoomId::ApartmentHall, "rmSequence1Downstairs", "Apartment — Downstairs", "apartment-hall"},
    RoomName{RoomId::Store, "rmStore1", "Store", "store"},
    RoomName{RoomId::SecondHome, "rmSequence2", "Apartment", "apartment-2"},
    RoomName{RoomId::SecondHomeHall, "rmSequence2Downstairs", "Apartment — Downstairs", "apartment-2-hall"},
    RoomName{RoomId::BuildingEntrance, "rmApartment1Entrance", "No Talk — Entrance", "building"},
    RoomName{RoomId::BuildingFloor, "rmApartment1Upstairs", "No Talk — Upstairs", "building-upstairs"},
    RoomName{RoomId::PizzaShop, "rmPizzaHut1", "Pizza shop", "pizza-shop"},
    RoomName{RoomId::ThirdHome, "rmSequence3", "Apartment", "apartment-3"},
    RoomName{RoomId::ThirdHomeHall, "rmSequence3Downstairs", "Apartment — Downstairs", "apartment-3-hall"},
    RoomName{RoomId::ClinicEntrance, "rmApartment2Entrance", "Overdose — Entrance", "clinic"},
    RoomName{RoomId::ClinicFloor, "rmApartment2Upstairs", "Overdose — Upstairs", "clinic-upstairs"},
    RoomName{RoomId::VideoStore, "rmVideoStore1", "Video store", "video-store"},
    RoomName{RoomId::FourthHome, "rmSequence4", "Apartment", "apartment-4"},
    RoomName{RoomId::FourthHomeHall, "rmSequence4Downstairs", "Apartment — Downstairs", "apartment-4-hall"},
    RoomName{RoomId::VillaEntrance, "rmHouse1Downstairs", "Decadence — Entrance", "villa"},
    RoomName{RoomId::VillaFloor, "rmHouse1Upstairs", "Decadence — Upstairs", "villa-upstairs"},
    RoomName{RoomId::Bar, "rmBar1", "Bar", "bar"},
    RoomName{RoomId::Score, "rmScore", "The Metro — Results"},
    RoomName{RoomId::Startup, "rmEnableSteam", "Startup"},
    RoomName{RoomId::ScoreDetails, "rmScoreDetails", "Score details"},
    RoomName{RoomId::MaskUnlock, "rmUnlock", "Mask unlock"},
    RoomName{RoomId::WeaponUnlock, "rmWeaponUnlock", "Weapon unlock"},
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
  return recordOf(room).title;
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
    if (name == normalized(chapter.title)) return chapter.mission;
  }
  return std::nullopt;
}

}
