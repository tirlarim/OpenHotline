#include "app/GameWindow.hpp"
#include "app/HeldKeys.hpp"
#include "app/TouchControls.hpp"
#include "errors/RuntimeError.hpp"
#include "scene/ViewFit.hpp"
#import <QuartzCore/QuartzCore.h>
#import <UIKit/UIKit.h>
#include <SDL3/SDL_metal.h>
#include <glm/common.hpp>
#include <memory>
#include <optional>

@interface OpenHotlineRefreshTarget : NSObject
@end

@implementation OpenHotlineRefreshTarget {
  std::shared_ptr<bool> _refreshed;
}

- (instancetype)initWithFlag:(std::shared_ptr<bool>)refreshed {
  if ((self = [super init])) _refreshed = std::move(refreshed);
  return self;
}

- (void)refresh:(CADisplayLink*)link {
  *_refreshed = true;
  CFRunLoopStop(CFRunLoopGetMain());
}

@end

namespace oh {
namespace {

RuntimeError sdlError(const char* operation) {
  return RuntimeError("{}: {}", operation, SDL_GetError());
}

glm::dvec2 sizeOf(CGSize size) {
  return {size.width, size.height};
}

}

struct GameWindow::State {
  State() {
    NSString* version = [NSBundle.mainBundle objectForInfoDictionaryKey:@"CFBundleShortVersionString"];
    SDL_SetAppMetadata("OpenHotline", version.UTF8String, "org.openhotline.app");
    // The controls of the touch screen read the fingers themselves. A finger must not also click like a mouse.
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
    // A swipe from an edge of the screen asks twice before it leaves the game.
    SDL_SetHint(SDL_HINT_IOS_HIDE_HOME_INDICATOR, "2");
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) throw sdlError("Could not start SDL video");
    // iPadOS ends an app that uses the GPU in the background, so the frames stop before the app leaves the screen. The
    // watch runs at once, while the events wait for the next frame.
    if (!SDL_AddEventWatch(watchBackground, this)) throw sdlError("Could not watch the app");
  }

  ~State() {
    SDL_RemoveEventWatch(watchBackground, this);
    if (link) [link invalidate];
    if (view) SDL_Metal_DestroyView(view);
    if (window) SDL_DestroyWindow(window);
    SDL_Quit();
  }

  static bool watchBackground(void* data, SDL_Event* event) {
    auto& state = *static_cast<State*>(data);
    if (event->type == SDL_EVENT_WILL_ENTER_BACKGROUND) state.foreground = false;
    if (event->type == SDL_EVENT_DID_ENTER_FOREGROUND) state.foreground = true;
    return true;
  }

  void open() {
    constexpr auto flags = SDL_WINDOW_METAL | SDL_WINDOW_HIGH_PIXEL_DENSITY | SDL_WINDOW_FULLSCREEN | SDL_WINDOW_BORDERLESS;
    window = SDL_CreateWindow("OpenHotline", 0, 0, flags);
    if (!window) throw sdlError("Could not create a window");
    view = SDL_Metal_CreateView(window);
    if (!view) throw sdlError("Could not create an SDL Metal view");

    auto* target = [[OpenHotlineRefreshTarget alloc] initWithFlag:refreshed];
    link = [CADisplayLink displayLinkWithTarget:target selector:@selector(refresh:)];
    if (!link) throw RuntimeError("Could not create a display link");
    // The iPad Pro shows 120 frames per second. The simulation stays at 60 steps, and the frames between them move smoothly.
    link.preferredFrameRateRange = CAFrameRateRangeMake(60, 120, 120);
    [link addToRunLoop:NSRunLoop.mainRunLoop forMode:NSRunLoopCommonModes];
  }

  CGSize pixelSize() const {
    i32 width = 0;
    i32 height = 0;
    if (foreground && !SDL_GetWindowSizeInPixels(window, &width, &height)) throw sdlError("Could not read the drawable size");
    return CGSizeMake(width, height);
  }

