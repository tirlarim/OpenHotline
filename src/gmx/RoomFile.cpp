#include "RoomFile.hpp"

#include "AssetFiles.hpp"
#include "errors/RuntimeError.hpp"

#include <fstream>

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

}

RoomFile::RoomFile(const std::filesystem::path& path)
    : bytes_(path.extension() == ".gmx" ? importGmxRoom(path) : readBinaryRoom(path)) {
  flatbuffers::Verifier verifier(bytes_.data(), bytes_.size());
  if (!roomdata::VerifyRoomBuffer(verifier)) throw RuntimeError("Invalid packed room: {}", path.string());
  if (data().version() != roomVersion) throw RuntimeError("Unsupported room version {}: {}", data().version(), path.string());
}

PixelRect roomRect(const roomdata::Rect& rect) {
  return {rect.x(), rect.y(), rect.width(), rect.height()};
}

}
