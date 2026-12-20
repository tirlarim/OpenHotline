#include "RoomId.hpp"

#include "Chapter.hpp"
#include "Rooms.hpp"
#include "Texts.hpp"
#include "errors/RuntimeError.hpp"

#include <magic_enum/magic_enum.hpp>

#include <algorithm>
#include <charconv>
#include <string>
#include <system_error>

namespace oh {
namespace {

static_assert(std::ranges::equal(roomTable, magic_enum::enum_values<RoomId>(), {}, &RoomRecord::room),
              "roomTable needs one row for every RoomId, in the same order");

const RoomRecord& namedRecordOf(RoomId room) {
  const auto& record = recordOf(room);
  if (record.file.empty()) throw RuntimeError("This room has no fixed name");
  return record;
}

// "No Talk" and "no_talk" become "no-talk".
std::string normalized(std::string_view text) {
  std::string result(text);
  for (auto& character : result) {
    if (character == ' ' || character == '_') character = '-';
    else if (character >= 'A' && character <= 'Z') character = static_cast<char>(character - 'A' + 'a');
  }
  return result;
}

}

RoomId roomIdOf(const std::filesystem::path& room) {
  if (room.extension() != ".room") return RoomId::Other;
  const auto name = room.stem().string();
  const auto* const found = std::ranges::find(roomTable, name, &RoomRecord::file);
  return found == roomTable.end() ? RoomId::Other : found->room;
}

std::filesystem::path roomPath(const std::filesystem::path& directory, RoomId room) {
  return directory / fmt::format("{}.room", namedRecordOf(room).file);
}

std::string_view roomTitle(RoomId room) {
  const auto& record = namedRecordOf(room);
  return record.title ? std::string_view((*texts().window->rooms).*record.title) : record.file;
}

std::string_view roomName(RoomId room) {
  return namedRecordOf(room).name;
}

std::optional<RoomId> findRoom(std::string_view choice) {
  usize number = 0;
  const auto* const end = choice.data() + choice.size();
  if (const auto parsed = std::from_chars(choice.data(), end, number); parsed.ec == std::errc{} && parsed.ptr == end) {
    return number >= 1 && number <= walkRooms.size() ? std::optional(walkRooms[number - 1]) : std::nullopt;
  }
  const auto name = normalized(choice);
  for (const auto room : walkRooms) {
    if (name == roomName(room)) return room;
  }
  for (usize index = 0; index < playableChapters; ++index) {
    const auto& chapter = chapterInfo(static_cast<Chapter>(index));
    if (name == chapter.name) return chapter.mission;
  }
  return std::nullopt;
}

}
