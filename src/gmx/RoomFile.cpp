#include "RoomFile.hpp"

#include "BinaryFile.hpp"
#include "errors/RuntimeError.hpp"

namespace openhotline::gmx {

RoomFile::RoomFile(const std::filesystem::path& path) : bytes_(readBinaryFile(path)) {
  flatbuffers::Verifier verifier(bytes_.data(), bytes_.size());
  if (!roomdata::VerifyRoomBuffer(verifier)) throw RuntimeError("Invalid packed room: {}", path.string());
  if (data().version() != roomVersion) {
    throw RuntimeError("Room version {} is not {}: {}", data().version(), roomVersion, path.string());
  }
}

PixelRect roomRect(const roomdata::Rect& rect) {
  return {rect.x(), rect.y(), rect.width(), rect.height()};
}

std::filesystem::path destinationPath(const std::filesystem::path& directory, const roomdata::Placement& placement) {
  if (!placement.destination()) return {};
  return directory / fmt::format("{}.room", placement.destination()->string_view());
}

}
