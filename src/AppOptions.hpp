#pragma once

#include "pch.h"

namespace CLI {
class App;
}

struct AppOptions {
  // Empty selects the default GMX room.
  std::filesystem::path room;
  std::filesystem::path capture;
  bool staticView{false};
  bool useCamera{false};
};

// Options must outlive the CLI::App that binds to them.
void configureCommandLine(CLI::App& cli, AppOptions& options);
