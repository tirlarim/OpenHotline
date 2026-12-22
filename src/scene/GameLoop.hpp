#pragma once
#include "FrontEnd.hpp"
#include "PauseMenu.hpp"
#include "Trials.hpp"
#include <types/types.h>
#include <filesystem>
#include <functional>
#include <optional>
#include <span>
#include <string>

namespace oh {

// What the player has asked the inspector for.
struct InspectorRequest {
  bool reset = false;
  bool step = false;
  std::optional<RunTrial> runTrial;
  std::optional<std::pair<usize, DoorTrial>> doorTrial;
  std::optional<AiTrial> aiTrial;
  std::optional<std::pair<CombatTrial, WeaponKind>> combatTrial;

  bool restarts() const { return reset || runTrial || doorTrial || aiTrial || combatTrial; }
};

struct InspectorState {
  bool paused = false;
  bool invulnerable = false;
  // The inspector takes the keys or the mouse for itself.
  bool keyboard = false;
  bool mouse = false;
};

// Everything that the loop needs from the system. The app has a window, a GPU and speakers behind it, and the tests have none.
class GameHost {
public:
  virtual ~GameHost() = default;

  // In nanoseconds.
  virtual u64 now() const = 0;
  // The window has the keyboard.
  virtual bool focused() const = 0;
  // The keys and the buttons that are down, and the place of the mouse in this view.
  virtual PlayerInput heldInput(PixelRect view, const Settings& settings) const = 0;

  virtual InspectorState inspector() const = 0;
  virtual InspectorRequest takeInspectorRequest() = 0;
  virtual void toggleInspector() = 0;
  virtual void hideInspector() = 0;

  // The next frames show full-screen scenes, or this room.
  virtual void showScenes() = 0;
  virtual void showRoom(const Room& room) = 0;

  virtual void play(std::span<const Sound> sounds, f32 volume) = 0;
  virtual void stop(Sound sound) = 0;

  // The player has changed them. Saves them and loads the texts of their language.
  virtual void changeSettings(const Settings& settings) = 0;
  // The program may end itself. On iPadOS only the system ends it, after the player has left for the home screen.
  virtual bool quits() const { return true; }
};

// What to draw in one frame. Without a session or a scene, the view shows the static scene.
struct Frame {
  std::optional<RoomSession> walk;
  const Room* room = nullptr;
  // Builds a full-screen scene, such as the title or the results, for the size that the window shows.
  std::function<GmxScene(glm::vec2)> scene;
  f32 fade = 0;
  bool leaving = false;
  u64 step = 0;
  std::optional<glm::vec2> cursor;
  // With a menu, everything above is the frozen picture behind it.
  const PauseMenu* pause = nullptr;
  // The controls of a touch screen, over everything else. The window adds them. In GMX pixels of what the window shows,
  // from its top-left corner.
  std::vector<SpriteDraw> controls;
};

// The main menu, the pause menu and the game itself. Every frame takes the presses, makes the steps that are due, and then
// tells what to show and what to play.
class GameLoop {
public:
  // What the player controls now. A menu and a pause are never open at once.
  enum class Mode { Menu, Pause, Game };
  enum class Button { Left, Right, Middle };

  // The simulation always advances in 60 Hz steps of real time. Frames follow the display
  // and show the motion between the last two steps, so neither rate affects the other.
  static constexpr u64 stepTime = 16'666'667;
  // A longer frame slows the game down instead of making it jump.
  static constexpr u64 maxSteps = 6;

  // The host must outlive the loop. Without a seed each room is the same every time.
  GameLoop(GameHost& host, const std::filesystem::path& rooms, std::optional<RoomId> start, const GameProgress& progress, Settings settings, std::optional<u32> seed = {});
  GameLoop(const GameLoop&) = delete;
  GameLoop& operator=(const GameLoop&) = delete;

