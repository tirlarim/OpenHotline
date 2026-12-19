#include "MacApp.hpp"
#include "WalkInspector.hpp"

#include "render/StaticRenderer.hpp"
#include "scene/GmxScene.hpp"
#include "scene/WalkRun.hpp"

#import <AppKit/AppKit.h>
#import <Metal/Metal.h>
#import <QuartzCore/CAMetalLayer.h>

#include <SDL3/SDL.h>
#include <SDL3/SDL_metal.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>

namespace openhotline {
namespace {

std::runtime_error sdlError(const char* operation) {
  return std::runtime_error(std::string(operation) + ": " + SDL_GetError());
}

MTLViewport fittedViewport(CGSize size, PixelRect scene) {
  const auto width = static_cast<double>(size.width);
  const auto height = static_cast<double>(size.height);
  const auto sceneWidth = static_cast<double>(scene.width);
  const auto sceneHeight = static_cast<double>(scene.height);
  const auto fit = std::min(width / sceneWidth, height / sceneHeight);
  const auto scale = fit >= 1 ? std::floor(fit) : fit;
  return {std::floor((width - sceneWidth * scale) / 2), std::floor((height - sceneHeight * scale) / 2),
          sceneWidth * scale, sceneHeight * scale, 0, 1};
}

class Window {
public:
  Window() {
    SDL_SetAppMetadata("OpenHotline", "0.1.0", "org.openhotline.app");
    if (!SDL_Init(SDL_INIT_VIDEO)) throw sdlError("Could not start SDL video");
  }

  ~Window() {
    if (view_) SDL_Metal_DestroyView(view_);
    if (window_) SDL_DestroyWindow(window_);
    SDL_Quit();
  }

