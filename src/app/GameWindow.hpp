#pragma once
#include "scene/GameLoop.hpp"
#include "storage/Storage.hpp"
#include <types/types.h>
#import <QuartzCore/CAMetalLayer.h>
#include <SDL3/SDL.h>
#include <memory>
#include <vector>

namespace oh {

// The window of the game on this system: the layer of the picture, the input of the player and the refreshes of the
// display. src/macos and src/ios each define it, and the build takes the one of its system.
class GameWindow {
public:
  // Starts the video of SDL, which the window needs before anything else.
  GameWindow();
  ~GameWindow();
  GameWindow(const GameWindow&) = delete;
  GameWindow& operator=(const GameWindow&) = delete;

  // A saved place that no screen shows any more gives a window in the middle of the main screen. The camera chooses the
  // size of a new window.
  void open(PixelRect camera, const WindowPlace& place);
  // The full screen, and the size and the place of the window outside of it.
  WindowPlace place() const;

  CAMetalLayer* layer() const;
  // Zero while nobody can see the window.
  CGSize pixelSize() const;
  SDL_Window* handle() const;

  // The keys and the buttons that are down, and the place of the pointer in this view.
  PlayerInput playerInput(PixelRect view, const Settings& settings) const;
  // Returns true for an event that only the window needs. A control of the touch screen gives its presses to the loop.
  bool takeEvent(const SDL_Event& event, GameLoop& loop);
  // Follows what the game shows: the title, the cursor and the controls. Call it once per frame after the events.
  void update(const GameLoop& loop);
  // The pictures of the controls of a touch screen, for the frame. Empty where the player has none.
  std::vector<SpriteDraw> controls() const;

  // Returns true once for one or more refreshes of the display since the last call.
  bool takeRefresh();
  // Sleeps until the next refresh, an input event or the end of the time.
  void wait(f64 seconds) const;

private:
  struct State;
  std::unique_ptr<State> state_;
};

}
