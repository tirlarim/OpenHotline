#pragma once

#include <filesystem>
#include <string_view>

namespace openhotline {

// The GMX rooms with their own gameplay rules. Every other room is a plain walk-through.
enum class RoomId {
  Other, StationEntrance, StationDownstairs, Alley, Score, Tutorial, Dream, Apartment, ApartmentHall, Store,
  // The second chapter: the same apartment on another day, and the building of the mission.
  SecondHome, SecondHomeHall, BuildingEntrance, BuildingFloor
};

// The apartment of the player, where a chapter begins, and the floor below it with his car.
constexpr bool atHome(RoomId room) {
  return room == RoomId::Apartment || room == RoomId::SecondHome;
}
constexpr bool inHomeHall(RoomId room) {
  return room == RoomId::ApartmentHall || room == RoomId::SecondHomeHall;
}

// The player only walks, looks and listens here. GMX uses objPlayerMouseHouse.
constexpr bool peaceful(RoomId room) {
  return room == RoomId::Dream || room == RoomId::Store || atHome(room) || inHomeHall(room);
}

constexpr bool inBuilding(RoomId room) {
  return room == RoomId::BuildingEntrance || room == RoomId::BuildingFloor;
}

RoomId roomIdOf(const std::filesystem::path& room);
std::filesystem::path roomPath(const std::filesystem::path& directory, RoomId room);
std::string_view roomTitle(RoomId room);

}
