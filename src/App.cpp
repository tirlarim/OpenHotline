#include "pch.h"

#include "App.hpp"

i32 App::run(const std::span<const std::string_view> args) {
  fmt::println("Usage: OpenHotline [--help]");
  fmt::println("See ROADMAP.md for the current progress on M1.");
  return args.empty() || (args.size() == 1 && args.front() == "--help") ? 0 : 2;
}
