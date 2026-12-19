#pragma once

#include "CreateEvents.hpp"
#include "GmxResources.hpp"
#include "RoomFile.hpp"

#include <filesystem>
#include <functional>
#include <string_view>

namespace openhotline::gmx {

// One placed object with its room overrides applied. The views are valid during the placement call.
struct RoomInstance {
  std::string_view name;
  const Object& object;
  const roomdata::Placement& placement;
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

GmxScene loadScene(const roomdata::Room& room, const std::filesystem::path& roomPath, SceneView view,
                   Resources& resources, const InstancePlacer& place = {});

}
