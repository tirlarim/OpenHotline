#include "errors/RuntimeError.hpp"
#include "gmx/RoomFile.hpp"

#include <logger/Logger.hpp>
#include <types/types.h>

#include <fstream>

i32 main(i32 argc, char* argv[]) try {
  if (argc != 3) throw openhotline::RuntimeError("Usage: import_openhotline_room GMX_ROOM PACKED_ROOM");
  const auto data = openhotline::gmx::importGmxRoom(argv[1]);
  std::ofstream room;
  room.exceptions(std::ios::failbit | std::ios::badbit);
  room.open(argv[2], std::ios::binary);
  room.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
  room.close();
  return 0;
} catch (const std::exception& error) {
  tlr::Logger::critical("Could not import room: {}", error.what());
  return 1;
}
