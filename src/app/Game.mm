#include "Game.hpp"
#include "GameWindow.hpp"
#include "GamepadControls.hpp"
#include "storage/OldProfile.hpp"
#include "audio/AudioEngine.hpp"
#include "audio/MusicPlayer.hpp"
#include "audio/SoundPlayer.hpp"
#include "errors/RuntimeError.hpp"
#include "inspector/Inspector.hpp"
#include "render/GpuGate.hpp"
#include "render/MetalView.hpp"
#include "render/Profile.hpp"
#include "scene/GameLoop.hpp"
#include "scene/GmxScene.hpp"
#include "scene/Texts.hpp"
#include "scene/ViewFit.hpp"
#include "storage/Storage.hpp"
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#import <QuartzCore/CAMetalLayer.h>
#include <SDL3/SDL.h>
#include <logger/Logger.hpp>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <memory>
#include <random>
#include <string>

namespace oh {
namespace {

bool windowEvent(const SDL_Event& event, bool& needsFrame) {
  switch (event.type) {
    case SDL_EVENT_QUIT:
    case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
      return false;
    case SDL_EVENT_WINDOW_EXPOSED:
    case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
    case SDL_EVENT_WINDOW_RESTORED:
      needsFrame = true;
      break;
    default:
      break;
  }
  return true;
}

// The language of this start or of the player, or the first one in the settings of the system that the game has.
std::string_view chosenLanguage(const Settings& settings) {
  if (!settings.startLanguage.empty()) return settings.startLanguage;
  if (std::ranges::contains(languages(), settings.language)) return settings.language;
  std::vector<std::string> preferred;
  for (NSString* name in NSLocale.preferredLanguages) preferred.emplace_back(name.UTF8String);
  return supportedLanguage(preferred);
}

Storage openStorage() {
  Storage storage(saveDirectory());
  importOldProfile(NSUserDefaults.standardUserDefaults, storage);
  return storage;
}

// The settings of the player with the choices of the command line. Everything after this needs the texts.
Settings startSettings(const Storage& storage, const std::filesystem::path& rooms, const GameOptions& options) {
  auto settings = storage.loadSettings();
  if (options.skipBossTalk) {
    settings.skipBossTalk = *options.skipBossTalk;
    storage.save(settings);
  }
  settings.startLanguage = options.language;
  loadTexts(rooms.parent_path(), chosenLanguage(settings));
  return settings;
}

// Gives the game a window, the GPU and the speakers. The game itself is in GameLoop.
class Game final : GameHost {
public:
  Game(const std::filesystem::path& rooms, std::optional<RoomId> start, const GameOptions& options)
      : rooms_(rooms), progress_(storage_.loadProgress()), loop_(*this, rooms, start, progress_, startSettings(storage_, rooms, options), std::random_device{}()),
        scanlineArt_(loadGmxScanlines(rooms)), pauseArt_(loadPauseArt(rooms)),
        renderer_(rooms.parent_path(), openWindow(options.fullScreen), &scanlineArt_, &pauseArt_, options.compressFrames),
        inspector_(renderer_.enableInspector(window_.handle())), music_(audio_, findGmxMusic(rooms)),
        sounds_(audio_, loadGmxSounds(rooms)) {
    if (!options.noSound) audio_.start();
    loop_.begin();
  }
  Game(const Game&) = delete;
  Game& operator=(const Game&) = delete;

  // Returns when the player quits.
  void run() {
    for (;;) {
      @autoreleasepool {
        if (!takeEvents() || !loop_.advance()) {
          keepWindow();
          return;
        }
        music_.play(loop_.music(), loop_.musicVolume());
        sounds_.loop(Sound::Siren, loop_.sirenVolume());
        keepProgress();
        window_.update(loop_);
        gamepad_.follow(touchFacts(loop_));
        const bool redraws = loop_.takeRedraw() || exposed_;
        if (window_.takeRefresh() || redraws) {
          auto frame = loop_.frame();
          // The buttons of the screen give way to a gamepad in the hands.
          if (!gamepad_.active()) frame.controls = window_.controls();
          renderer_.draw(window_.pixelSize(), frame);
        }
        exposed_ = false;
        // The simulation and the music go on without refreshes.
        window_.wait(loop_.untilNextStep());
      }
    }
  }

  u64 now() const override { return SDL_GetTicksNS(); }
  bool focused() const override { return SDL_GetKeyboardFocus() == window_.handle(); }
  PlayerInput heldInput(PixelRect view, const Settings& settings) const override {
    auto input = window_.playerInput(view, settings);
    gamepad_.apply(input, loop_);
    return input;
  }

  InspectorState inspector() const override {
    return {inspector_.paused(), inspector_.invulnerable(), inspector_.captureKeyboard(), inspector_.captureMouse()};
  }
  InspectorRequest takeInspectorRequest() override { return inspector_.takeRequest(); }
  void toggleInspector() override { inspector_.toggle(); }
  void hideInspector() override { inspector_.hide(); }