  // Opens the logos before the title screen, or the room of the start. Call it when the host is ready.
  void begin();
  void press(const Key& key);
  void press(Button button);
  // A button or a trigger of a gamepad, for the page of the options that binds them.
  void press(PadInput input);
  void release(Button button);
  // A finger has tapped the picture at this place, from the center of the view.
  void tap(glm::vec2 place);
  // One frame after the presses. Returns false when the player quits.
  bool advance();

  Mode mode() const { return front_ ? Mode::Menu : pause_ ? Mode::Pause : Mode::Game; }
  const GameRun& run() const { return run_; }
  const FrontEnd* menu() const { return front_ ? &*front_ : nullptr; }
  const PauseMenu* pause() const { return pause_ ? &pause_->menu : nullptr; }
  const Settings& settings() const { return settings_; }
  u64 steps() const { return steps_; }

  // The result lives until the next call of advance.
  Frame frame() const;
  // The picture has changed without a step. Returns true once.
  bool takeRedraw() { return std::exchange(redraws_, false); }
  // In seconds.
  f64 untilNextStep() const { return static_cast<f64>(stepTime - std::min(elapsed_, stepTime)) / 1e9; }
  std::optional<Music> music() const;
  f32 musicVolume() const;
  f32 sirenVolume() const;
  std::string title() const;
  // The game draws its own crosshair, and so does the puzzle. The system cursor returns for menus and outside the view.
  bool showsSystemCursor() const;
  // The mouse has to stay in the picture.
  bool confinesMouse() const { return showsCrosshair() && mode() == Mode::Game; }

private:
  // What follows a step: the next one if it is due, the rest of the frame, or the end of the program.
  enum class Next { Step, Frame, Quit };

  // The menu and the moment that it froze.
  struct Pause {
    PauseMenu menu;
    f32 amount;
    std::optional<glm::vec2> look;
    bool back = false;
  };

  // Prepares the renderer for what the next frames draw. Call it after everything that may change the room or open
  // or close a scene. Nothing else picks the mode of the renderer.
  void showCurrent();
  void showTitle(FrontEnd::Start start = FrontEnd::Start::Title);
  bool confirms() const;
  // A click or a tap in a menu since the last step, from the center of the view.
  std::optional<glm::vec2> menuClick() const;
  void goBack();
  void restart(const InspectorRequest& request);
  void keepTime();
  void readInput();
  // Makes the steps that are due. Returns false when the player quits.
  bool stepAll();
  Next stepMenu();
  Next stepPause();
  Next stepGame();
  void stepRoom();

  // The elapsed share of the next step.
  f32 motion() const { return static_cast<f32>(elapsed_) / static_cast<f32>(stepTime); }
  f32 soundVolume() const { return static_cast<f32>(settings_.sound) / 100; }
  // The inspector has stopped the room. It cannot stop a scene.
  bool frozen() const { return host_.inspector().paused && !run_.showsScene(); }
  bool showsCrosshair() const { return mode() != Mode::Menu && look_ && !run_.showsScene() && !host_.inspector().paused; }

  GameHost& host_;
  std::filesystem::path rooms_;
  std::optional<RoomId> start_;
  Settings settings_;
  FrontEndArt frontArt_;
  GameRun run_;
  std::optional<FrontEnd> front_;
  std::optional<Pause> pause_;

  u64 steps_ = 0;
  u64 previous_ = 0;
  u64 elapsed_ = 0;
  bool redraws_ = true;
  // The player hears the game in this frame.
  bool heard_ = true;
  // Falls to zero while the player uses another app.
  f32 loudness_ = 1;

  // The presses since the last step, and the input of this frame.
  PlayerInput pending_;
  PlayerInput input_;
  std::optional<glm::vec2> look_;
  bool retry_ = false;
  bool back_ = false;
  bool frontBack_ = false;
  std::optional<Key> frontKey_;
  std::optional<PadInput> frontButton_;
};

}