  void open(PixelRect camera) {
    constexpr auto flags = SDL_WINDOW_METAL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
    int scale = 3;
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

  CAMetalLayer* layer() const {
    auto* layer = (__bridge CAMetalLayer*)SDL_Metal_GetLayer(view_);
    if (!layer) throw sdlError("Could not get the SDL Metal layer");
    return layer;
  }

  CGSize pixelSize() const {
    int width = 0;
    int height = 0;
    if (!(SDL_GetWindowFlags(window_) & SDL_WINDOW_MINIMIZED)) {
      if (!SDL_GetWindowSizeInPixels(window_, &width, &height)) throw sdlError("Could not read the drawable size");
    }
    return CGSizeMake(width, height);
  }

  WalkInput walkInput(PixelRect view, CGSize pixels) const {
    WalkInput input;
    if (SDL_GetKeyboardFocus() != window_) return input;
    const auto keys = SDL_GetKeyboardState(nullptr);
    const bool left = keys[SDL_SCANCODE_A] || keys[SDL_SCANCODE_LEFT];
    const bool right = keys[SDL_SCANCODE_D] || keys[SDL_SCANCODE_RIGHT];
    const bool up = keys[SDL_SCANCODE_W] || keys[SDL_SCANCODE_UP];
    const bool down = keys[SDL_SCANCODE_S] || keys[SDL_SCANCODE_DOWN];
    input.movement = {static_cast<float>(right - left), static_cast<float>(down - up)};
    input.lookFurther = keys[SDL_SCANCODE_LSHIFT] || keys[SDL_SCANCODE_RSHIFT];

    int width = 0;
    int height = 0;
    if (SDL_GetMouseFocus() != window_ || !SDL_GetWindowSize(window_, &width, &height) ||
        width <= 0 || height <= 0 || pixels.width <= 0 || pixels.height <= 0) return input;
    float x = 0;
    float y = 0;
    const auto buttons = SDL_GetMouseState(&x, &y);
    const auto viewport = fittedViewport(pixels, view);
    const auto u = x * pixels.width / width - viewport.originX;
    const auto v = y * pixels.height / height - viewport.originY;
    if (u >= 0 && u < viewport.width && v >= 0 && v < viewport.height) {
      input.attackHeld = (buttons & SDL_BUTTON_LMASK) != 0;
      input.secondaryHeld = (buttons & SDL_BUTTON_RMASK) != 0;
      input.look = glm::vec2((u / viewport.width - 0.5) * view.width, (v / viewport.height - 0.5) * view.height);
    }
    return input;
  }

  void setTitle(const std::string& title) const { SDL_SetWindowTitle(window_, title.c_str()); }
  SDL_Window* handle() const { return window_; }

private:
  SDL_Window* window_ = nullptr;
  SDL_MetalView view_ = nullptr;
};

class MetalView {
public:
  explicit MetalView(CAMetalLayer* layer = nil, const ScanlineArt* scanlineArt = nullptr)
      : layer_(layer), device_(MTLCreateSystemDefaultDevice()) {
    if (!device_ || ![device_ supportsFamily:MTLGPUFamilyMetal4]) {
      throw std::runtime_error("The current GPU does not support Metal 4");
    }

    queue_ = [device_ newMTL4CommandQueue];
    if (!queue_) throw std::runtime_error("Could not create the Metal 4 command queue");

    auto* libraryURL = [NSBundle.mainBundle URLForResource:@"OpenHotline" withExtension:@"metallib"];
    if (!libraryURL) throw std::runtime_error("The app bundle is missing OpenHotline.metallib");
    NSError* error = nil;
    id<MTLLibrary> library = [device_ newLibraryWithURL:libraryURL error:&error];
    if (!library) throw std::runtime_error(error.localizedDescription.UTF8String);
    id<MTL4Compiler> compiler = [device_ newCompilerWithDescriptor:[MTL4CompilerDescriptor new] error:&error];
    if (!compiler) throw std::runtime_error(error.localizedDescription.UTF8String);

    spritePipeline_ = makePipeline(compiler, library, @"staticSpriteVertex",
        @"staticSpriteFragment", BlendMode::PremultipliedAlpha);
    shadowPipeline_ = makePipeline(compiler, library, @"staticSpriteVertex",
        @"staticShadowFragment", BlendMode::Subtract);

    if (!layer_) return;
    layer_.device = device_;
    layer_.pixelFormat = scenePixelFormat;
    CGColorSpaceRef colorSpace = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    layer_.colorspace = colorSpace;
    CGColorSpaceRelease(colorSpace);
    allocator_ = [device_ newCommandAllocator];
    commands_ = [device_ newCommandBuffer];
    finished_ = [device_ newSharedEvent];
    if (!allocator_ || !commands_ || !finished_) {
      throw std::runtime_error("Could not allocate Metal 4 submission resources");
    }
    [queue_ addResidencySet:layer_.residencySet];
    presentPipeline_ = makePipeline(compiler, library, @"presentVertex", @"presentFragment", BlendMode::Replace);
    if (scanlineArt) {
      const auto pipeline = makePipeline(compiler, library, @"presentVertex", @"scanlineFragment",
                                         BlendMode::SubtractAfterFade);
      scanlines_ = std::make_unique<ScanlineRenderer>(*scanlineArt, device_, queue_, pipeline);
    }
  }

  void showStatic(const GmxScene& scene) {
    waitForFrame();
    walker_.reset();
    if (residency_) [queue_ removeResidencySet:residency_];
    view_ = scene.camera;
    scene_ = renderStaticScene(scene, device_, queue_, spritePipeline_, shadowPipeline_);
    auto* arguments = [MTL4ArgumentTableDescriptor new];
    arguments.maxTextureBindCount = 1;
    NSError* error = nil;
    presentArguments_ = [device_ newArgumentTableWithDescriptor:arguments error:&error];
    residency_ = [device_ newResidencySetWithDescriptor:[MTLResidencySetDescriptor new] error:&error];
    if (!presentArguments_ || !residency_) throw std::runtime_error("Could not bind the GMX frame");
    [presentArguments_ setTexture:scene_.gpuResourceID atIndex:0];
    [residency_ addAllocation:scene_];
    [residency_ commit];
    [queue_ addResidencySet:residency_];
  }

  void showWalkRoom(const WalkRoom& room) {
    waitForFrame();
    resultsRenderer_.reset();
    if (residency_) {
      [queue_ removeResidencySet:residency_];
      residency_ = nil;
      presentArguments_ = nil;
      scene_ = nil;
    }
    walker_ = std::make_unique<WalkRenderer>(room, device_, queue_, spritePipeline_, shadowPipeline_);
    view_ = room.view;
  }

  void showResults(const ResultsScreen& results) {
    waitForFrame();
    walker_.reset();
    resultsRenderer_ = std::make_unique<ResultsRenderer>(device_, queue_, spritePipeline_, shadowPipeline_);
    view_ = results.view();
  }