  void showScenes() override { renderer_.showScenes(); }
  void showRoom(const Room& room) override { renderer_.showRoom(room); }
  void play(std::span<const Sound> sounds, f32 volume) override { sounds_.play(sounds, volume); }
  void stop(Sound sound) override { sounds_.stop(sound); }
  void changeSettings(const Settings& settings) override {
    loadTexts(rooms_.parent_path(), chosenLanguage(settings));
    storage_.save(settings);
  }
  // An app of iPadOS that ends itself leaves a black screen. The progress and the settings are saved as they change, so
  // nothing is lost when the system ends the game in the background.
  bool quits() const override { return !TARGET_OS_IOS; }

private:
  // The game opens as the player has closed it, unless the command line chooses for this one start.
  CAMetalLayer* openWindow(std::optional<bool> fullScreen) {
    auto place = storage_.loadWindow();
    keepsWindow_ = !fullScreen;
    if (fullScreen) place.fullScreen = *fullScreen;
    window_.open(loop_.run().room().view, place);
    return window_.layer();
  }

  void keepWindow() {
    if (keepsWindow_) storage_.save(window_.place());
  }

  // Returns false when the window closes.
  bool takeEvents() {
    SDL_Event event{};
    while (SDL_PollEvent(&event)) {
      if (gamepad_.takeEvent(event, loop_) || window_.takeEvent(event, loop_)) continue;
      inspector_.processEvent(event);
      if (!windowEvent(event, exposed_)) return false;
      // A crash keeps the choice of the full screen, if not the last size of the window.
      if (event.type == SDL_EVENT_WINDOW_ENTER_FULLSCREEN || event.type == SDL_EVENT_WINDOW_LEAVE_FULLSCREEN) keepWindow();
      if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat) loop_.press(keyFor(event.key.scancode));
      if (event.type != SDL_EVENT_MOUSE_BUTTON_DOWN && event.type != SDL_EVENT_MOUSE_BUTTON_UP) continue;
      const auto button = event.button.button == SDL_BUTTON_LEFT ? std::optional(GameLoop::Button::Left) :
                          event.button.button == SDL_BUTTON_RIGHT ? std::optional(GameLoop::Button::Right) :
                          event.button.button == SDL_BUTTON_MIDDLE ? std::optional(GameLoop::Button::Middle) : std::nullopt;
      if (!button) continue;
      if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN) loop_.press(*button);
      else loop_.release(*button);
    }
    return true;
  }

  void keepProgress() {
    if (loop_.run().progress() == progress_) return;
    progress_ = loop_.run().progress();
    storage_.save(progress_);
  }

  std::filesystem::path rooms_;
  Storage storage_ = openStorage();
  // The command line has chosen the window for this start only. The window opens before the members below it.
  bool keepsWindow_ = true;
  GameProgress progress_;
  // Knows the room for which the window opens, so it comes first. It calls nothing here before it begins.
  GameLoop loop_;
  ScanlineArt scanlineArt_;
  PauseArt pauseArt_;
  GameWindow window_;
  GamepadControls gamepad_;
  MetalView renderer_;
  Inspector& inspector_;
  AudioEngine audio_;
  // Comes before the sounds, because the engine starts the players in this order and the many voices take longer.
  MusicPlayer music_;
  SoundPlayer sounds_;
  // The system has uncovered or resized the window.
  bool exposed_ = true;
};

}

std::filesystem::path bundledRooms() {
  @autoreleasepool {
    const std::filesystem::path resources(NSBundle.mainBundle.resourceURL.fileSystemRepresentation);
    auto rooms = resources / "Game/rooms";
    if (!std::filesystem::is_directory(rooms)) {
      throw RuntimeError("OpenHotline.app is missing its game resources. Run scripts/import_gmx.py and build again.");
    }
    return rooms;
  }
}

i32 runProfile(const std::filesystem::path& rooms, std::optional<RoomId> room) {
  @autoreleasepool {
    id<MTLDevice> device = openDevice();
    if (!device) throw RuntimeError("There is no GPU to profile");
    profileRooms(rooms, room ? std::span(&*room, 1) : std::span<const RoomId>(storyRooms), bundledShaders(device));
    return 0;
  }
}

i32 runStaticView(const GmxScene& scene, const std::filesystem::path& rooms, const std::filesystem::path& capture) {
  @autoreleasepool {
    if (!capture.empty()) {
      MetalView(rooms.parent_path()).capture(scene, std::filesystem::absolute(capture));
      return 0;
    }

    GameWindow window;
    window.open(scene.camera, {.fullScreen = false});
    MetalView renderer(rooms.parent_path(), window.layer());
    renderer.showStatic(scene);
    bool needsFrame = true;

    for (;;) {
      @autoreleasepool {
        SDL_Event event{};
        if (needsFrame || !renderer.presented()) {
          while (SDL_PollEvent(&event)) {
            if (!windowEvent(event, needsFrame)) return 0;
          }
          needsFrame = !renderer.draw(window.pixelSize());
          SDL_Delay(16);
        } else if (SDL_WaitEventTimeout(&event, 250) && !windowEvent(event, needsFrame)) {
          return 0;
        }
      }
    }
  }
}

i32 runGame(const std::filesystem::path& rooms, std::optional<RoomId> start, const GameOptions& options) {
  @autoreleasepool {
    Game(rooms, start, options).run();
    return 0;
  }
}

}
