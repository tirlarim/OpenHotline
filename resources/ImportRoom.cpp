#include "errors/RuntimeError.hpp"
#include "gmx/BinaryFile.hpp"
#include "gmx/RoomFile.hpp"

#include <logger/Logger.hpp>
#include <types/types.h>

i32 main(i32 argc, char* argv[]) try {
  if (argc != 3) throw openhotline::RuntimeError("Usage: import_openhotline_room GMX_ROOM PACKED_ROOM");
  openhotline::gmx::writeBinaryFile(argv[2], openhotline::gmx::importGmxRoom(argv[1]));
  return 0;
} catch (const std::exception& error) {
  tlr::Logger::critical("Could not import room: {}", error.what());
  return 1;
}
