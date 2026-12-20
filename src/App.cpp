#include "pch.h"

#include "App.hpp"
#include "macos/MacApp.hpp"
#include "scene/GmxScene.hpp"
#include "scene/Texts.hpp"

i32 App::run(const AppOptions& options) {
  const auto rooms = oh::bundledRooms();
  oh::loadTexts(rooms.parent_path(), options.language.empty() ? "en" : options.language);
  if (options.profile) return oh::runProfile(rooms, options.room);
  if (!options.staticView && !options.useCamera && options.capture.empty()) {
    return oh::runWalkApp(rooms, options.room, {options.language, options.fullScreen, options.compressFrames, options.noSound, options.skipBossTalk});
  }

  const auto view = options.useCamera ? oh::SceneView::Camera : oh::SceneView::Room;
  const auto scene = oh::loadGmxScene(oh::roomPath(rooms, options.room.value_or(oh::RoomId::StationEntrance)), view);
  return oh::runMacApp(scene, rooms, options.capture);
}
