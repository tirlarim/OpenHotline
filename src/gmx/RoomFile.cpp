#include "RoomFile.hpp"
#include "BinaryFile.hpp"
#include "DataChecks.hpp"
#include "errors/RuntimeError.hpp"

namespace oh::gmx {

RoomFile::RoomFile(const std::filesystem::path& path) : bytes_(readBinaryFile(path)) {
  const auto version = checkedRoom(bytes_, path).version();
  if (version != roomVersion) throw RuntimeError("Room version {} is not {}: {}", version, roomVersion, path.string());
}

PixelRect roomRect(const roomdata::Rect& rect) {
  return {rect.x(), rect.y(), rect.width(), rect.height()};
}

std::filesystem::path destinationPath(const std::filesystem::path& directory, const roomdata::Placement& placement) {
  if (!placement.destination()) return {};
  return directory / fmt::format("{}.room", placement.destination()->string_view());
}

}
