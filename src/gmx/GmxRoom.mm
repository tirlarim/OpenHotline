#include "RoomFile.hpp"

#include "CreationCode.hpp"
#include "Definitions.hpp"
#include "GmxXml.hpp"
#include "errors/RuntimeError.hpp"
#include "scene/Chapter.hpp"
#include "scene/Palette.hpp"
#include "scene/RoomId.hpp"

#include <algorithm>
#include <array>
#include <limits>
#include <memory>

namespace openhotline::gmx {
namespace {

using namespace std::string_view_literals;

roomdata::Point point(glm::vec2 value) {
  return {value.x, value.y};
}

std::unique_ptr<roomdata::Rect> rect(PixelRect value) {
  return std::make_unique<roomdata::Rect>(value.x, value.y, value.width, value.height);
}

std::optional<f32> scalarOverride(const Assignments& values, std::string_view key) {
  const auto result = scalar(values, key, std::numeric_limits<f32>::quiet_NaN());
  if (std::isfinite(result)) return result;
  return std::nullopt;
}

u32 shadowColor(std::string_view value) {
  if (value == "c_gray") return 0xff808080;
  if (value == "c_ltgray") return 0xffc0c0c0;
  if (value == "c_dkgray") return 0xff404040;
  if (value.empty() || value == "c_black") return 0xff000000;
  throw RuntimeError("Unknown shadow color: {}", value);
}

u32 lightColor(std::string_view value) {
  if (value == "c_red") return gm::pack(gm::red);
  if (value == "c_yellow") return gm::pack(gm::yellow);
  if (value == "c_aqua") return gm::pack(gm::aqua);
  throw RuntimeError("Unknown light color: {}", value);
}

// The room file must not lose a setting in silence. A new one needs a field in room.fbs or a place in one of these lists.
void checkSettings(std::string_view object, const Assignments& values, std::string_view rest) {
  static constexpr std::array numbers{
      "image_xscale"sv, "image_yscale"sv, "image_angle"sv, "depth"sv, "visible"sv, "solid"sv, "image_index"sv,
      "direction"sv, "on"sv, "ylimit"sv, "letter"sv, "maskindex"sv, "radius"sv};
  static constexpr std::array names{"sprite_index"sv, "color"sv, "color1"sv, "color2"sv, "nextroom"sv, "addx"sv, "addy"sv};
  // GMX assigns the first two and never reads them. The lights of the port grow with the story.
  static constexpr std::array unused{"add"sv, "talks"sv, "targetstrength"sv};
  for (const auto& [key, value] : values) {
    if (std::ranges::contains(names, key) || std::ranges::contains(unused, key)) continue;
    if (!std::ranges::contains(numbers, key)) throw RuntimeError("Unknown setting of {}: {}={}", object, key, value);
    // A random value has no place in a room that looks the same on every visit. The angle keeps the middle of its range.
    if (!scalarOverride(values, key) && !middleOfRandom(values, key)) {
      throw RuntimeError("Unreadable setting of {}: {}={}", object, key, value);
    }
  }
  // Stairs have a loop before their destination, and the secret mask belongs to the console versions.
  if (!rest.empty() && object != "objTransitioner" && object != "objSecretMask") {
    throw RuntimeError("Unsupported creation code of {}: {}", object, rest);
  }
}

void readBackgrounds(NSXMLElement* xml, roomdata::RoomT& room) {
  auto* list = [[xml elementsForName:@"backgrounds"] firstObject];
  for (NSXMLElement* item in [list elementsForName:@"background"]) {
    if (!number<i32>(attribute(item, @"visible"))) continue;
    auto name = text(attribute(item, @"name"));
    if (!defined(name)) continue;
    if (number<i32>(attribute(item, @"htiled")) || number<i32>(attribute(item, @"vtiled")) ||
        number<i32>(attribute(item, @"stretch"))) {
      throw RuntimeError("Room background must be unscaled and untiled: {}", name);
    }
    auto background = std::make_unique<roomdata::BackgroundT>();
    background->tileset = std::move(name);
    background->position = std::make_unique<roomdata::Point>(point(position(item)));
    background->foreground = number<i32>(attribute(item, @"foreground")) != 0;
    room.backgrounds.push_back(std::move(background));
  }
}

void readTiles(NSXMLElement* xml, roomdata::RoomT& room) {
  auto* list = [[xml elementsForName:@"tiles"] firstObject];
  for (NSXMLElement* item in [list elementsForName:@"tile"]) {
    auto name = text(attribute(item, @"bgName"));
    if (!defined(name)) continue;
    const auto depth = number<i32>(attribute(item, @"depth"));
    const roomdata::Rect source{number<i32>(attribute(item, @"xo")), number<i32>(attribute(item, @"yo")),
                                number<i32>(attribute(item, @"w")), number<i32>(attribute(item, @"h"))};
    // Merge only consecutive tiles. Drawing order at equal depth can affect the picture.
    if (room.tile_layers.empty() || room.tile_layers.back()->depth != depth || room.tile_layers.back()->tileset != name) {
      auto layer = std::make_unique<roomdata::TileLayerT>();
      layer->depth = depth;
      layer->tileset = std::move(name);
      room.tile_layers.push_back(std::move(layer));
    }
    room.tile_layers.back()->tiles.emplace_back(source, point(position(item)), point(scale(item)), color(attribute(item, @"colour")));
  }
}

// The stairs between two floors, by the room that has them.
struct Passage {
  RoomId room;
  RoomId destination;
  glm::vec2 direction;
  std::string_view next;
};
constexpr std::array passages{
    Passage{RoomId::StationEntrance, RoomId::StationDownstairs, {0, -1}, "room_next(room)"},
    Passage{RoomId::StationDownstairs, RoomId::StationEntrance, {0, 1}, "room_previous(room)"},
    Passage{RoomId::Apartment, RoomId::ApartmentHall, {-1, 0}, "room_next(room)"},
    Passage{RoomId::ApartmentHall, RoomId::Apartment, {1, 0}, "room_previous(room)"},
    Passage{RoomId::SecondHome, RoomId::SecondHomeHall, {-1, 0}, "room_next(room)"},
    Passage{RoomId::SecondHomeHall, RoomId::SecondHome, {1, 0}, "room_previous(room)"},
    Passage{RoomId::BuildingEntrance, RoomId::BuildingFloor, {1, 0}, "room_next(room)"},
    Passage{RoomId::BuildingFloor, RoomId::BuildingEntrance, {-1, 0}, "room_previous(room)"}};

void readStairs(roomdata::PlacementT& placement, RoomId room, std::string_view code) {
  const auto* const passage = std::ranges::find(passages, room, &Passage::room);
  if (passage == passages.end()) return;
  // Parse the literal assignments on one side of the mask widening loop.
  const auto nextRoom = code.find("nextroom=");
  if (nextRoom == std::string_view::npos) throw RuntimeError("These stairs have no GMX destination");
  const auto settings = creationAssignments(code.substr(std::min(nextRoom, code.find("addx="))));
  if (scalar(settings, "addx", 0) != passage->direction.x || scalar(settings, "addy", 0) != passage->direction.y ||
      assigned(settings, "nextroom") != passage->next) {
    throw RuntimeError("Unexpected GMX stair direction or destination");
  }
  placement.destination = destinationOf(passage->destination);
  placement.stair_direction = std::make_unique<roomdata::Point>(point(passage->direction));
}

RoomId carDestination(RoomId room) {
  if (room == RoomId::StationEntrance) return RoomId::Alley;
  if (room == RoomId::Alley || room == RoomId::BuildingEntrance) return RoomId::Score;
  // The store is the last room of the chapter, so its car only drives away.
  if (room == RoomId::Store) return RoomId::Apartment;
  if (inHomeHall(room)) return chapterInfo(chapterOf(room)).mission;
  return RoomId::Other;
}

void readPlacements(NSXMLElement* xml, roomdata::RoomT& room, RoomId id) {
  auto* list = [[xml elementsForName:@"instances"] firstObject];
  for (NSXMLElement* item in [list elementsForName:@"instance"]) {
    auto placement = std::make_unique<roomdata::PlacementT>();
    placement->object = text(attribute(item, @"objName"));
    placement->position = std::make_unique<roomdata::Point>(point(position(item)));
    const auto baseScale = scale(item);
    const auto code = text(attribute(item, @"code"));
    std::string_view rest;
    const auto values = creationAssignments(code, &rest);
    checkSettings(placement->object, values, rest);
    placement->scale = std::make_unique<roomdata::Point>(
        scalar(values, "image_xscale", baseScale.x), scalar(values, "image_yscale", baseScale.y));
    placement->color = color(attribute(item, @"colour"));
    placement->rotation = middleOfRandom(values, "image_angle").value_or(number<f32>(attribute(item, @"rotation")));
    placement->angle_override = scalarOverride(values, "image_angle");
    placement->depth = parseLiteral<i32>(assigned(values, "depth"));
    const auto sprite = assigned(values, "sprite_index");
    if (identifier(sprite)) placement->sprite = sprite;
    if (const auto visible = parseLiteral<i32>(assigned(values, "visible"))) placement->visible = *visible != 0;
    if (const auto solid = parseLiteral<i32>(assigned(values, "solid"))) placement->solid = *solid != 0;
    placement->frame = parseLiteral<f32>(assigned(values, "image_index"));
    placement->direction = scalarOverride(values, "direction");
    placement->train_door_opens = literal(assigned(values, "on"), -1) == 0;
    placement->exit_barrier = scalar(values, "ylimit", 0) > 0;
    placement->letter = literal(assigned(values, "letter"), 0);
    placement->shadow_start = shadowColor(assigned(values, "color1"));
    placement->shadow_end = shadowColor(assigned(values, "color2"));
    placement->mask = literal(assigned(values, "maskindex"), 0);
    if (placement->object == "objLight") {
      placement->light = std::make_unique<roomdata::Light>(lightColor(assigned(values, "color")), scalar(values, "radius", 96));
    }
    if (placement->object == "objPlayerCarEnter") placement->destination = destinationOf(carDestination(id));
    if (placement->object == "objTransitioner") readStairs(*placement, id, code);
    room.objects.push_back(std::move(placement));
  }
}

}

std::vector<u8> importGmxRoom(const std::filesystem::path& path) {
  @autoreleasepool {
    auto* xml = readXML(path, @"room");
    roomdata::RoomT room;
    room.version = roomVersion;
    room.bounds = rect(camera(xml, SceneView::Room));
    room.camera = rect(camera(xml, SceneView::Camera));
    room.persistent = number<i32>(field(xml, @"persistent")) != 0;
    if (number<i32>(field(xml, @"showcolour"))) room.clear_color = color(field(xml, @"colour")) | 0xff000000;
    readBackgrounds(xml, room);
    readTiles(xml, room);
    readPlacements(xml, room, roomIdOf(path));
    flatbuffers::FlatBufferBuilder builder;
    roomdata::FinishRoomBuffer(builder, roomdata::Room::Pack(builder, &room));
    return {builder.GetBufferPointer(), builder.GetBufferPointer() + builder.GetSize()};
  }
}

}
