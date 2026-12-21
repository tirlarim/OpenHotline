#pragma once
#include "scene/Results.hpp"
#include "scene/Settings.hpp"
#include <types/types.h>
#include <array>
#include <filesystem>
#include <optional>
#include <utility>

namespace oh {

// Scancode names stay the same in every language of the keyboard.
Key keyFor(i32 code);
bool isShift(i32 code);

// The keys with these codes, if every control gets one of its own.
std::optional<std::array<Key, controlCount>> keysFor(const std::array<i32, controlCount>& codes);

// The game window as the player left it. A new player gets the full screen.
struct WindowPlace {
  bool fullScreen = true;
  // In points, outside of full screen. Empty for the size that the game chooses.
  std::optional<std::pair<i32, i32>> size;
  std::optional<std::pair<i32, i32>> position;

  bool operator==(const WindowPlace&) const = default;
};

// What the game remembers between two starts: settings.json, progress.json and window.json in one directory. The schemas in
// resources/ describe them. A file that is missing gives a new player.
class Storage {
public:
  explicit Storage(std::filesystem::path directory);

  bool hasSettings() const;
  bool hasProgress() const;
  bool hasWindow() const;

  // A damaged file moves aside, so the next save does not replace it.
  Settings loadSettings() const;
  GameProgress loadProgress() const;
  WindowPlace loadWindow() const;

  // The game goes on if the disk refuses a file.
  void save(const Settings& settings) const;
  void save(const GameProgress& progress) const;
  void save(const WindowPlace& window) const;

private:
  std::filesystem::path settings_;
  std::filesystem::path progress_;
  std::filesystem::path window_;
};

// Where the system keeps the files of this player.
std::filesystem::path saveDirectory();

}
