#include "MacApp.hpp"
#include "DisplayLink.hpp"
#include "Inspector.hpp"
#include "OldProfile.hpp"
#include "audio/AudioEngine.hpp"
#include "audio/MusicPlayer.hpp"
#include "audio/SoundPlayer.hpp"
#include "errors/RuntimeError.hpp"
#include "render/DizzinessRenderer.hpp"
#include "render/FramesInFlight.hpp"
#include "render/PauseRenderer.hpp"
#include "render/Pipeline.hpp"
#include "render/Profile.hpp"
#include "render/RoomRenderer.hpp"
#include "render/ScanlineRenderer.hpp"
#include "render/SceneRenderer.hpp"
#include "render/StaticScene.hpp"
#include "render/TextureAtlas.hpp"
#include "render/TrailRenderer.hpp"
#include "scene/GameLoop.hpp"
#include "scene/GmxScene.hpp"
#include "scene/Texts.hpp"
#include "scene/ViewFit.hpp"
#include "storage/Storage.hpp"
#import <AppKit/AppKit.h>
#import <Metal/Metal.h>
#import <QuartzCore/CAMetalLayer.h>
#include <SDL3/SDL.h>
#include <SDL3/SDL_metal.h>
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

class Window {
public:
  Window() {
    SDL_SetAppMetadata("OpenHotline", "0.1.0", "org.openhotline.app");
    if (!SDL_Init(SDL_INIT_VIDEO)) throw sdlError("Could not start SDL video");
    // SDL has to create the application object first, because it needs a class of its own.
    showSquareIcon();
  }

