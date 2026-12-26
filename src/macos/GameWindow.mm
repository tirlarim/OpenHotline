#include "app/GameWindow.hpp"
#include "app/HeldKeys.hpp"
#include "AboutWindow.hpp"
#include "BugReport.hpp"
#include "DisplayLink.hpp"
#include "Updates.hpp"
#include "errors/RuntimeError.hpp"
#include "scene/ViewFit.hpp"
#import <AppKit/AppKit.h>
#include <SDL3/SDL_metal.h>
#include <logger/Logger.hpp>
#include <algorithm>
#include <optional>
#include <string>
#include <tuple>

namespace oh {
namespace {

RuntimeError sdlError(const char* operation) {
  return RuntimeError("{}: {}", operation, SDL_GetError());
}

// macOS 26 and later cut the icon of every bundle to a rounded shape. An image that the running app sets itself stays
// as it is, so the square picture keeps its corners in the Dock and in the app switcher until the game closes.
void showSquareIcon() {
  // The file itself, because NSWorkspace returns the icon of the bundle already cut.
  auto* url = [NSBundle.mainBundle URLForResource:@"OpenHotline" withExtension:@"icns"];
  NSImage* icon = url ? [[NSImage alloc] initWithContentsOfURL:url] : nil;
  if (!icon) {
    // The game can be played without it.
    Logger::warning("The app bundle is missing its icon");
    return;
  }
  NSApplication.sharedApplication.applicationIconImage = icon;
}

glm::dvec2 sizeOf(CGSize size) {
  return {size.width, size.height};
}

}

struct GameWindow::State {
  State() {
    NSString* version = [NSBundle.mainBundle objectForInfoDictionaryKey:@"CFBundleShortVersionString"];
    SDL_SetAppMetadata("OpenHotline", version.UTF8String, "org.openhotline.app");
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) throw sdlError("Could not start SDL video");
    // SDL has to create the application object and its menu first, because it needs a class of its own.
    showSquareIcon();
    replaceAboutPanel(NSApp.mainMenu);
    addBugReportItem(NSApp.mainMenu);
  }

  ~State() {
    showCursor(true);
    // A full-screen window has a space of its own. If it disappears together with the space, macOS draws the next app,
    // such as a browser in its own full screen, over the desktop. So the window goes back to the desktop first.
    if (window_ && (SDL_GetWindowFlags(window_) & SDL_WINDOW_FULLSCREEN)) {
      // Nobody wants to see a small window for a moment, so it goes unseen.
      view().window.alphaValue = 0;
      SDL_SetWindowFullscreen(window_, false);
      SDL_SyncWindow(window_);
    }
    if (view_) SDL_Metal_DestroyView(view_);
    if (window_) SDL_DestroyWindow(window_);
    SDL_Quit();
  }

  // A saved place that no screen shows any more gives a window in the middle of the main screen.
  void open(PixelRect camera, const WindowPlace& place) {
    constexpr auto flags = SDL_WINDOW_METAL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
    std::optional<SDL_Rect> saved;
    if (place.size && place.position) saved = SDL_Rect{place.position->first, place.position->second, place.size->first, place.size->second};
    const auto display = saved ? SDL_GetDisplayForRect(&*saved) : 0;
    SDL_Rect usable{};
    const bool known = SDL_GetDisplayUsableBounds(display ? display : SDL_GetPrimaryDisplay(), &usable);
    i32 scale = 3;
    if (known) scale = std::max(1, std::min({scale, usable.w / camera.width, (usable.h - 32) / camera.height}));
    auto width = camera.width * scale;
    auto height = camera.height * scale;
    if (place.size) std::tie(width, height) = *place.size;
    if (known) {
      width = std::min(width, usable.w);
      height = std::min(height, usable.h);
    }
    window_ = SDL_CreateWindow("OpenHotline", std::max(width, minimumSize.first), std::max(height, minimumSize.second), flags);
    if (!window_) throw sdlError("Could not create a window");
    SDL_SetWindowMinimumSize(window_, minimumSize.first, minimumSize.second);
    if (display) SDL_SetWindowPosition(window_, saved->x, saved->y);
    windowed_ = currentPlace();
    view_ = SDL_Metal_CreateView(window_);
    if (!view_) throw sdlError("Could not create an SDL Metal view");
    SDL_RaiseWindow(window_);
    if (place.fullScreen && !SDL_SetWindowFullscreen(window_, true)) throw sdlError("Could not fill the screen");
  }

