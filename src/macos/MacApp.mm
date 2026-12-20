#include "MacApp.hpp"
#include "DisplayLink.hpp"
#include "WalkInspector.hpp"

#include "audio/MusicPlayer.hpp"
#include "audio/SoundPlayer.hpp"
#include "errors/RuntimeError.hpp"
#include "render/Profile.hpp"
#include "render/StaticRenderer.hpp"
#include "render/TextureAtlas.hpp"
#include "scene/FrontEnd.hpp"
#include "scene/GmxScene.hpp"
#include "scene/PauseMenu.hpp"
#include "scene/Texts.hpp"
#include "scene/ViewFit.hpp"
#include "scene/WalkRun.hpp"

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
#include <functional>
#include <limits>
#include <memory>
#include <random>
#include <string>

namespace oh {
namespace {

RuntimeError sdlError(const char* operation) {
  return RuntimeError("{}: {}", operation, SDL_GetError());
}

glm::dvec2 sizeOf(CGSize size) {
  return {size.width, size.height};
}

bool isShift(i32 code) { return code == SDL_SCANCODE_LSHIFT || code == SDL_SCANCODE_RSHIFT; }

class Window {
public:
  Window() {
    SDL_SetAppMetadata("OpenHotline", "0.1.0", "org.openhotline.app");
    if (!SDL_Init(SDL_INIT_VIDEO)) throw sdlError("Could not start SDL video");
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

  void open(PixelRect camera) {
    constexpr auto flags = SDL_WINDOW_METAL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
    i32 scale = 3;
    SDL_Rect usable{};
    if (SDL_GetDisplayUsableBounds(SDL_GetPrimaryDisplay(), &usable)) {
      scale = std::max(1, std::min({scale, usable.w / camera.width, (usable.h - 32) / camera.height}));
    }
    window_ = SDL_CreateWindow("OpenHotline", camera.width * scale, camera.height * scale, flags);
    if (!window_) throw sdlError("Could not create a window");
    view_ = SDL_Metal_CreateView(window_);
    if (!view_) throw sdlError("Could not create an SDL Metal view");
    SDL_RaiseWindow(window_);
  }

  void fillScreen() const {
    if (!SDL_SetWindowFullscreen(window_, true)) throw sdlError("Could not fill the screen");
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

  WalkInput walkInput(PixelRect view, CGSize pixels, const Settings& settings) const {
    WalkInput input;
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
};

id<MTLLibrary> bundledShaders(id<MTLDevice> device) {
  auto* url = [NSBundle.mainBundle URLForResource:@"OpenHotline" withExtension:@"metallib"];
  if (!url) throw RuntimeError("The app bundle is missing OpenHotline.metallib");
  NSError* error = nil;
  id<MTLLibrary> library = [device newLibraryWithURL:url error:&error];
  if (!library) throw RuntimeError(error.localizedDescription.UTF8String);
  return library;
}

// What to draw in one frame. Without a session or a scene, the view shows the static scene.
struct Frame {
  const WalkSession* walk = nullptr;
  const WalkRoom* room = nullptr;
  // Builds a full-screen scene, such as the title or the results, for the visible width.
  std::function<GmxScene(f32)> scene;
  f32 fade = 0;
  bool leaving = false;
  u64 step = 0;
  std::optional<glm::vec2> cursor;
  // With a menu, everything above is the frozen picture behind it.
  const PauseMenu* pause = nullptr;
};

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

  void showWalkRoom(const WalkRoom& room) {
    waitForFrame(submitted_);
    sceneRenderer_.reset();
    if (residency_) {
      [queue_ removeResidencySet:residency_];
      residency_ = nil;
      presentArguments_ = nil;
      scene_ = nil;
    }
    walker_ = std::make_unique<WalkRenderer>(room, *atlas_, spritePipeline_, shadowPipeline_, darknessPipeline_, dizzinessPipeline_);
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

  WalkInspector& enableInspector(SDL_Window* window) {
    inspector_ = std::make_unique<WalkInspector>(window, device_, queue_);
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
    const auto fit = fitView(glm::dvec2(pixels), view_,
                             scene ? ViewMode::ExtendWidth : walk ? ViewMode::Fill : ViewMode::Contain);
    const MTLViewport viewport{fit.origin.x, fit.origin.y, fit.size.x, fit.size.y, 0, 1};
    const FrameTime time{slot, step};
    // The picture of a dizzy player needs a pass of its own before the others.
    const auto prepare = [&] {
      if (!walk) return;
      walker_->prepare(commands_, glm::uvec2(fit.size), *walk, leaving, fit.view, cursor, fade, time);
    };
    const auto picture = scene ? std::optional(scene(fit.view.x)) : std::nullopt;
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
    if (inspector_ && room) inspector_->render(pass, commands_, encoder, viewport, fit.view, *room, walk, slot);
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
    tlr::Logger::info("Captured the {}x{} GMX frame on {}", scene.camera.width, scene.camera.height, device_.name.UTF8String);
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
  std::unique_ptr<WalkRenderer> walker_;
  std::unique_ptr<SceneRenderer> sceneRenderer_;
  // Exists during the credits.
  std::unique_ptr<TrailRenderer> trailRenderer_;
  std::unique_ptr<ScanlineRenderer> scanlines_;
  const PauseArt* pauseArt_;
  id<MTLRenderPipelineState> pausePipeline_;
  // Exists while the game is paused.
  std::unique_ptr<PauseRenderer> pauseRenderer_;
  std::unique_ptr<SceneRenderer> menuRenderer_;
  std::unique_ptr<WalkInspector> inspector_;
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

// Scancode names stay the same in every language of the keyboard.
Key keyFor(SDL_Scancode code) {
  return {code, isShift(code) ? "Shift" : SDL_GetScancodeName(code)};
}

NSString* const settingsKey = @"Settings.v1";

Settings loadSettings() {
  Settings settings;
  const auto* saved = [NSUserDefaults.standardUserDefaults dictionaryForKey:settingsKey];
  if (!saved) return settings;
  settings.music = std::clamp([saved[@"music"] intValue], 0, 100);
  settings.sound = std::clamp([saved[@"sound"] intValue], 0, 100);
  settings.backgroundSound = [saved[@"backgroundSound"] boolValue] != NO;
  settings.skipBossTalk = [saved[@"skipBossTalk"] boolValue] != NO;
  if (NSString* const code = saved[@"language"]) settings.language = code.UTF8String;
  const NSArray<NSNumber*>* codes = saved[@"keys"];
  if (codes.count != controlCount) return settings;
  Settings changed = settings;
  for (usize index = 0; index < controlCount; ++index) changed.keys[index] = keyFor(static_cast<SDL_Scancode>(codes[index].intValue));
  // Ignore damaged keys, which could leave a control without one.
  for (usize index = 0; index < controlCount; ++index) {
    if (!Settings::bindable(changed.keys[index]) || std::ranges::count(changed.keys, changed.keys[index].code, &Key::code) != 1) return settings;
  }
  return changed;
}

void saveSettings(const Settings& settings) {
  auto* codes = [NSMutableArray<NSNumber*> array];
  for (const auto& key : settings.keys) [codes addObject:@(key.code)];
  [NSUserDefaults.standardUserDefaults setObject:@{@"music": @(settings.music), @"sound": @(settings.sound), @"backgroundSound": @(settings.backgroundSound),
                                                  @"skipBossTalk": @(settings.skipBossTalk),
                                                  @"keys": codes, @"language": @(settings.language.c_str())}
                                          forKey:settingsKey];
}

// The language of the player, or the first one in the settings of the system that the game has.
std::string_view chosenLanguage(const Settings& settings) {
  if (std::ranges::contains(languages(), settings.language)) return settings.language;
  std::vector<std::string> preferred;
  for (NSString* name in NSLocale.preferredLanguages) preferred.emplace_back(name.UTF8String);
  return supportedLanguage(preferred);
}

NSString* const progressKey = @"MetroProgress.v1";

GameProgress loadProgress() {
  const auto* saved = [NSUserDefaults.standardUserDefaults dictionaryForKey:progressKey];
  GameProgress progress{.totalScore = std::clamp<i64>([saved[@"totalScore"] longLongValue], 0, std::numeric_limits<i64>::max() / 2),
                        .weapons = std::clamp([saved[@"weapons"] intValue], 0, weaponLimit),
                        .mask = std::clamp([saved[@"mask"] intValue], 0, maskCount - 1),
                        .letters = FoundLetters([saved[@"letters"] unsignedLongLongValue]),
                        .puzzleSolved = [saved[@"puzzleSolved"] boolValue] != NO};
  const auto read = [](const NSDictionary* record, NSString* cleared) {
    return ChapterRecord{std::max(0, [record[@"highScore"] intValue]), std::clamp([record[@"bestGrade"] intValue], 0, 15),
                         [record[cleared] boolValue] != NO};
  };
  // The first profiles knew only The Metro and the mask of Rasmus.
  const NSArray<NSDictionary*>* chapters = saved[@"chapters"];
  progress.chapters[0] = read(saved, @"metroCleared");
  for (usize index = 0; index < std::min<usize>(chapters.count, playableChapters); ++index) {
    progress.chapters[index] = read(chapters[index], @"cleared");
  }
  progress.masks |= UnlockedMasks([saved[@"masks"] unsignedLongLongValue]);
  if ([saved[@"rasmus"] boolValue]) progress.masks.set(rasmusMask);
  return progress;
}

void saveProgress(const GameProgress& progress) {
  auto* chapters = [NSMutableArray<NSDictionary*> array];
  for (const auto& record : progress.chapters) {
    [chapters addObject:@{@"highScore": @(record.highScore), @"bestGrade": @(record.bestGrade), @"cleared": @(record.cleared)}];
  }
  [NSUserDefaults.standardUserDefaults setObject:@{
    @"totalScore": @(progress.totalScore),
    @"weapons": @(progress.weapons),
    @"chapters": chapters,
    @"masks": @(progress.masks.to_ullong()),
    @"mask": @(progress.mask),
    @"letters": @(progress.letters.to_ullong()),
    @"puzzleSolved": @(progress.puzzleSolved)
  } forKey:progressKey];
}

// The settings of the player with the choices of the command line. Everything after this needs the texts.
Settings startSettings(const std::filesystem::path& rooms, const WalkAppOptions& options) {
  auto settings = loadSettings();
  if (options.skipBossTalk) {
    settings.skipBossTalk = *options.skipBossTalk;
    saveSettings(settings);
  }
  if (!options.language.empty()) settings.language = options.language;
  loadTexts(rooms.parent_path(), chosenLanguage(settings));
  return settings;
}

// The game in its window: the main menu, the pause menu and the rooms. Every frame reads the events, makes the steps that
// are due, and then shows and plays the result.
class MainLoop {
public:
  MainLoop(const std::filesystem::path& rooms, std::optional<RoomId> start, const WalkAppOptions& options);
  MainLoop(const MainLoop&) = delete;
  MainLoop& operator=(const MainLoop&) = delete;

  // Returns when the player quits.
  void run();

private:
  // What the player controls now. A menu and a pause are never open at once.
  enum class Mode { Menu, Pause, Game };
  // What follows a step: the next one if it is due, the rest of the frame, or the end of the program.
  enum class Next { Step, Frame, Quit };

  // The menu and the moment that it froze.
  struct Pause {
    PauseMenu menu;
    f32 amount;
    std::optional<glm::vec2> look;
    bool back = false;
  };

  Mode mode() const { return front_ ? Mode::Menu : pause_ ? Mode::Pause : Mode::Game; }
  CAMetalLayer* openWindow(bool fullScreen);
  // Prepares the renderer for what the next frames draw. Call it after everything that may change the room or open
  // or close a scene. Nothing else picks the mode of the renderer.
  void showCurrent();
  void showTitle();

  // Returns false when the window closes.
  bool takeEvents();
  void pressKey(SDL_Scancode code);
  void takeButton(const SDL_Event& event);
  bool confirms() const;
  void goBack();
  void restart(const InspectorRequest& request);
  void keepTime();
  void readInput(CGSize pixels);

  // Makes the steps that are due. Returns false when the player quits.
  bool stepAll();
  Next stepMenu();
  Next stepPause();
  Next stepGame();
  void stepRoom();

  // The elapsed share of the next step.
  f32 motion() const { return static_cast<f32>(elapsed_) / static_cast<f32>(stepTime); }
  f32 soundVolume() const { return static_cast<f32>(settings_.sound) / 100; }
  void playMusic();
  void keepProgress();
  void nameWindow();
  bool showsCrosshair() const { return mode() != Mode::Menu && look_ && !run_.showsScene() && !inspector_.paused(); }
  void updateCursor();
  void drawFrame(CGSize pixels);

  // The simulation always advances in 60 Hz steps of real time. Frames follow the display
  // and show the motion between the last two steps, so neither rate affects the other.
  static constexpr u64 stepTime = 16'666'667;
  static constexpr u64 maxSteps = 6;

  std::filesystem::path rooms_;
  GameProgress storedProgress_;
  Settings settings_;
  ScanlineArt scanlineArt_;
  PauseArt pauseArt_;
  FrontEndArt frontArt_;
  WalkRun run_;
  const WalkRoom& room_;
  const WalkSession& player_;
  Window window_;
  MetalView renderer_;
  WalkInspector& inspector_;
  std::optional<FrontEnd> front_;
  std::optional<Pause> pause_;
  DisplayLink display_;
  AudioDevice speakers_;
  SoundPlayer sounds_;
  MusicPlayer music_;

  u64 steps_ = 0;
  u64 previous_ = 0;
  u64 elapsed_ = 0;
  bool needsFrame_ = true;
  // The player hears the game in this frame.
  bool heard_ = true;
  // Falls to zero while the player uses another app.
  f32 loudness_ = 1;
  std::string windowTitle_;

  // The presses since the last step, and the input of this frame.
  WalkInput pending_;
  WalkInput input_;
  std::optional<glm::vec2> look_;
  bool retry_ = false;
  bool back_ = false;
  bool frontBack_ = false;
  std::optional<Key> frontKey_;
};

MainLoop::MainLoop(const std::filesystem::path& rooms, std::optional<RoomId> start, const WalkAppOptions& options)
    : rooms_(rooms), storedProgress_(loadProgress()), settings_(startSettings(rooms, options)), scanlineArt_(loadGmxScanlines(rooms)),
      pauseArt_(loadPauseArt(rooms)), frontArt_(loadFrontEndArt(rooms)),
      run_(roomPath(rooms, start.value_or(RoomId::StationEntrance)), storedProgress_, std::random_device{}()), room_(run_.room()), player_(run_.player()),
      renderer_(rooms.parent_path(), openWindow(options.fullScreen), &scanlineArt_, &pauseArt_, options.compressFrames),
      inspector_(renderer_.enableInspector(window_.handle())), display_(window_.view()), sounds_(speakers_, loadGmxSounds(rooms)),
      music_(speakers_, findGmxMusic(rooms)) {
  run_.startWithMaskMenu();
  run_.setSettings(settings_);
  if (start) showCurrent();
  else showTitle();
}

CAMetalLayer* MainLoop::openWindow(bool fullScreen) {
  window_.open(room_.view);
  if (fullScreen) window_.fillScreen();
  return window_.layer();
}

void MainLoop::showCurrent() {
  if (mode() == Mode::Menu || run_.showsScene()) renderer_.showScenes();
  else renderer_.showWalkRoom(room_);
}

void MainLoop::showTitle() {
  inspector_.hide();
  front_.emplace(frontArt_, run_.progress(), settings_);
  showCurrent();
}

void MainLoop::run() {
  previous_ = SDL_GetTicksNS();
  for (;;) {
    @autoreleasepool {
      if (!takeEvents()) return;
      if (std::exchange(back_, false)) goBack();
      const auto request = inspector_.takeRequest();
      const bool retry = std::exchange(retry_, false);
      if (request.restarts() || retry) restart(request);
      keepTime();
      const auto pixels = window_.pixelSize();
      readInput(pixels);
      if (!stepAll()) return;
      if (inspector_.paused() && mode() == Mode::Game) {
        if (request.step) stepRoom();
        pending_ = {};
      }
      playMusic();
      keepProgress();
      nameWindow();
      updateCursor();
      if (display_.takeRefresh() || needsFrame_) drawFrame(pixels);
      // The simulation and the music go on without refreshes.
      if (!needsFrame_) display_.wait(static_cast<f64>(stepTime - std::min(elapsed_, stepTime)) / 1e9);
    }
  }
}

bool MainLoop::takeEvents() {
  SDL_Event event{};
  while (SDL_PollEvent(&event)) {
    inspector_.processEvent(event);
    if (!windowEvent(event, needsFrame_)) return false;
    if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat) pressKey(event.key.scancode);
    if (!inspector_.captureMouse()) takeButton(event);
  }
  return true;
}

// Enter and Space confirm in every menu, whatever the player bound.
bool MainLoop::confirms() const {
  return mode() != Mode::Game || run_.results() || run_.credits() || run_.lastRide() || player_.choosingMask() || player_.talking();
}

void MainLoop::pressKey(SDL_Scancode code) {
  const auto is = [&](Control control) { return code == settings_.key(control).code; };
  const bool confirmed = confirms() && (code == SDL_SCANCODE_RETURN || code == SDL_SCANCODE_SPACE);
  if (mode() == Mode::Menu) frontKey_ = keyFor(code);
  if (code == SDL_SCANCODE_ESCAPE) back_ = true;
  if (mode() != Mode::Menu && (code == SDL_SCANCODE_F1 || code == SDL_SCANCODE_TAB)) {
    inspector_.toggle();
    needsFrame_ = true;
  }
  if (is(Control::Restart) && mode() == Mode::Game && (run_.results() || !inspector_.captureKeyboard())) retry_ = true;
  if (is(Control::Execute) && !inspector_.captureKeyboard()) pending_.executePressed = true;
  // A trackpad has no wheel to press.
  if (is(Control::Lock) && !inspector_.captureKeyboard()) pending_.lockPressed = true;
  if (confirmed) pending_.executePressed = true;
}

void MainLoop::takeButton(const SDL_Event& event) {
  if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
    if (event.button.button == SDL_BUTTON_LEFT) pending_.attackPressed = true;
    if (event.button.button == SDL_BUTTON_RIGHT) pending_.secondaryPressed = true;
    if (event.button.button == SDL_BUTTON_MIDDLE) pending_.lockPressed = true;
  }
  if (event.type == SDL_EVENT_MOUSE_BUTTON_UP && event.button.button == SDL_BUTTON_RIGHT) pending_.secondaryReleased = true;
}

// The player has pressed Escape.
void MainLoop::goBack() {
  if (mode() == Mode::Menu) {
    frontBack_ = true;
  } else if (run_.credits() || run_.lastRide()) {
    // Nothing is left to pause.
    run_.leaveCredits();
  } else if (pause_) {
    pause_->back = true;
  } else {
    const bool frozen = inspector_.paused() && !run_.showsScene();
    pause_ = Pause{.menu = PauseMenu(run_.progress().letters, run_.progress().puzzleSolved), .amount = frozen ? 1.0F : motion(), .look = look_};
    // Nothing steps behind the menu, so nothing else ends the noise and the alarm there.
    sounds_.stop(Sound::Noise);
    sounds_.stop(Sound::Alarm);
    pending_ = {};
    needsFrame_ = true;
  }
}

// A trial of the inspector, or another try after a death.
void MainLoop::restart(const InspectorRequest& request) {
  pause_.reset();
  const bool showedScene = run_.showsScene();
  bool reload = false;
  if (request.runTrial) reload = startTrial(run_, *request.runTrial);
  else if (request.combatTrial) run_.setTrial(makeCombatTrial(room_, request.combatTrial->first, request.combatTrial->second));
  else if (request.aiTrial) run_.setTrial(makeAiTrial(room_, *request.aiTrial));
  else if (request.doorTrial) run_.setTrial(makeDoorTrial(room_, request.doorTrial->first, request.doorTrial->second));
  else if (request.reset) run_.resetRoom();
  else run_.retry();
  // A retry in the same room keeps the pictures of its layers.
  if (reload || run_.showsScene() != showedScene) showCurrent();
  pending_ = {};
  elapsed_ = 0;
  previous_ = SDL_GetTicksNS();
  needsFrame_ = true;
}

void MainLoop::keepTime() {
  const auto now = SDL_GetTicksNS();
  elapsed_ += std::min(now - previous_, maxSteps * stepTime);
  heard_ = settings_.backgroundSound || SDL_GetKeyboardFocus() == window_.handle();
  constexpr f32 fadeSeconds = 0.25F;
  const auto faded = static_cast<f32>(now - previous_) / 1e9F / fadeSeconds;
  loudness_ = std::clamp(loudness_ + (heard_ ? faded : -faded), 0.0F, 1.0F);
  if (!heard_) {
    // These recordings are long enough to go on for a while.
    sounds_.stop(Sound::Noise);
    sounds_.stop(Sound::Alarm);
  }
  previous_ = now;
}

void MainLoop::readInput(CGSize pixels) {
  input_ = window_.walkInput(room_.view, pixels, settings_);
  run_.setInvulnerable(inspector_.invulnerable());
  if (inspector_.captureKeyboard()) {
    input_.movement = {0, 0};
    input_.lookFurther = false;
  }
  if (inspector_.captureMouse()) {
    input_.look.reset();
    input_.attackHeld = input_.secondaryHeld = false;
  }
  if (!input_.look) pending_.attackPressed = pending_.secondaryPressed = pending_.secondaryReleased = pending_.lockPressed = false;
  if (inspector_.captureKeyboard() || SDL_GetKeyboardFocus() != window_.handle()) pending_.executePressed = false;
}

bool MainLoop::stepAll() {
  while (elapsed_ >= stepTime) {
    elapsed_ -= stepTime;
    ++steps_;
    auto next = Next::Step;
    switch (mode()) {
      case Mode::Menu: next = stepMenu(); break;
      case Mode::Pause: next = stepPause(); break;
      case Mode::Game: next = stepGame(); break;
    }
    if (next == Next::Quit) return false;
    if (next == Next::Frame) break;
  }
  return true;
}

MainLoop::Next MainLoop::stepMenu() {
  const auto choice = front_->step({.direction = input_.movement,
                                    .confirm = pending_.attackPressed || pending_.executePressed,
                                    .back = std::exchange(frontBack_, false),
                                    .key = std::exchange(frontKey_, std::nullopt)});
  pending_ = {};
  if (heard_) sounds_.play(front_->sounds(), static_cast<f32>(front_->settings().sound) / 100);
  if (front_->settings() != settings_) {
    settings_ = front_->settings();
    loadTexts(rooms_.parent_path(), chosenLanguage(settings_));
    saveSettings(settings_);
    run_.setSettings(settings_);
  }
  if (!choice) return Next::Step;
  if (choice == FrontEndChoice::Quit) return Next::Quit;
  const auto chapter = front_->chapter();
  front_.reset();
  if (choice == FrontEndChoice::Chapter) run_.startChapter(chapter);
  else if (choice == FrontEndChoice::NewGame) run_.startMission(roomPath(rooms_, RoomId::Tutorial));
  else run_.startStory(chapter);
  showCurrent();
  elapsed_ = 0;
  return Next::Frame;
}

MainLoop::Next MainLoop::stepPause() {
  const auto choice = pause_->menu.step({.vertical = input_.movement.y,
                                         .confirm = pending_.attackPressed || pending_.executePressed,
                                         .back = std::exchange(pause_->back, false),
                                         .pointer = input_.look,
                                         .pressed = pending_.attackPressed,
                                         .held = input_.attackHeld});
  pending_ = {};
  if (const auto& puzzle = pause_->menu.puzzle()) {
    if (puzzle->solved() && !run_.progress().puzzleSolved) run_.solvePuzzle();
    static constexpr Sound letter[]{Sound::Typewriter};
    if (heard_ && puzzle->writes()) sounds_.play(letter, soundVolume());
  }
  if (!choice) return Next::Step;
  if (choice == PauseChoice::Quit) {
    pause_.reset();
    showTitle();
    return Next::Frame;
  }
  // The game goes on from the moment between two steps where it stopped.
  elapsed_ = static_cast<u64>(pause_->amount * static_cast<f32>(stepTime));
  pause_.reset();
  if (choice == PauseChoice::Restart) {
    run_.restartMission();
    showCurrent();
    elapsed_ = 0;
  }
  return Next::Frame;
}

MainLoop::Next MainLoop::stepGame() {
  if (!inspector_.paused() || run_.showsScene()) stepRoom();
  if (!run_.finished()) return Next::Step;
  showTitle();
  return Next::Frame;
}

void MainLoop::stepRoom() {
  input_.attackPressed = std::exchange(pending_.attackPressed, false);
  input_.secondaryPressed = std::exchange(pending_.secondaryPressed, false);
  input_.secondaryReleased = std::exchange(pending_.secondaryReleased, false);
  input_.executePressed = std::exchange(pending_.executePressed, false);
  input_.lockPressed = std::exchange(pending_.lockPressed, false);
  const bool reload = run_.step(input_);
  if (heard_) sounds_.play(run_.sounds(), soundVolume());
  if (!run_.noisy()) sounds_.stop(Sound::Noise);
  if (!run_.ringing()) sounds_.stop(Sound::Alarm);
  if (!reload) return;
  showCurrent();
  pending_ = {};
  elapsed_ = 0;
  previous_ = SDL_GetTicksNS();
}

void MainLoop::playMusic() {
  const auto volume = loudness_ * static_cast<f32>(settings_.music) / 100;
  const auto paused = pause_ ? pause_->menu.volume() : 1;
  if (front_) music_.play(Music::HorseSteppin, front_->volume() * volume);
  else music_.play(run_.music(), run_.musicVolume() * paused * volume);
  sounds_.loop(Sound::Siren, front_ ? 0 : run_.sirenVolume() * paused * loudness_ * static_cast<f32>(settings_.sound) / 100);
}

void MainLoop::keepProgress() {
  if (run_.progress() == storedProgress_) return;
  storedProgress_ = run_.progress();
  saveProgress(storedProgress_);
}

void MainLoop::nameWindow() {
  const auto& words = *texts().window;
  auto title = fmt::format("OpenHotline — {}", room_.title());
  if (front_) title = "OpenHotline";
  else if (run_.results()) title = "OpenHotline — " + words.results;
  else if (player_.dead()) title += " — " + withKeys(words.retry, settings_);
  else {
    if (player_.alleyCleared()) title += " — " + words.alley_cleared;
    if (player_.carReady() && player_.car().phase == CarPhase::Parked) title += " — " + words.enter_car;
  }
  if (title == windowTitle_) return;
  windowTitle_ = std::move(title);
  window_.setTitle(windowTitle_);
}

// The game draws its own crosshair, and so does the puzzle. The system cursor returns for menus and outside the view.
void MainLoop::updateCursor() {
  look_ = pause_ ? pause_->look : input_.look;
  const bool crosshair = showsCrosshair();
  const bool puzzle = pause_ && pause_->menu.puzzle();
  window_.showCursor(inspector_.captureMouse() || (pause_ ? !puzzle : !crosshair));
  window_.confineMouse(crosshair && !pause_);
}

void MainLoop::drawFrame(CGSize pixels) {
  const bool frozen = inspector_.paused() && !run_.showsScene();
  const auto amount = pause_ ? pause_->amount : frozen ? 1.0F : motion();
  const auto* const menu = pause_ ? &pause_->menu : nullptr;
  if (front_) {
    renderer_.draw(pixels, {.scene = [&](f32 width) { return front_->scene(motion(), width); }, .step = steps_});
  } else if (run_.showsScene()) {
    renderer_.draw(pixels, {.room = &room_, .scene = [&](f32 width) { return run_.scene(amount, width); }, .step = steps_, .pause = menu});
  } else {
    const auto view = run_.view(amount, frozen ? std::nullopt : look_);
    renderer_.draw(pixels, {.walk = &view, .room = &room_, .fade = run_.roomFade(amount), .leaving = run_.leaving(), .step = steps_,
                            .cursor = showsCrosshair() ? look_ : std::nullopt, .pause = menu});
  }
  needsFrame_ = false;
}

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
    profileRooms(rooms, room ? std::span(&*room, 1) : std::span<const RoomId>(walkRooms), bundledShaders(device));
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
    window.open(scene.camera);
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

i32 runWalkApp(const std::filesystem::path& rooms, std::optional<RoomId> start, const WalkAppOptions& options) {
  @autoreleasepool {
    MainLoop(rooms, start, options).run();
    return 0;
  }
}

}