  ~Window() {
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

  PlayerInput playerInput(PixelRect view, CGSize pixels, const Settings& settings) const {
    PlayerInput input;
    if (SDL_GetKeyboardFocus() != window_) return input;
    const auto keys = SDL_GetKeyboardState(nullptr);
    const auto held = [&](Control control) { return keys[settings.key(control).code]; };
    // The arrow keys always walk, unless the player gave one of them another task.
    const auto walks = [&](Control control, i32 arrow) {
      return held(control) || (keys[arrow] && !std::ranges::contains(settings.keys, arrow, &Key::code));
    };
    const bool left = walks(Control::Left, SDL_SCANCODE_LEFT);
    const bool right = walks(Control::Right, SDL_SCANCODE_RIGHT);
    const bool up = walks(Control::Up, SDL_SCANCODE_UP);
    const bool down = walks(Control::Down, SDL_SCANCODE_DOWN);
    input.movement = {static_cast<f32>(right - left), static_cast<f32>(down - up)};
    input.lookFurther = held(Control::Look) || (isShift(settings.key(Control::Look).code) && (keys[SDL_SCANCODE_LSHIFT] || keys[SDL_SCANCODE_RSHIFT]));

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

  void setTitle(const std::string& title) const { SDL_SetWindowTitle(window_, title.c_str()); }
  SDL_Window* handle() const { return window_; }
  NSView* view() const { return (__bridge NSView*)view_; }

private:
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
  // Empty while the mouse can go everywhere.
  SDL_Rect mouseArea_{};
  WindowPlace windowed_;
};

id<MTLLibrary> bundledShaders(id<MTLDevice> device) {
  auto* url = [NSBundle.mainBundle URLForResource:@"OpenHotline" withExtension:@"metallib"];
  if (!url) throw RuntimeError("The app bundle is missing OpenHotline.metallib");
  NSError* error = nil;
  id<MTLLibrary> library = [device newLibraryWithURL:url error:&error];
  if (!library) throw RuntimeError(error.localizedDescription.UTF8String);
  return library;
}

class MetalView {
public:
  // The root is the directory above the rooms.
  explicit MetalView(const std::filesystem::path& root, CAMetalLayer* layer = nil, const ScanlineArt* scanlineArt = nullptr,
                     const PauseArt* pauseArt = nullptr, bool compressFrames = false)
      : layer_(layer), device_(MTLCreateSystemDefaultDevice()), pauseArt_(pauseArt) {
    if (!device_ || ![device_ supportsFamily:MTLGPUFamilyMetal4]) {
      throw RuntimeError("The current GPU does not support Metal 4");
    }

    queue_ = [device_ newMTL4CommandQueue];
    if (!queue_) throw RuntimeError("Could not create the Metal 4 command queue");
    atlas_ = std::make_unique<TextureAtlas>(device_, queue_, root);

    id<MTLLibrary> library = bundledShaders(device_);
    NSError* error = nil;
    id<MTL4Compiler> compiler = [device_ newCompilerWithDescriptor:[MTL4CompilerDescriptor new] error:&error];
    if (!compiler) throw RuntimeError(error.localizedDescription.UTF8String);

    spritePipeline_ = makePipeline(compiler, library, @"staticSpriteVertex",
        @"staticSpriteFragment", BlendMode::PremultipliedAlpha);
    shadowPipeline_ = makePipeline(compiler, library, @"staticSpriteVertex",
        @"staticShadowFragment", BlendMode::Subtract);
    straightPipeline_ = makePipeline(compiler, library, @"trailVertex", @"trailFragment", BlendMode::StraightAlpha);
    additivePipeline_ = makePipeline(compiler, library, @"trailVertex", @"trailFragment", BlendMode::StraightAdditive);
    darknessPipeline_ = makePipeline(compiler, library, @"darknessVertex", @"darknessFragment", BlendMode::Subtract);
    dizzinessPipeline_ = makePipeline(compiler, library, @"dizzinessVertex", @"dizzinessFragment", BlendMode::Replace);

    if (!layer_) return;
    layer_.device = device_;
    layer_.pixelFormat = scenePixelFormat;
    CGColorSpaceRef colorSpace = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    layer_.colorspace = colorSpace;
    CGColorSpaceRelease(colorSpace);
    layer_.maximumDrawableCount = maxFramesInFlight;
    // Core Animation compresses the pictures of a layer that nothing but rendering uses. In full screen the display
    // reads them without the window server, and on macOS 27.2 it fails to unpack some of them when the Dock or another
    // app comes over the game: the kernel logs "IOMFB: Decomp fail", and purple stripes flash. No capture shows them.
    // docs/macos-workarounds.md tells how to find out whether a newer macOS still needs this.
    layer_.framebufferOnly = compressFrames;
    for (auto& allocator : allocators_) {
      allocator = [device_ newCommandAllocator];
      if (!allocator) throw RuntimeError("Could not allocate a Metal 4 command allocator");
    }
    commands_ = [device_ newCommandBuffer];
    finished_ = [device_ newSharedEvent];
    if (!commands_ || !finished_) {
      throw RuntimeError("Could not allocate Metal 4 submission resources");
    }
    [queue_ addResidencySet:layer_.residencySet];
    presentPipeline_ = makePipeline(compiler, library, @"presentVertex", @"presentFragment", BlendMode::Replace);
    if (pauseArt_) {
      pausePipeline_ = makePipeline(compiler, library, @"pauseVertex", @"pauseFragment", BlendMode::Replace);
      menuRenderer_ = std::make_unique<SceneRenderer>(*atlas_, spritePipeline_, shadowPipeline_);
    }
    if (scanlineArt) {
      const auto pipeline = makePipeline(compiler, library, @"scanlineVertex", @"scanlineFragment",
                                         BlendMode::Subtract);
      scanlines_ = std::make_unique<ScanlineRenderer>(*scanlineArt, *atlas_, pipeline);
    }
  }

  void showStatic(const GmxScene& scene) {
    waitForFrame(submitted_);
    walker_.reset();
    if (residency_) [queue_ removeResidencySet:residency_];
    view_ = scene.camera;
    scene_ = renderStaticScene(scene, *atlas_, spritePipeline_, shadowPipeline_);
    auto* arguments = [MTL4ArgumentTableDescriptor new];
    arguments.maxTextureBindCount = 1;
    NSError* error = nil;
    presentArguments_ = [device_ newArgumentTableWithDescriptor:arguments error:&error];
    residency_ = [device_ newResidencySetWithDescriptor:[MTLResidencySetDescriptor new] error:&error];
    if (!presentArguments_ || !residency_) throw RuntimeError("Could not bind the GMX frame");
    [presentArguments_ setTexture:scene_.gpuResourceID atIndex:0];
    [residency_ addAllocation:scene_];
    [residency_ commit];
    [queue_ addResidencySet:residency_];
  }

  void showRoom(const Room& room) {
    waitForFrame(submitted_);
    sceneRenderer_.reset();
    if (residency_) {
      [queue_ removeResidencySet:residency_];
      residency_ = nil;
      presentArguments_ = nil;
      scene_ = nil;
    }
    walker_ = std::make_unique<RoomRenderer>(room, *atlas_, spritePipeline_, shadowPipeline_, darknessPipeline_, dizzinessPipeline_);
    view_ = room.view;
  }

  // For the frames with a full-screen scene.
  void showScenes() {
    waitForFrame(submitted_);
    walker_.reset();
    trailRenderer_.reset();
    sceneRenderer_ = std::make_unique<SceneRenderer>(*atlas_, spritePipeline_, shadowPipeline_);
    view_ = {0, 0, 480, 270};
  }

  Inspector& enableInspector(SDL_Window* window) {
    inspector_ = std::make_unique<Inspector>(window, device_, queue_);
    return *inspector_;
  }

  ~MetalView() {
    if (submitted_) [finished_ waitUntilSignaledValue:submitted_ timeoutMS:2000];
    inspector_.reset();
  }

  bool draw(CGSize size, const Frame& content = {}) {
    const auto& [walk, room, scene, fade, leaving, step, cursor, pause] = content;
    if (size.width <= 0 || size.height <= 0) return false;
    if (!CGSizeEqualToSize(layer_.drawableSize, size)) layer_.drawableSize = size;
    id<CAMetalDrawable> drawable = [layer_ nextDrawable];
    if (!drawable) return false;

    if (!presented()) {
      const auto flag = presented_;
      [drawable addPresentedHandler:^(id<MTLDrawable> shown) {
        if (shown.presentedTime > 0) flag->store(true);
      }];
    }

    // Reuse the slot of the frame that was submitted maxFramesInFlight frames ago.
    const auto frame = submitted_ + 1;
    const auto slot = static_cast<usize>(frame % maxFramesInFlight);
    if (frame > maxFramesInFlight) waitForFrame(frame - maxFramesInFlight);
    id<MTL4CommandAllocator> allocator = allocators_[slot];
    [allocator reset];
    [commands_ beginCommandBufferWithAllocator:allocator];
    const glm::uvec2 pixels(drawable.texture.width, drawable.texture.height);
    const auto fit = fitView(glm::dvec2(pixels), view_, scene || walk ? ViewMode::Fill : ViewMode::Contain);
    const auto picture = scene ? std::optional(scene(fit.view)) : std::nullopt;
    const MTLViewport viewport{fit.origin.x, fit.origin.y, fit.size.x, fit.size.y, 0, 1};
    const FrameTime time{slot, step};
    // The picture of a dizzy player needs a pass of its own before the others.
    const auto prepare = [&] {
      if (!walk) return;
      walker_->prepare(commands_, glm::uvec2(fit.size), *walk, leaving, fit.view, cursor, fade, time);
    };
    if (picture && picture->trail) {
      if (!trailRenderer_) trailRenderer_ = std::make_unique<TrailRenderer>(*atlas_, spritePipeline_, straightPipeline_, additivePipeline_);
      trailRenderer_->advance(commands_, *picture->trail, slot);
    }

    if (!pause) {
      if (pauseRenderer_) {
        waitForFrame(submitted_);
        pauseRenderer_.reset();
      }
    } else if (!pauseRenderer_ || !pauseRenderer_->holds(pixels)) {
      // The game stands still, so one picture lasts until the window changes.
      waitForFrame(submitted_);
      if (!pauseRenderer_) pauseRenderer_ = std::make_unique<PauseRenderer>(device_, queue_, pausePipeline_);
      prepare();
      id<MTL4RenderCommandEncoder> encoder = [commands_ renderCommandEncoderWithDescriptor:
          renderPass(pauseRenderer_->createPicture(pixels))];
      if (!encoder) throw RuntimeError("Could not encode the pause picture");
      [encoder setViewport:viewport];
      encodeContent(encoder, content, picture, fit, time);
      [encoder endEncoding];
    }

    if (!pause) prepare();
    auto* pass = renderPass(drawable.texture);
    id<MTL4RenderCommandEncoder> encoder = [commands_ renderCommandEncoderWithDescriptor:pass];
    if (!encoder) throw RuntimeError("Could not encode the Metal 4 render pass");
    if (pause) {
      const auto menu = fitView(glm::dvec2(pixels), view_, ViewMode::Fill);
      [encoder setViewport:{0, 0, static_cast<f64>(pixels.x), static_cast<f64>(pixels.y), 0, 1}];
      pauseRenderer_->encode(encoder, pause->picture(), 1.0F / menu.view, slot);
      menuRenderer_->encode(encoder, pause->scene(*pauseArt_, menu.view), time);
    } else {
      [encoder setViewport:viewport];
      encodeContent(encoder, content, picture, fit, time);
    }
    [encoder setViewport:viewport];
    if (scanlines_) scanlines_->encode(encoder, fit.view / glm::vec2(view_.width, view_.height), time);
    if (inspector_ && room) inspector_->render(pass, commands_, encoder, viewport, fit.view, *room, walk ? &*walk : nullptr, slot);
    [encoder endEncoding];
    [commands_ endCommandBuffer];

    [queue_ waitForDrawable:drawable];
    id<MTL4CommandBuffer> list[] = {commands_};
    [queue_ commit:list count:1];
    [queue_ signalDrawable:drawable];
    [drawable present];
    submitted_ = frame;
    [queue_ signalEvent:finished_ value:submitted_];
    return true;
  }

  bool presented() const { return presented_->load(); }

  void capture(const GmxScene& scene, const std::filesystem::path& output) const {
    writeScenePNG(renderStaticScene(scene, *atlas_, spritePipeline_, shadowPipeline_), output);
    Logger::info("Captured the {}x{} GMX frame on {}", scene.camera.width, scene.camera.height, device_.name.UTF8String);
  }

private:
  static MTL4RenderPassDescriptor* renderPass(id<MTLTexture> target) {
    auto* pass = [MTL4RenderPassDescriptor new];
    auto* color = pass.colorAttachments[0];
    color.texture = target;
    color.loadAction = MTLLoadActionClear;
    color.storeAction = MTLStoreActionStore;
    color.clearColor = MTLClearColorMake(0, 0, 0, 1);
    return pass;
  }

  void encodeContent(id<MTL4RenderCommandEncoder> encoder, const Frame& content, const std::optional<GmxScene>& picture, const ViewFit& fit, FrameTime time) {
    if (picture) {
      sceneRenderer_->encode(encoder, *picture, time, trailRenderer_.get());
    } else if (content.walk) {
      walker_->encode(encoder, *content.walk, content.leaving, fit.view, content.cursor, content.fade, time);
    } else {
      [encoder setRenderPipelineState:presentPipeline_];
      [encoder setArgumentTable:presentArguments_ atStages:MTLRenderStageFragment];
      [encoder drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
    }
  }

  void waitForFrame(u64 frame) const {
    if (frame && ![finished_ waitUntilSignaledValue:frame timeoutMS:2000]) {
      throw RuntimeError("Metal 4 did not finish frame {}", frame);
    }
  }

  CAMetalLayer* layer_;
  id<MTLDevice> device_;
  id<MTL4CommandQueue> queue_;
  std::array<id<MTL4CommandAllocator>, maxFramesInFlight> allocators_;
  id<MTL4CommandBuffer> commands_;
  id<MTLSharedEvent> finished_;
  id<MTLTexture> scene_;
  id<MTLRenderPipelineState> spritePipeline_;
  id<MTLRenderPipelineState> shadowPipeline_;
  id<MTLRenderPipelineState> straightPipeline_;
  id<MTLRenderPipelineState> additivePipeline_;
  id<MTLRenderPipelineState> darknessPipeline_;
  id<MTLRenderPipelineState> dizzinessPipeline_;
  id<MTLRenderPipelineState> presentPipeline_;
  id<MTL4ArgumentTable> presentArguments_;
  id<MTLResidencySet> residency_;
  // Outlives the renderers below.
  std::unique_ptr<TextureAtlas> atlas_;
  std::unique_ptr<RoomRenderer> walker_;
  std::unique_ptr<SceneRenderer> sceneRenderer_;
  // Exists during the credits.
  std::unique_ptr<TrailRenderer> trailRenderer_;
  std::unique_ptr<ScanlineRenderer> scanlines_;
  const PauseArt* pauseArt_;
  id<MTLRenderPipelineState> pausePipeline_;
  // Exists while the game is paused.
  std::unique_ptr<PauseRenderer> pauseRenderer_;
  std::unique_ptr<SceneRenderer> menuRenderer_;
  std::unique_ptr<Inspector> inspector_;
  PixelRect view_{};
  u64 submitted_ = 0;
  std::shared_ptr<std::atomic_bool> presented_ = std::make_shared<std::atomic_bool>(false);
};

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

// The language of the player, or the first one in the settings of the system that the game has.
std::string_view chosenLanguage(const Settings& settings) {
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
  if (!options.language.empty()) settings.language = options.language;
  loadTexts(rooms.parent_path(), chosenLanguage(settings));
  return settings;
}

// Gives the game a window, the GPU and the speakers. The game itself is in GameLoop.
class MacGame final : GameHost {
public:
  MacGame(const std::filesystem::path& rooms, std::optional<RoomId> start, const GameOptions& options)
      : rooms_(rooms), progress_(storage_.loadProgress()), loop_(*this, rooms, start, progress_, startSettings(storage_, rooms, options), std::random_device{}()),
        scanlineArt_(loadGmxScanlines(rooms)), pauseArt_(loadPauseArt(rooms)),
        renderer_(rooms.parent_path(), openWindow(options.fullScreen), &scanlineArt_, &pauseArt_, options.compressFrames),
        inspector_(renderer_.enableInspector(window_.handle())), display_(window_.view()), music_(audio_, findGmxMusic(rooms)),
        sounds_(audio_, loadGmxSounds(rooms)) {
    if (!options.noSound) audio_.start();
    loop_.begin();
  }
  MacGame(const MacGame&) = delete;
  MacGame& operator=(const MacGame&) = delete;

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
        updateWindow();
        const bool redraws = loop_.takeRedraw() || exposed_;
        if (display_.takeRefresh() || redraws) renderer_.draw(window_.pixelSize(), loop_.frame());
        exposed_ = false;
        // The simulation and the music go on without refreshes.
        display_.wait(loop_.untilNextStep());
      }
    }
  }

