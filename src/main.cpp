#include "pch.h"
#include "App.hpp"
#include "AppOptions.hpp"
#include <CLI/CLI.hpp>
#include <TargetConditionals.h>
#if TARGET_OS_IOS
// UIKit owns the start of an app. SDL starts UIApplication and calls this main from it.
#include <SDL3/SDL_main.h>
#endif

i32 main(const i32 argc, char* argv[]) try {
#ifdef DEBUG
  Logger::setLevel(Logger::Level::Trace);
#endif
  AppOptions options;
  CLI::App cli;
  configureCommandLine(cli, options);
  CLI11_PARSE(cli, argc, argv);
  const auto app = std::make_unique<App>();
  return app->run(options);
} catch (const TracedBaseError& error) {
  Logger::critical("{}", getExceptionChain(error));
  return 1;
} catch (const std::exception& exception) {
  Logger::critical("Exception happened :: {}", exception.what());
  return 1;
} catch (...) {
  Logger::critical("Unknown Exception happened, exit.");
  return 1;
}
