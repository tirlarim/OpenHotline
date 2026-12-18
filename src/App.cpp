#include "pch.h"

#include "App.hpp"
#include "macos/MacApp.hpp"
#include "scene/GmxScene.hpp"

namespace {

void printUsage() {
  fmt::println("Usage: OpenHotline [--room PATH] [--static | --camera] [--capture PATH]");
  fmt::println("Walk with WASD or arrow keys. Aim with the mouse, hold Shift to look further, and walk into open stairs. Walk into the car after clearing the station wave or the alley encounter.");
  fmt::println("Press Tab or F1 to open the Metro inspector.");
  fmt::println("Press R to retry the room or current inspector trial.");
  fmt::println("--static shows the full room. --camera shows the saved GMX view. --capture exports a static frame.");
}

}

i32 App::run(const std::span<const std::string_view> args) {
  if (args.size() == 1 && args.front() == "--help") {
    printUsage();
    return 0;
  }

  std::filesystem::path room;
  std::filesystem::path capture;
  bool useCamera = false;
  bool staticView = false;
  for (std::size_t index = 0; index < args.size(); ++index) {
    const auto option = args[index];
    if (option == "--camera" && !useCamera) {
      useCamera = true;
      continue;
    }
    if (option == "--static" && !staticView) {
      staticView = true;
      continue;
    }

    std::filesystem::path* path = nullptr;
    if (option == "--room") path = &room;
    if (option == "--capture") path = &capture;
    if (!path || !path->empty() || index + 1 == args.size() || args[index + 1].empty() ||
        args[index + 1].starts_with("--")) {
      printUsage();
      return 2;
    }
    *path = args[++index];
  }

  if (room.empty()) room = openhotline::defaultGmxRoom();
  room = std::filesystem::absolute(room);
  if (!staticView && !useCamera && capture.empty()) return openhotline::runWalkApp(room);

  const auto view = useCamera ? openhotline::SceneView::Camera : openhotline::SceneView::Room;
  const auto scene = openhotline::loadGmxScene(room, view);
  return openhotline::runMacApp(scene, capture);
}
