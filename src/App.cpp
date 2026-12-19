#include "pch.h"

#include "App.hpp"
#include "macos/MacApp.hpp"
#include "scene/GmxScene.hpp"
#include "scene/Texts.hpp"

i32 App::run(const AppOptions& options) {
  const auto rooms = openhotline::bundledRooms();
  openhotline::loadTexts(rooms.parent_path(), "en");
  if (options.profile) return openhotline::runProfile(rooms, options.room);
  if (!options.staticView && !options.useCamera && options.capture.empty()) return openhotline::runWalkApp(rooms, options.room);

  const auto view = options.useCamera ? openhotline::SceneView::Camera : openhotline::SceneView::Room;
  const auto scene = openhotline::loadGmxScene(openhotline::roomPath(rooms, options.room.value_or(openhotline::RoomId::StationEntrance)), view);
  return openhotline::runMacApp(scene, rooms, options.capture);
}
