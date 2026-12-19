#include "pch.h"

#include "App.hpp"
#include "macos/MacApp.hpp"
#include "scene/GmxScene.hpp"

i32 App::run(const AppOptions& options) {
  const auto room = std::filesystem::absolute(options.room.empty() ? openhotline::defaultGmxRoom() : options.room);
  if (!options.staticView && !options.useCamera && options.capture.empty()) return openhotline::runWalkApp(room, options.room.empty());

  const auto view = options.useCamera ? openhotline::SceneView::Camera : openhotline::SceneView::Room;
  const auto scene = openhotline::loadGmxScene(room, view);
  return openhotline::runMacApp(scene, options.capture);
}
