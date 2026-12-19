#include "RoomId.hpp"

#include "errors/RuntimeError.hpp"

#include <algorithm>
#include <array>

namespace openhotline {
namespace {

struct RoomName {
  RoomId room;
  std::string_view file;
  std::string_view title;
};

constexpr std::array roomNames{
    RoomName{RoomId::StationEntrance, "rmTrainstationEntrance.room.gmx", "The Metro — Station entrance"},
    RoomName{RoomId::StationDownstairs, "rmTrainstationDownstairs.room.gmx", "The Metro — Downstairs"},
    RoomName{RoomId::Alley, "rmAlley.room.gmx", "The Metro — Alley"},
    RoomName{RoomId::Tutorial, "rmTutorial.room.gmx", "Tutorial"},
    RoomName{RoomId::Dream, "rmDream1.room.gmx", "Dream"},
    RoomName{RoomId::Apartment, "rmSequence1.room.gmx", "Apartment"},
    RoomName{RoomId::ApartmentHall, "rmSequence1Downstairs.room.gmx", "Apartment — Downstairs"},
    RoomName{RoomId::Store, "rmStore1.room.gmx", "Store"},
    RoomName{RoomId::SecondHome, "rmSequence2.room.gmx", "Apartment"},
    RoomName{RoomId::SecondHomeHall, "rmSequence2Downstairs.room.gmx", "Apartment — Downstairs"},
    RoomName{RoomId::BuildingEntrance, "rmApartment1Entrance.room.gmx", "No Talk — Entrance"},
    RoomName{RoomId::BuildingFloor, "rmApartment1Upstairs.room.gmx", "No Talk — Upstairs"},
    RoomName{RoomId::PizzaShop, "rmPizzaHut1.room.gmx", "Pizza shop"},
    RoomName{RoomId::Score, "rmScore.room.gmx", "The Metro — Results"},
};

const RoomName& nameOf(RoomId room) {
  const auto* const found = std::ranges::find(roomNames, room, &RoomName::room);
  if (found == roomNames.end()) throw RuntimeError("This GMX room has no fixed name");
  return *found;
}

}

RoomId roomIdOf(const std::filesystem::path& room) {
  const auto file = room.filename().string();
  const auto* const found = std::ranges::find(roomNames, file, &RoomName::file);
  return found == roomNames.end() ? RoomId::Other : found->room;
}

std::filesystem::path roomPath(const std::filesystem::path& directory, RoomId room) {
  return directory / nameOf(room).file;
}

std::string_view roomTitle(RoomId room) {
  return nameOf(room).title;
}

}