  u64 now() const override { return SDL_GetTicksNS(); }
  bool focused() const override { return SDL_GetKeyboardFocus() == window_.handle(); }
  PlayerInput heldInput(PixelRect view, const Settings& settings) const override { return window_.playerInput(view, window_.pixelSize(), settings); }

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

  void updateWindow() {
    if (auto title = loop_.title(); title != title_) {
      title_ = std::move(title);
      window_.setTitle(title_);
    }
    window_.follow();
    window_.showCursor(loop_.showsSystemCursor());
    window_.confineMouse(loop_.confinesMouse());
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
  Window window_;
  MetalView renderer_;
  Inspector& inspector_;
  DisplayLink display_;
  AudioEngine audio_;
  // Comes before the sounds, because the engine starts the players in this order and the many voices take longer.
  MusicPlayer music_;
  SoundPlayer sounds_;
  std::string title_;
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
    id<MTLDevice> device = MTLCreateSystemDefaultDevice();
    if (!device) throw RuntimeError("There is no GPU to profile");
    profileRooms(rooms, room ? std::span(&*room, 1) : std::span<const RoomId>(storyRooms), bundledShaders(device));
    return 0;
  }
}

i32 runMacApp(const GmxScene& scene, const std::filesystem::path& rooms, const std::filesystem::path& capture) {
  @autoreleasepool {
    if (!capture.empty()) {
      MetalView(rooms.parent_path()).capture(scene, std::filesystem::absolute(capture));
      return 0;
    }

    Window window;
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
    MacGame(rooms, start, options).run();
    return 0;
  }
}

}
