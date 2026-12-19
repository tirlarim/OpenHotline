#pragma once

#include "CreateEvents.hpp"
#include "CreationCode.hpp"
#include "GmxResources.hpp"
#include "GmxXml.hpp"

#include <filesystem>
#include <functional>
#include <string_view>

namespace openhotline::gmx {

// One placed object of a room with its creation code applied. The views are valid during the placement call.
struct RoomInstance {
  std::string_view name;
  const Object& object;
  std::string_view code;
  const Assignments& values;
  SpriteDraw draw;
  std::string_view sprite;
  std::string_view mask;
  bool visible;
  // The first frame and its speed in frames per step.
  f32 frame;
  f32 frameSpeed;
  std::optional<glm::vec2> shadow;
  f32 pause;
};

// Returns true after taking an instance out of the static scenery.
using InstancePlacer = std::function<bool(RoomInstance& instance)>;

GmxScene loadScene(NSXMLElement* room, const std::filesystem::path& roomPath, SceneView view,
                   Resources& resources, const InstancePlacer& place = {});

}
