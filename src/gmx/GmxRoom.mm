#include "RoomFile.hpp"

#include "CreationCode.hpp"
#include "GmxXml.hpp"
#include "scene/RoomId.hpp"

#include <limits>
#include <memory>

namespace openhotline::gmx {
namespace {

using roomdata::Destination;

roomdata::Point point(glm::vec2 value) {
  return {value.x, value.y};
}

std::unique_ptr<roomdata::Rect> rect(PixelRect value) {
  return std::make_unique<roomdata::Rect>(value.x, value.y, value.width, value.height);
}

u32 shadowColor(std::string_view value) {
  if (value == "c_gray") return 0xff808080;
  if (value == "c_ltgray") return 0xffc0c0c0;
  return 0xff000000;
}

std::optional<f32> scalarOverride(const Assignments& values, std::string_view key) {
  const auto result = scalar(values, key, std::numeric_limits<f32>::quiet_NaN());
  if (std::isfinite(result)) return result;
  return std::nullopt;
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

void readDestination(roomdata::PlacementT& placement, RoomId room, std::string_view code) {
  if (placement.object == "objPlayerCarEnter") {
    if (room == RoomId::StationEntrance) placement.destination = Destination::Alley;
    if (room == RoomId::Alley) placement.destination = Destination::Score;
  }
  if (placement.object != "objTransitioner" || (room != RoomId::StationEntrance && room != RoomId::StationDownstairs)) return;
  const auto marker = code.find("nextroom=");
  if (marker == std::string_view::npos) throw RuntimeError("Metro stairs have no GMX destination");
  const auto settings = creationAssignments(code.substr(marker));
  const auto entrance = room == RoomId::StationEntrance;
  const auto direction = scalar(settings, "addy", 0);
  if (direction != (entrance ? -1 : 1) ||
      assigned(settings, "nextroom") != (entrance ? "room_next(room)" : "room_previous(room)")) {
    throw RuntimeError("Unexpected GMX Metro stair direction or destination");
  }
  placement.destination = entrance ? Destination::StationDownstairs : Destination::StationEntrance;
  placement.stair_direction = direction;
}

void readPlacements(NSXMLElement* xml, roomdata::RoomT& room, RoomId id) {
  auto* list = [[xml elementsForName:@"instances"] firstObject];
  for (NSXMLElement* item in [list elementsForName:@"instance"]) {
    auto placement = std::make_unique<roomdata::PlacementT>();
    placement->object = text(attribute(item, @"objName"));
    placement->position = std::make_unique<roomdata::Point>(point(position(item)));
    const auto baseScale = scale(item);
    const auto code = text(attribute(item, @"code"));
    const auto values = creationAssignments(code);
    placement->scale = std::make_unique<roomdata::Point>(
        scalar(values, "image_xscale", baseScale.x), scalar(values, "image_yscale", baseScale.y));
    placement->color = color(attribute(item, @"colour"));
    placement->rotation = number<f32>(attribute(item, @"rotation"));
    placement->angle_override = scalarOverride(values, "image_angle");
    placement->depth = parseLiteral<i32>(assigned(values, "depth"));
    const auto sprite = assigned(values, "sprite_index");
    if (identifier(sprite)) placement->sprite = sprite;
    if (const auto visible = parseLiteral<i32>(assigned(values, "visible"))) placement->visible = *visible != 0;
    if (const auto solid = parseLiteral<i32>(assigned(values, "solid"))) placement->solid = *solid != 0;
    placement->frame = parseLiteral<f32>(assigned(values, "image_index"));
    placement->direction = scalarOverride(values, "direction");
    placement->train_door_opens = literal(assigned(values, "on"), -1) == 0;
    placement->alley_exit_barrier = scalar(values, "ylimit", 0) > 0;
    placement->letter = literal(assigned(values, "letter"), 0);
    placement->shadow_start = shadowColor(assigned(values, "color1"));
    placement->shadow_end = shadowColor(assigned(values, "color2"));
    readDestination(*placement, id, code);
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
