#include "RoomId.hpp"

#include "errors/RuntimeError.hpp"

#include <algorithm>
#include <array>

namespace openhotline {
namespace {

struct RoomName {
  RoomId room;
  std::string_view name;
  std::string_view title;
};

constexpr std::array roomNames{
    RoomName{RoomId::StationEntrance, "rmTrainstationEntrance", "The Metro — Station entrance"},
    RoomName{RoomId::StationDownstairs, "rmTrainstationDownstairs", "The Metro — Downstairs"},
    RoomName{RoomId::Alley, "rmAlley", "The Metro — Alley"},
    RoomName{RoomId::Tutorial, "rmTutorial", "Tutorial"},
    RoomName{RoomId::Dream, "rmDream1", "Dream"},
    RoomName{RoomId::Apartment, "rmSequence1", "Apartment"},
    RoomName{RoomId::ApartmentHall, "rmSequence1Downstairs", "Apartment — Downstairs"},
    RoomName{RoomId::Store, "rmStore1", "Store"},
    RoomName{RoomId::SecondHome, "rmSequence2", "Apartment"},
    RoomName{RoomId::SecondHomeHall, "rmSequence2Downstairs", "Apartment — Downstairs"},
    RoomName{RoomId::BuildingEntrance, "rmApartment1Entrance", "No Talk — Entrance"},
    RoomName{RoomId::BuildingFloor, "rmApartment1Upstairs", "No Talk — Upstairs"},
    RoomName{RoomId::Score, "rmScore", "The Metro — Results"},
    RoomName{RoomId::Startup, "rmEnableSteam", "Startup"},
    RoomName{RoomId::ScoreDetails, "rmScoreDetails", "Score details"},
    RoomName{RoomId::MaskUnlock, "rmUnlock", "Mask unlock"},
    RoomName{RoomId::WeaponUnlock, "rmWeaponUnlock", "Weapon unlock"},
};

const RoomName& nameOf(RoomId room) {
  const auto* const found = std::ranges::find(roomNames, room, &RoomName::room);
  if (found == roomNames.end()) throw RuntimeError("This room has no fixed name");
  return *found;
}

}

RoomId roomIdOf(const std::filesystem::path& room) {
  const auto file = room.extension() == ".gmx" ? room.stem() : room.filename();
  if (file.extension() != ".room") return RoomId::Other;
  const auto name = file.stem().string();
  const auto* const found = std::ranges::find(roomNames, name, &RoomName::name);
  return found == roomNames.end() ? RoomId::Other : found->room;
}

std::filesystem::path roomPath(const std::filesystem::path& directory, RoomId room) {
  auto path = directory / (std::string(nameOf(room).name) + ".room");
  if (!std::filesystem::is_regular_file(path)) path += ".gmx";
  return path;
}

std::string_view roomTitle(RoomId room) {
  return nameOf(room).title;
}

}
