#include "pch.h"

#include "AppOptions.hpp"

#include <CLI/CLI.hpp>

void configureCommandLine(CLI::App& cli, AppOptions& options) {
  // CLI11 accepts an option name as a value, so "--capture --static" would write a file named "--static".
  const CLI::Validator pathValue(
      [](const std::string& path) {
        return path.empty() || path.starts_with("--") ? fmt::format("expected a path, got '{}'", path) : std::string{};
      },
      "");

  cli.name("OpenHotline");
  cli.description("OpenHotline - native macOS viewer and walk-through for GMX rooms");
  cli.get_formatter()->enable_footer_formatting(false);
  cli.add_option("--room", options.room, "Start in this GMX room without the title screen")
      ->check(pathValue)
      ->type_name("PATH");
  auto* staticView = cli.add_flag("--static", options.staticView, "Show the full room")->disable_flag_override();
  cli.add_flag("--camera", options.useCamera, "Show the saved GMX view")->disable_flag_override()->excludes(staticView);
  cli.add_option("--capture", options.capture, "Export a static frame to PNG without opening a window")
      ->check(pathValue)
      ->type_name("PATH");
  cli.footer(
      "Walk with WASD or arrow keys. Aim with the mouse, hold Shift to look further, and walk into open stairs. "
      "Walk into the car after clearing the station wave or the alley encounter.\n"
      "Press the scroll wheel or E over an enemy to lock on to him.\n"
      "Press Tab or F1 to open the Metro inspector.\n"
      "Press R to retry the room or current inspector trial.");
}
