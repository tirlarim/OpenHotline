#include "errors/RuntimeError.hpp"
#include "gmx/AssetFiles.hpp"
#include "gmx/BinaryFile.hpp"
#include "gmx/Catalog.hpp"
#include "gmx/SoundSources.hpp"
#include "scene/ChapterTitle.hpp"
#include "scene/CityDrive.hpp"
#include "scene/FrontEnd.hpp"
#include "scene/GmxScene.hpp"
#include "scene/PartTitle.hpp"
#include "scene/PauseMenu.hpp"
#include "scene/Results.hpp"
#include "scene/WalkRoom.hpp"

#include <logger/Logger.hpp>
#include <types/types.h>

#include <filesystem>
#include <span>
#include <string>

namespace openhotline {
namespace {

namespace fs = std::filesystem;

void collectAssets(const fs::path& source) {
  const auto rooms = source / "rooms";
  for (const auto id : walkRooms) {
    const auto path = roomPath(rooms, id);
    loadGmxScene(path);
    loadWalkRoom(path);
  }
  loadGmxScanlines(rooms);
  loadPauseArt(rooms);
  loadFrontEndArt(rooms);
  loadResultsArt(rooms);
  loadPartTitleArt(rooms);
  loadChapterTitleArt(rooms);
  loadCityArt(rooms);
  loadGmxSounds(rooms);
  for (const auto& music : findGmxMusic(rooms)) gmx::recordAssetFile(music);
}

std::string depfilePath(const fs::path& path) {
  std::string escaped;
  for (const auto character : path.native()) {
    if (character == ' ' || character == '#' || character == ':') escaped += '\\';
    if (character == '$') escaped += '$';
    escaped += character;
  }
  return escaped;
}

void writeText(const fs::path& path, const std::string& text) {
  gmx::writeBinaryFile(path, std::span(reinterpret_cast<const u8*>(text.data()), text.size()));
}

void listAssets(const fs::path& source, const fs::path& selection, const fs::path& catalog, const fs::path& manifest, const fs::path& depfile) {
  gmx::AssetFiles assets;
  collectAssets(source);
  // The catalog names every one of these files, so all of them belong to the bundle.
  for (const auto& [name, sprite] : assets.definitions.sprites) assets.paths.insert(sprite.frames.begin(), sprite.frames.end());
  for (const auto& [name, texture] : assets.definitions.backgrounds) assets.paths.insert(texture);
  for (const auto& [name, font] : assets.definitions.fonts) assets.paths.insert(font.texture);
  for (const auto& [name, sound] : assets.definitions.sounds) assets.paths.insert(sound.file);
  std::string dependencies = depfilePath(manifest) + ":";
  std::string listing;
  for (const auto& file : assets.paths) {
    const auto relative = file.lexically_relative(source);
    if (relative.empty() || *relative.begin() == "..") {
      throw RuntimeError("Asset lies outside the GMX project: {}", file.string());
    }
    dependencies += " " + depfilePath(file);
    // The catalog replaces the XML files.
    if (file.extension() != ".gmx") listing += relative.generic_string() + '\n';
  }
  writeText(depfile, dependencies + '\n');
  writeText(selection, listing);
  gmx::writeBinaryFile(catalog, gmx::packCatalog(assets.definitions, source));
}

}
}

i32 main(i32 argc, char* argv[]) try {
  if (argc != 6) throw openhotline::RuntimeError("Usage: list_openhotline_assets GMX_SOURCE SELECTION CATALOG MANIFEST DEPFILE");
  openhotline::listAssets(std::filesystem::absolute(argv[1]).lexically_normal(), argv[2], argv[3], std::filesystem::absolute(argv[4]), argv[5]);
  return 0;
} catch (const std::exception& error) {
  tlr::Logger::critical("Could not package game resources: {}", error.what());
  return 1;
}
