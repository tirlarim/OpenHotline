#include "pch.h"

#include "App.hpp"
#include "macos/MacApp.hpp"

i32 App::run(const std::span<const std::string_view> args) {
  if (args.size() == 1 && args.front() == "--fixture") return openhotline::runMacApp(false);
  if (args.size() == 1 && args.front() == "--check-window") return openhotline::runMacApp(true);
  if (args.size() == 2 && args.front() == "--capture") return openhotline::runMacApp(true, args[1]);
  fmt::println("Usage: OpenHotline [--help | --fixture | --check-window | --capture PATH]");
  fmt::println("The rendering options use the bundled Service Bay test fixture.");
  return args.empty() || (args.size() == 1 && args.front() == "--help") ? 0 : 2;
}
