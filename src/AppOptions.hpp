#pragma once
#include "pch.h"
#include "scene/RoomId.hpp"

namespace CLI {
class App;
}

struct AppOptions {
  std::optional<oh::RoomId> room;
  // A code such as "ru". Empty for the language in the options of the game.
  std::string language;
  std::filesystem::path capture;
  bool staticView{false};
  bool useCamera{false};
  bool profile{false};
  std::optional<bool> fullScreen;
  // Only to find out whether macOS still shows purple stripes. See docs/macos-workarounds.md.
  bool compressFrames{false};
  bool noSound{false};
  // Without it the game goes by its last choice.
  std::optional<bool> skipBossTalk;
};

// Options must outlive the CLI::App that binds to them.
void configureCommandLine(CLI::App& cli, AppOptions& options);
