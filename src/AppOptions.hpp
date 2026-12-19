#pragma once

#include "pch.h"

#include "scene/RoomId.hpp"

namespace CLI {
class App;
}

struct AppOptions {
  std::optional<openhotline::RoomId> room;
  // A code such as "ru". Empty for the language in the options of the game.
  std::string language;
  std::filesystem::path capture;
  bool staticView{false};
  bool useCamera{false};
  bool profile{false};
};

// Options must outlive the CLI::App that binds to them.
void configureCommandLine(CLI::App& cli, AppOptions& options);
