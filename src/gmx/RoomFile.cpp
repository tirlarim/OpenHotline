#include "RoomFile.hpp"

#include "AssetFiles.hpp"
#include "errors/RuntimeError.hpp"

#include <algorithm>
#include <array>
#include <fstream>
#include <utility>

namespace openhotline::gmx {
namespace {

std::vector<u8> readBinaryRoom(const std::filesystem::path& path) {
  std::ifstream stream(path, std::ios::binary | std::ios::ate);
  const auto length = stream.tellg();
  if (length <= 0 || static_cast<u64>(length) >= FLATBUFFERS_MAX_BUFFER_SIZE) {
    throw RuntimeError("Could not open room data: {}", path.string());
  }
  std::vector<u8> bytes(static_cast<usize>(length));
  stream.seekg(0);
  if (!stream.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(length))) {
    throw RuntimeError("Could not read room data: {}", path.string());
  }
  recordAssetFile(path);
  return bytes;
}

using roomdata::Destination;
constexpr std::array destinations{
    std::pair{Destination::None, RoomId::Other}, std::pair{Destination::StationEntrance, RoomId::StationEntrance},
    std::pair{Destination::StationDownstairs, RoomId::StationDownstairs}, std::pair{Destination::Alley, RoomId::Alley},
    std::pair{Destination::Score, RoomId::Score}, std::pair{Destination::Apartment, RoomId::Apartment},
    std::pair{Destination::ApartmentHall, RoomId::ApartmentHall}, std::pair{Destination::SecondHome, RoomId::SecondHome},
    std::pair{Destination::SecondHomeHall, RoomId::SecondHomeHall}, std::pair{Destination::BuildingEntrance, RoomId::BuildingEntrance},
    std::pair{Destination::BuildingFloor, RoomId::BuildingFloor}};
static_assert(destinations.size() == static_cast<usize>(Destination::MAX) + 1);

}

RoomFile::RoomFile(const std::filesystem::path& path)
    : bytes_(path.extension() == ".gmx" ? importGmxRoom(path) : readBinaryRoom(path)) {
  flatbuffers::Verifier verifier(bytes_.data(), bytes_.size());
  if (!roomdata::VerifyRoomBuffer(verifier)) throw RuntimeError("Invalid packed room: {}", path.string());
  if (data().version() != roomVersion) {
    throw RuntimeError("Room version {} is not {}. Delete the JSON source and export it again: {}", data().version(), roomVersion, path.string());
  }
}

PixelRect roomRect(const roomdata::Rect& rect) {
  return {rect.x(), rect.y(), rect.width(), rect.height()};
}

RoomId roomOf(Destination destination) {
  const auto* const found = std::ranges::find(destinations, destination, &std::pair<Destination, RoomId>::first);
  if (found == destinations.end()) throw RuntimeError("Invalid room destination");
  return found->second;
}

Destination destinationOf(RoomId room) {
  const auto* const found = std::ranges::find(destinations, room, &std::pair<Destination, RoomId>::second);
  if (found == destinations.end()) throw RuntimeError("No stairs or car can lead to {}", roomTitle(room));
  return found->first;
}

}