  // The full screen, and the size and the place of the window outside of it.
  WindowPlace place() const {
    auto place = fullScreen() ? windowed_ : currentPlace();
    place.fullScreen = fullScreen();
    return place;
  }

  // Remembers the window while it is outside of full screen. Call it after its events.
  void follow() {
    if (!fullScreen() && !(SDL_GetWindowFlags(window_) & SDL_WINDOW_MINIMIZED)) windowed_ = currentPlace();
  }

  CAMetalLayer* layer() const {
    auto* layer = (__bridge CAMetalLayer*)SDL_Metal_GetLayer(view_);
    if (!layer) throw sdlError("Could not get the SDL Metal layer");
    return layer;
  }

  CGSize pixelSize() const {
    i32 width = 0;
    i32 height = 0;
    if (!(SDL_GetWindowFlags(window_) & SDL_WINDOW_MINIMIZED)) {
      if (!SDL_GetWindowSizeInPixels(window_, &width, &height)) throw sdlError("Could not read the drawable size");
    }
    return CGSizeMake(width, height);
  }

  PlayerInput playerInput(PixelRect view, const Settings& settings) const {
    PlayerInput input;
    const auto pixels = pixelSize();
    if (SDL_GetKeyboardFocus() != window_) return input;
    readHeldKeys(input, settings);

    i32 width = 0;
    i32 height = 0;
    i32 windowLeft = 0;
    i32 windowTop = 0;
    if (!SDL_GetWindowSize(window_, &width, &height) || !SDL_GetWindowPosition(window_, &windowLeft, &windowTop) ||
        width <= 0 || height <= 0 || pixels.width <= 0 || pixels.height <= 0) return input;
    f32 x = 0;
    f32 y = 0;
    const auto buttons = SDL_GetMouseState(&x, &y);
    input.attackHeld = (buttons & SDL_BUTTON_LMASK) != 0;
    input.secondaryHeld = (buttons & SDL_BUTTON_RMASK) != 0;
    if (SDL_GetMouseFocus() != window_) {
      // Outside the window the player keeps looking at its edge. Without a place to look at, the view would jump back to him.
      SDL_GetGlobalMouseState(&x, &y);
      x -= static_cast<f32>(windowLeft);
      y -= static_cast<f32>(windowTop);
    }
    const auto cursor = glm::clamp(glm::dvec2(x, y) / glm::dvec2(width, height), 0.0, 1.0);
    // The walk view fills the window.
    input.view = fitView(sizeOf(pixels), view, ViewMode::Fill).view;
    input.look = glm::vec2(cursor - 0.5) * input.view;
    return input;
  }

  // Keeps the mouse in the picture, so a player who looks far ahead does not click at another window. The margin keeps it
  // away from the menu bar, which appears at the top of a full screen, and from the edges that resize a window.
  void confineMouse(bool confined) {
    constexpr i32 margin = 2;
    SDL_Rect area{};
    if (confined && SDL_GetWindowSize(window_, &area.w, &area.h)) area = {margin, margin, area.w - 2 * margin, area.h - 2 * margin};
    if (SDL_RectsEqual(&area, &mouseArea_)) return;
    mouseArea_ = area;
    SDL_SetWindowMouseRect(window_, SDL_RectEmpty(&area) ? nullptr : &area);
  }

  // Two ways, because macOS breaks each of them. SDL only asks AppKit for new cursor rectangles. The request is lost while
  // the window becomes active or fills the screen, and the arrow stays over the game. NSCursor works at once, but the arrow
  // can come back after a touch of the edge where the Dock waits. Then the empty cursor of SDL is in its place.
  // NSCursor hides it on the whole screen, so it has to return over the Dock, the menu bar and the frame of the window.
  void showCursor(bool visible) {
    // The place of the cursor costs a question to the window server, so ask only twenty times per second.
    constexpr u64 interval = 50'000'000;
    if (const auto now = SDL_GetTicksNS(); !visible && now - cursorChecked_ >= interval) {
      cursorOverView_ = cursorOverView();
      cursorChecked_ = now;
    }
    const bool hidden = !visible && NSApp.active && cursorOverView_;
    if (hidden == cursorHidden_) return;
    cursorHidden_ = hidden;
    if (hidden) {
      SDL_HideCursor();
      [NSCursor hide];
    } else {
      [NSCursor unhide];
      SDL_ShowCursor();
    }
  }

