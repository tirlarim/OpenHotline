#include "pch.h"
#include "AppOptions.hpp"
#include "scene/Chapter.hpp"
#include <CLI/CLI.hpp>

namespace {

std::string roomList() {
  std::string list = "Rooms, by number or name, with their levels:\n";
  for (usize index = 0; index < oh::storyRooms.size(); ++index) {
    const auto room = oh::storyRooms[index];
    list += fmt::format("  {:>2}  {:<22}{}\n", index + 1, oh::roomName(room), oh::chapterInfo(oh::chapterOf(room)).name);
  }
  list += "Levels, which start at the first room of the mission:\n";
  for (usize index = 0; index < oh::playableChapters; ++index) {
    list += fmt::format("  {}\n", oh::chapterInfo(static_cast<oh::Chapter>(index)).name);
  }
  return list;
}

}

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
  const CLI::Validator roomValue(
      [](const std::string& room) {
        return oh::findRoom(room) ? std::string{} : fmt::format("there is no room '{}'\n{}", room, roomList());
      },
      "");
  cli.add_option_function<std::string>(
         "--room", [&options](const std::string& room) { options.room = oh::findRoom(room); },
         "Start in this room without the title screen. The list is below")
      ->check(roomValue)
      ->type_name("ROOM");
  cli.add_option("--language", options.language, "Use this language, such as ru, instead of the one in the options")->type_name("CODE");
  auto* staticView = cli.add_flag("--static", options.staticView, "Show the full room")->disable_flag_override();
  cli.add_flag("--camera", options.useCamera, "Show the saved GMX view")->disable_flag_override()->excludes(staticView);
  cli.add_option("--capture", options.capture, "Export a static frame to PNG without opening a window")
      ->check(pathValue)
      ->type_name("PATH");
  cli.add_flag("--profile", options.profile, "Measure the loading and the frames of every room, or of --room, without a window")
      ->disable_flag_override()
      ->excludes("--static", "--camera", "--capture");
  cli.add_flag("--full-screen,!--window", options.fullScreen,
               "Start in full screen or in a window, only this time. Without either the game opens as it was closed, and in full screen the first time")
      ->excludes("--static", "--camera", "--capture", "--profile");
  cli.add_flag("--compress-frames", options.compressFrames, "Let macOS compress the frames. For scripts/check_full_screen.sh only")
      ->disable_flag_override();
  cli.add_flag("--no-sound", options.noSound, "Play neither the sounds nor the music")->disable_flag_override();
  cli.add_flag("--skip-boss-talk,!--repeat-boss-talk", options.skipBossTalk,
               "Rewind what a boss says before his fight after the first time, or let him repeat it after each death. The game remembers the choice");
  cli.footer(roomList() + "\n"
      "Walk with WASD or arrow keys. Aim with the mouse, hold Shift to look further, and walk into open stairs. "
      "Walk into the car after clearing the station wave or the alley encounter.\n"
      "Press the scroll wheel or E over an enemy to lock on to him.\n"
      "Press Tab or F1 to open the Metro inspector.\n"
      "Press R to retry the room or current inspector trial.");
}
