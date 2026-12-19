#include "errors/RuntimeError.hpp"
#include "gmx/AssetFiles.hpp"
#include "gmx/SoundSources.hpp"
#include "scene/FrontEnd.hpp"
#include "scene/GmxScene.hpp"
#include "scene/PauseMenu.hpp"
#include "scene/Results.hpp"
#include "scene/WalkRoom.hpp"

#include <logger/Logger.hpp>
#include <types/types.h>

#include <filesystem>
#include <fstream>
#include <string>

namespace openhotline {
namespace {

namespace fs = std::filesystem;

void collectAssets(const fs::path& source) {
  const auto rooms = source / "rooms";
  for (const auto id : {RoomId::StationEntrance, RoomId::StationDownstairs, RoomId::Alley}) {
    const auto path = roomPath(rooms, id);
    loadGmxScene(path);
    loadWalkRoom(path);
  }
  loadGmxScanlines(rooms);
  loadPauseArt(rooms);
  loadFrontEndArt(rooms);
  loadResultsArt(rooms);
  for (const auto& sound : loadGmxSounds(rooms)) gmx::recordAssetFile(sound.file);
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

void packAssets(const fs::path& source, const fs::path& manifest, const fs::path& depfile) {
  gmx::AssetFiles assets;
  collectAssets(source);
  const auto destination = manifest.parent_path();
  std::string dependencies = depfilePath(manifest) + ":";
  std::string listing;
  for (const auto& file : assets.paths()) {
    const auto relative = file.lexically_relative(source);
    if (relative.empty() || *relative.begin() == "..") {
      throw RuntimeError("Asset lies outside the GMX project: {}", file.string());
    }
    const auto output = destination / relative;
    fs::create_directories(output.parent_path());
    fs::copy_file(file, output, fs::copy_options::overwrite_existing);
    dependencies += " " + depfilePath(file);
    listing += relative.generic_string() + '\n';
  }
  std::ofstream dependencyFile;
  dependencyFile.exceptions(std::ios::failbit | std::ios::badbit);
  dependencyFile.open(depfile);
  dependencyFile << dependencies << '\n';
  dependencyFile.close();

  std::ofstream manifestFile;
  manifestFile.exceptions(std::ios::failbit | std::ios::badbit);
  manifestFile.open(manifest);
  manifestFile << listing;
  manifestFile.close();
}

}
}

i32 main(i32 argc, char* argv[]) try {
  if (argc != 4) throw openhotline::RuntimeError("Usage: pack_openhotline_assets GMX_SOURCE MANIFEST DEPFILE");
  openhotline::packAssets(std::filesystem::absolute(argv[1]).lexically_normal(), std::filesystem::absolute(argv[2]), argv[3]);
  return 0;
} catch (const std::exception& error) {
  tlr::Logger::critical("Could not package game resources: {}", error.what());
  return 1;
}