  // The menu bar of macOS has the About window, the bug report and the way out of full screen. SDL locks it as long as the
  // game itself has filled the screen, so the game opens it wherever the player has a cursor to point with. During a
  // fight it stays locked, because the aim often goes to the top of the screen.
  void offerMenuBar(bool offered) {
    if (menuBarOffered_ == offered) return;
    menuBarOffered_ = offered;
    SDL_SetHint(SDL_HINT_VIDEO_MAC_FULLSCREEN_MENU_VISIBILITY, offered ? "1" : "0");
  }

  SDL_Window* handle() const { return window_; }
  NSView* view() const { return (__bridge NSView*)view_; }

  // A smaller window would hide the words of the interface.
  static constexpr std::pair<i32, i32> minimumSize{240, 135};

  // AppKit marks the window before it begins to grow to the full screen and unmarks it after the way back. In between
  // the size is neither of the two.
  bool fullScreen() const {
    return (SDL_GetWindowFlags(window_) & SDL_WINDOW_FULLSCREEN) || (view().window.styleMask & NSWindowStyleMaskFullScreen);
  }

  WindowPlace currentPlace() const {
    WindowPlace place{.fullScreen = false};
    i32 width = 0;
    i32 height = 0;
    i32 left = 0;
    i32 top = 0;
    if (SDL_GetWindowSize(window_, &width, &height)) place.size = std::pair(width, height);
    if (SDL_GetWindowPosition(window_, &left, &top)) place.position = std::pair(left, top);
    return place;
  }

  bool cursorOverView() const {
    NSView* content = view();
    NSWindow* frame = content.window;
    if (!frame) return false;
    const auto place = [content convertPoint:frame.mouseLocationOutsideOfEventStream fromView:nil];
    return NSPointInRect(place, content.bounds) &&
           [NSWindow windowNumberAtPoint:NSEvent.mouseLocation belowWindowWithWindowNumber:0] == frame.windowNumber;
  }

  SDL_Window* window_ = nullptr;
  SDL_MetalView view_ = nullptr;
  // NSCursor counts its calls, so each hide needs one unhide.
  bool cursorHidden_ = false;
  bool cursorOverView_ = false;
  u64 cursorChecked_ = 0;
  // Empty before the first frame.
  std::optional<bool> menuBarOffered_;
  // Empty while the mouse can go everywhere.
  SDL_Rect mouseArea_{};
  WindowPlace windowed_;
  std::string title;
  // Exists while the window is open.
  std::optional<DisplayLink> refreshes;
  Updates updates;
};

GameWindow::GameWindow() : state_(std::make_unique<State>()) {}

GameWindow::~GameWindow() = default;

void GameWindow::open(PixelRect camera, const WindowPlace& place) {
  state_->open(camera, place);
  state_->refreshes.emplace(state_->view());
}

WindowPlace GameWindow::place() const { return state_->place(); }
CAMetalLayer* GameWindow::layer() const { return state_->layer(); }
CGSize GameWindow::pixelSize() const { return state_->pixelSize(); }
SDL_Window* GameWindow::handle() const { return state_->handle(); }

PlayerInput GameWindow::playerInput(PixelRect view, const Settings& settings) const {
  return state_->playerInput(view, settings);
}

// The mouse and the keys reach the game as they are.
bool GameWindow::takeEvent(const SDL_Event&, GameLoop&) { return false; }

std::vector<SpriteDraw> GameWindow::controls() const { return {}; }

void GameWindow::update(const GameLoop& loop) {
  if (auto title = loop.title(); title != state_->title) {
    state_->title = std::move(title);
    SDL_SetWindowTitle(state_->handle(), state_->title.c_str());
  }
  state_->follow();
  state_->showCursor(loop.showsSystemCursor());
  state_->offerMenuBar(loop.showsSystemCursor());
  state_->confineMouse(loop.confinesMouse());
  state_->updates.follow(loop.mode() != GameLoop::Mode::Game && loop.showsSystemCursor());
}

bool GameWindow::takeRefresh() { return state_->refreshes->takeRefresh(); }
void GameWindow::wait(f64 seconds) const { state_->refreshes->wait(seconds); }

}
