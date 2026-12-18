#include "pch.h"

#include "App.hpp"
#include "macos/MacApp.hpp"
#include "scene/GmxScene.hpp"

namespace {

void printUsage() {
  fmt::println("Usage: OpenHotline [--room PATH] [--camera] [--capture PATH]");
  fmt::println("The default room is The Metro entrance. --camera uses the saved GMX view.");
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
  for (std::size_t index = 0; index < args.size(); ++index) {
    const auto option = args[index];
    if (option == "--camera" && !useCamera) {
      useCamera = true;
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
  const auto view = useCamera ? openhotline::SceneView::Camera : openhotline::SceneView::Room;
  const auto scene = openhotline::loadGmxScene(std::filesystem::absolute(room), view);
  return openhotline::runMacApp(scene, capture);
}
