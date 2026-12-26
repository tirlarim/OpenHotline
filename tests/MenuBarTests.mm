#include "TestSupport.hpp"
#include "app/GameWindow.hpp"
#include "scene/GameLoop.hpp"
#import <AppKit/AppKit.h>
#include <SDL3/SDL.h>
#include <types/types.h>
#include <concepts>
#include <memory>
#include <optional>
#include <span>

namespace oh::test {
namespace {

// The clock and the keyboard focus of the real window, and nothing to draw or to play with.
class WindowHost final : public GameHost {
public:
  explicit WindowHost(const GameWindow& window) : window_(window) {}

  u64 now() const override { return SDL_GetTicksNS(); }
  bool focused() const override { return SDL_GetKeyboardFocus() == window_.handle(); }
  PlayerInput heldInput(PixelRect, const Settings&) const override { return {.look = glm::vec2(40, 0)}; }
  InspectorState inspector() const override { return {}; }
  InspectorRequest takeInspectorRequest() override { return {}; }
  void toggleInspector() override {}
  void hideInspector() override {}
  void showScenes() override {}
  void showRoom(const Room&) override {}
  void play(std::span<const Sound>, f32) override {}
  void stop(Sound) override {}
  void changeSettings(const Settings&) override {}

private:
  const GameWindow& window_;
};

using MenuBarTest = GameTest;

// Fills the screen for a few seconds and needs the keyboard focus, so it runs only by hand:
//   metro_walk_test --gtest_also_run_disabled_tests --gtest_filter='MenuBarTest.*'
TEST_F(MenuBarTest, DISABLED_FollowsTheCursorInFullScreen) {
  GameWindow window;
  WindowHost host(window);
  GameLoop loop(host, rooms, RoomId::StationEntrance, {}, {});
  loop.begin();
  window.open({0, 0, 480, 270}, {.fullScreen = false});
  const auto until = [&]<std::predicate Condition>(Condition condition) {
    for (const auto end = SDL_GetTicks() + 6'000; SDL_GetTicks() < end && !condition();) {
      @autoreleasepool {
        SDL_Event event{};
        while (SDL_PollEvent(&event)) {}
        loop.advance();
        window.update(loop);
        SDL_Delay(8);
      }
    }
    return condition();
  };
  // Without this, the menu bar comes when the mouse touches the top of the screen.
  const auto locked = [] { return (NSApp.currentSystemPresentationOptions & NSApplicationPresentationHideMenuBar) != 0; };
  const auto size = [&] {
    std::pair<i32, i32> size;
    SDL_GetWindowSize(window.handle(), &size.first, &size.second);
    return size;
  };
  ASSERT_TRUE(until([&] { return host.focused(); })) << "Another app keeps the focus";
  // macOS can refuse the full screen to a program that has just come from a terminal. SDL_SyncWindow waits for the end of
  // the animation.
  for (i32 tries = 0; tries < 4 && !window.place().fullScreen; ++tries) {
    SDL_SetWindowFullscreen(window.handle(), true);
    SDL_SyncWindow(window.handle());
  }
  ASSERT_TRUE(window.place().fullScreen);
  const Key confirm{40, "Return"};
  const Key escape{41, "Escape"};
  if (loop.run().player().choosingMask()) loop.press(confirm);

  EXPECT_TRUE(until([&] { return window.place().fullScreen && loop.confinesMouse() && locked(); })) << "The aim must not open the menu";
  const auto filled = size();
  loop.press(escape);
  EXPECT_TRUE(until([&] { return loop.mode() == GameLoop::Mode::Pause && !locked(); })) << "The pause has a cursor";
  EXPECT_TRUE(window.place().fullScreen);
  EXPECT_EQ(size(), filled) << "The picture must not jump";
  loop.press(escape);
  EXPECT_TRUE(until([&] { return loop.mode() == GameLoop::Mode::Game && locked(); }));
  EXPECT_EQ(size(), filled);
}

}
}