  WalkInspector& enableInspector(SDL_Window* window) {
    inspector_ = std::make_unique<WalkInspector>(window, device_, queue_);
    return *inspector_;
  }

  ~MetalView() {
    if (submitted_) [finished_ waitUntilSignaledValue:submitted_ timeoutMS:2000];
    inspector_.reset();
  }

  bool draw(CGSize size, const WalkSession* walk = nullptr, const WalkRoom* room = nullptr,
            float fade = 0, bool leaving = false, const ResultsScreen* results = nullptr) {
    if (size.width <= 0 || size.height <= 0) return false;
    if (!CGSizeEqualToSize(layer_.drawableSize, size)) layer_.drawableSize = size;
    id<CAMetalDrawable> drawable = [layer_ nextDrawable];
    if (!drawable) return false;

    if (!presented()) {
      const auto flag = presented_;
      [drawable addPresentedHandler:^(id<MTLDrawable> frame) {
        if (frame.presentedTime > 0) flag->store(true);
      }];
    }

    waitForFrame();
    [allocator_ reset];
    [commands_ beginCommandBufferWithAllocator:allocator_];
    auto* pass = [MTL4RenderPassDescriptor new];
    auto* color = pass.colorAttachments[0];
    color.texture = drawable.texture;
    color.loadAction = MTLLoadActionClear;
    color.storeAction = MTLStoreActionStore;
    color.clearColor = results && results->hasColorFade() ? MTLClearColorMake(0, 0, 0, 1) :
                                                            MTLClearColorMake(0.04, 0.05, 0.07, 1);
    id<MTL4RenderCommandEncoder> encoder = [commands_ renderCommandEncoderWithDescriptor:pass];
    if (!encoder) throw std::runtime_error("Could not encode the Metal 4 render pass");
    const auto viewport = fittedViewport(CGSizeMake(static_cast<double>(drawable.texture.width),
                                                   static_cast<double>(drawable.texture.height)), view_);
    [encoder setViewport:viewport];
    if (results) {
      resultsRenderer_->encode(encoder, results->scene(fade));
    } else if (walk) {
      walker_->encode(encoder, *walk, leaving);
    } else {
      [encoder setRenderPipelineState:presentPipeline_];
      [encoder setArgumentTable:presentArguments_ atStages:MTLRenderStageFragment];
      [encoder drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
    }
    if (scanlines_) scanlines_->encode(encoder, results && results->hasColorFade() ? 0.0F : std::abs(fade));
    if (inspector_ && room) inspector_->render(pass, commands_, encoder, viewport, *room, walk);
    [encoder endEncoding];
    [commands_ endCommandBuffer];

    [queue_ waitForDrawable:drawable];
    id<MTL4CommandBuffer> list[] = {commands_};
    [queue_ commit:list count:1];
    [queue_ signalDrawable:drawable];
    [drawable present];
    [queue_ signalEvent:finished_ value:++submitted_];
    return true;
  }

  bool presented() const { return presented_->load(); }

  void capture(const GmxScene& scene, const std::filesystem::path& output) const {
    writeScenePNG(renderStaticScene(scene, device_, queue_, spritePipeline_, shadowPipeline_), output);
    std::printf("OpenHotline captured the %dx%d GMX frame on %s\n",
                scene.camera.width, scene.camera.height, device_.name.UTF8String);
  }

private:
  void waitForFrame() const {
    if (submitted_ && ![finished_ waitUntilSignaledValue:submitted_ timeoutMS:2000]) {
      throw std::runtime_error("Metal 4 did not finish the previous frame");
    }
  }

  CAMetalLayer* layer_;
  id<MTLDevice> device_;
  id<MTL4CommandQueue> queue_;
  id<MTL4CommandAllocator> allocator_;
  id<MTL4CommandBuffer> commands_;
  id<MTLSharedEvent> finished_;
  id<MTLTexture> scene_;
  id<MTLRenderPipelineState> spritePipeline_;
  id<MTLRenderPipelineState> shadowPipeline_;
  id<MTLRenderPipelineState> presentPipeline_;
  id<MTL4ArgumentTable> presentArguments_;
  id<MTLResidencySet> residency_;
  std::unique_ptr<WalkRenderer> walker_;
  std::unique_ptr<ResultsRenderer> resultsRenderer_;
  std::unique_ptr<ScanlineRenderer> scanlines_;
  std::unique_ptr<WalkInspector> inspector_;
  PixelRect view_{};
  std::uint64_t submitted_ = 0;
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

NSString* const metroProgressKey = @"MetroProgress.v1";

MetroProgress loadMetroProgress() {
  const auto* saved = [NSUserDefaults.standardUserDefaults dictionaryForKey:metroProgressKey];
  return {
    std::clamp<std::int64_t>([saved[@"totalScore"] longLongValue], 0, std::numeric_limits<std::int64_t>::max() / 2),
    std::max(0, [saved[@"highScore"] intValue]),
    std::clamp([saved[@"bestGrade"] intValue], 0, 15),
    std::clamp([saved[@"weapons"] intValue], 0, 16),
    [saved[@"metroCleared"] boolValue] != NO,
    [saved[@"rasmus"] boolValue] != NO
  };
}

void saveMetroProgress(const MetroProgress& progress) {
  [NSUserDefaults.standardUserDefaults setObject:@{
    @"totalScore": @(progress.totalScore),
    @"highScore": @(progress.highScore),
    @"bestGrade": @(progress.bestGrade),
    @"weapons": @(progress.weapons),
    @"metroCleared": @(progress.metroCleared),
    @"rasmus": @(progress.rasmus)
  } forKey:metroProgressKey];
}

}

std::filesystem::path defaultGmxRoom() {
  @autoreleasepool {
    const std::filesystem::path relative =
        "external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmTrainstationEntrance.room.gmx";
    if (std::filesystem::is_regular_file(relative)) return relative;

    const std::filesystem::path bundle(NSBundle.mainBundle.bundleURL.fileSystemRepresentation);
    for (auto directory = bundle.parent_path(); !directory.empty(); directory = directory.parent_path()) {
      auto room = directory / relative;
      if (std::filesystem::is_regular_file(room)) return room;
      if (directory == directory.root_path()) break;
    }
    throw std::runtime_error("The Metro GMX room is missing. Clone HotlineMiami.gmx into external/HotlineMiami.gmx "
                             "or pass a room file with --room PATH.");
  }
}

int runMacApp(const GmxScene& scene, const std::filesystem::path& capture) {
  @autoreleasepool {
    if (!capture.empty()) {
      MetalView().capture(scene, std::filesystem::absolute(capture));
      return 0;
    }

    Window window;
    window.open(scene.camera);
    MetalView renderer(window.layer());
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

int runWalkApp(std::filesystem::path roomPath) {
  @autoreleasepool {
    auto storedProgress = loadMetroProgress();
    const auto scanlineArt = loadGmxScanlines(roomPath.parent_path());
    WalkRun run(std::move(roomPath), storedProgress);
    const auto& room = run.room();
    const auto& player = run.player();
    Window window;
    window.open(room.view);
    MetalView renderer(window.layer(), &scanlineArt);
    renderer.showWalkRoom(room);
    auto& inspector = renderer.enableInspector(window.handle());

    constexpr Uint64 step = 16'666'667;
    auto previous = SDL_GetTicksNS();
    Uint64 elapsed = 0;
    bool needsFrame = true;
    WalkInput pending;
    std::string windowTitle;
    for (;;) {
      @autoreleasepool {
        bool retry = false;
        SDL_Event event{};
        while (SDL_PollEvent(&event)) {
          inspector.processEvent(event);
          if (!windowEvent(event, needsFrame)) return 0;
          if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat) {
            if (event.key.scancode == SDL_SCANCODE_ESCAPE) return 0;
            if (event.key.scancode == SDL_SCANCODE_F1 || event.key.scancode == SDL_SCANCODE_TAB) {
              inspector.toggle();
              needsFrame = true;
            }
            if (event.key.scancode == SDL_SCANCODE_R && (run.results() || !inspector.captureKeyboard())) retry = true;
            if (event.key.scancode == SDL_SCANCODE_SPACE && !inspector.captureKeyboard()) pending.executePressed = true;
            if (run.results() && event.key.scancode == SDL_SCANCODE_RETURN) pending.executePressed = true;
          }
          if (!inspector.captureMouse()) {
            if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && event.button.button == SDL_BUTTON_LEFT) pending.attackPressed = true;
            if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && event.button.button == SDL_BUTTON_RIGHT) {
              pending.secondaryPressed = true;
            }
            if (event.type == SDL_EVENT_MOUSE_BUTTON_UP && event.button.button == SDL_BUTTON_RIGHT) pending.secondaryReleased = true;
          }
        }

        const auto request = inspector.takeRequest();
        if (request.reset || request.trial || request.aiTrial || request.combatTrial ||
            request.stairTrial || request.briefcaseTrial || request.trainTrial || request.carTrial ||
            request.alleyTrial || request.alleyDepartureTrial || request.scoreTrial || request.unlockTrial ||
            request.recordingTrial || retry) {
          const bool wasShowingResults = run.results().has_value();
          if (request.scoreTrial || request.unlockTrial || request.recordingTrial) {
            if (request.recordingTrial) run.startRecordingTrial();
            else run.startScoreTrial(request.unlockTrial);
            renderer.showResults(*run.results());
          } else if (request.briefcaseTrial) {
            if (run.startBriefcaseTrial()) renderer.showWalkRoom(room);
          } else if (request.carTrial) run.startCarTrial();
          else if (request.alleyDepartureTrial) run.startAlleyDepartureTrial();
          else if (request.alleyTrial) run.startAlleyTrial();
          else if (request.trainTrial) run.startTrainTrial();
          else if (request.stairTrial) run.startStairTrial();
          else if (request.combatTrial) run.setTrial(makeCombatTrial(room, request.combatTrial->first, request.combatTrial->second));
          else if (request.aiTrial) run.setTrial(makeAiTrial(room, *request.aiTrial));
          else if (request.trial) run.setTrial(makeDoorTrial(room, request.trial->first, request.trial->second));
          else if (request.reset) run.resetRoom();
          else run.retry();
          if (wasShowingResults && !run.results()) renderer.showWalkRoom(room);
          pending = {};
          elapsed = 0;
          previous = SDL_GetTicksNS();
          needsFrame = true;
        }
        const auto now = SDL_GetTicksNS();
        elapsed += std::min(now - previous, 6 * step);
        previous = now;
        const auto pixels = window.pixelSize();
        auto input = window.walkInput(room.view, pixels);
        run.setInvulnerable(inspector.invulnerable());
        if (inspector.captureKeyboard()) {
          input.movement = {0, 0};
          input.lookFurther = false;
        }
        if (inspector.captureMouse()) {
          input.look.reset();
          input.attackHeld = input.secondaryHeld = false;
        }
        if (!input.look) pending.attackPressed = pending.secondaryPressed = pending.secondaryReleased = false;
        if (inspector.captureKeyboard() || SDL_GetKeyboardFocus() != window.handle()) pending.executePressed = false;
        const auto stepPlayer = [&] {
          input.attackPressed = std::exchange(pending.attackPressed, false);
          input.secondaryPressed = std::exchange(pending.secondaryPressed, false);
          input.secondaryReleased = std::exchange(pending.secondaryReleased, false);
          input.executePressed = std::exchange(pending.executePressed, false);
          if (run.step(input)) {
            if (run.results()) renderer.showResults(*run.results());
            else renderer.showWalkRoom(room);
            pending = {};
            elapsed = 0;
            previous = SDL_GetTicksNS();
          }
          needsFrame = true;
        };
        while (elapsed >= step) {
          elapsed -= step;
          if (!inspector.paused() || run.results()) stepPlayer();
          needsFrame = true;
        }
        if (inspector.paused()) {
          if (request.step) stepPlayer();
          pending = {};
        }
        if (run.progress() != storedProgress) {
          storedProgress = run.progress();
          saveMetroProgress(storedProgress);
        }

        auto title = "OpenHotline — " + room.title;
        if (run.results()) title = "OpenHotline — The Metro — Results";
        else if (player.dead()) title += " — R: Retry";
        else {
          if (player.alleyCleared()) title += " — Alley cleared";
          if (player.carReady() && player.car().phase == CarPhase::Parked) title += " — Walk into the car";
        }
        if (title != windowTitle) {
          windowTitle = std::move(title);
          window.setTitle(windowTitle);
        }
        if (needsFrame) {
          const auto* results = run.results() ? &*run.results() : nullptr;
          renderer.draw(pixels, results ? nullptr : &player, &room,
                        results ? run.resultsFade() : run.fade(), run.leaving(), results);
          needsFrame = false;
        }
        SDL_Delay(1);
      }
    }
  }
}

}