  // A mouse or a trackpad aims like on the Mac.
  void readMouse(PlayerInput& input) const {
    if (SDL_GetMouseFocus() != window) return;
    i32 width = 0;
    i32 height = 0;
    if (!SDL_GetWindowSize(window, &width, &height) || width <= 0 || height <= 0) return;
    f32 x = 0;
    f32 y = 0;
    const auto buttons = SDL_GetMouseState(&x, &y);
    input.attackHeld = (buttons & SDL_BUTTON_LMASK) != 0;
    input.secondaryHeld = (buttons & SDL_BUTTON_RMASK) != 0;
    const auto cursor = glm::clamp(glm::dvec2(x, y) / glm::dvec2(width, height), 0.0, 1.0);
    input.look = glm::vec2(cursor - 0.5) * input.view;
  }

  SDL_Window* window = nullptr;
  SDL_MetalView view = nullptr;
  TouchControls touch;
  // What the game showed in the last frame.
  TouchFacts facts;
  std::shared_ptr<bool> refreshed = std::make_shared<bool>(false);
  CADisplayLink* link = nil;
  bool foreground = true;
};

GameWindow::GameWindow() : state_(std::make_unique<State>()) {}

GameWindow::~GameWindow() = default;

// The game always fills the screen of the iPad.
void GameWindow::open(PixelRect, const WindowPlace&) { state_->open(); }

WindowPlace GameWindow::place() const { return {.fullScreen = true}; }

CAMetalLayer* GameWindow::layer() const {
  auto* layer = (__bridge CAMetalLayer*)SDL_Metal_GetLayer(state_->view);
  if (!layer) throw sdlError("Could not get the SDL Metal layer");
  return layer;
}

CGSize GameWindow::pixelSize() const { return state_->pixelSize(); }
SDL_Window* GameWindow::handle() const { return state_->window; }

PlayerInput GameWindow::playerInput(PixelRect view, const Settings& settings) const {
  PlayerInput input;
  const auto pixels = pixelSize();
  if (pixels.width <= 0 || pixels.height <= 0) return input;
  // The walk view fills the window.
  input.view = fitView(sizeOf(pixels), view, ViewMode::Fill).view;
  if (SDL_GetKeyboardFocus() == state_->window) readHeldKeys(input, settings);
  auto& touch = state_->touch;
  touch.resize(input.view);
  if (touch.active()) touch.apply(input, state_->facts);
  else state_->readMouse(input);
  return input;
}

bool GameWindow::takeEvent(const SDL_Event& event, GameLoop& loop) {
  // A game that goes into the background stops in the pause menu, as when the player presses Escape.
  if (event.type == SDL_EVENT_WILL_ENTER_BACKGROUND && loop.mode() == GameLoop::Mode::Game) {
    loop.press(keyFor(SDL_SCANCODE_ESCAPE));
  }
  if (event.type == SDL_EVENT_KEY_DOWN || event.type == SDL_EVENT_MOUSE_MOTION || event.type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
    state_->touch.deactivate();
  }
  using Phase = TouchControls::Phase;
  std::optional<Phase> phase;
  switch (event.type) {
    case SDL_EVENT_FINGER_DOWN: phase = Phase::Down; break;
    case SDL_EVENT_FINGER_MOTION: phase = Phase::Move; break;
    case SDL_EVENT_FINGER_UP: phase = Phase::Up; break;
    case SDL_EVENT_FINGER_CANCELED: phase = Phase::Cancel; break;
    default: return false;
  }
  // SDL gives the place of a finger as a share of the window, and the view fills the window.
  auto& touch = state_->touch;
  const auto share = glm::clamp(glm::vec2(event.tfinger.x, event.tfinger.y), 0.0F, 1.0F);
  touch.touch(event.tfinger.fingerID, *phase, share * touch.view(), state_->facts, loop);
  return true;
}

void GameWindow::update(const GameLoop& loop) {
  state_->facts = touchFacts(loop);
  state_->touch.follow(state_->facts);
}

std::vector<SpriteDraw> GameWindow::controls() const {
  std::vector<SpriteDraw> draws;
  state_->touch.append(draws, state_->facts);
  return draws;
}

bool GameWindow::takeRefresh() { return std::exchange(*state_->refreshed, false); }

void GameWindow::wait(f64 seconds) const {
  if (!*state_->refreshed) CFRunLoopRunInMode(kCFRunLoopDefaultMode, seconds, true);
}

}
