#include "BinaryFile.hpp"

#include "errors/RuntimeError.hpp"

#include <fstream>

namespace openhotline::gmx {

std::vector<u8> readBinaryFile(const std::filesystem::path& path) {
  std::ifstream stream(path, std::ios::binary | std::ios::ate);
  const auto length = stream.tellg();
  if (length < 0) throw RuntimeError("Could not open {}", path.string());
  std::vector<u8> bytes(static_cast<usize>(length));
  stream.seekg(0);
  if (!stream.read(reinterpret_cast<char*>(bytes.data()), length)) throw RuntimeError("Could not read {}", path.string());
  return bytes;
}

void writeBinaryFile(const std::filesystem::path& path, std::span<const u8> bytes) {
  std::ofstream stream(path, std::ios::binary);
  stream.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
  stream.close();
  if (!stream) throw RuntimeError("Could not write {}", path.string());
}

}
