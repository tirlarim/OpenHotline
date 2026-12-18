#include "MacApp.hpp"

#include "render/StaticRenderer.hpp"
#include "scene/GmxScene.hpp"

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
#include <memory>
#include <stdexcept>
#include <string>

namespace openhotline {
namespace {

std::runtime_error sdlError(const char* operation) {
  return std::runtime_error(std::string(operation) + ": " + SDL_GetError());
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

private:
  SDL_Window* window_ = nullptr;
  SDL_MetalView view_ = nullptr;
};

MTLViewport fittedViewport(id<MTLTexture> drawable, id<MTLTexture> scene) {
  const auto width = static_cast<double>(drawable.width);
  const auto height = static_cast<double>(drawable.height);
  const auto sceneWidth = static_cast<double>(scene.width);
  const auto sceneHeight = static_cast<double>(scene.height);
  const auto fit = std::min(width / sceneWidth, height / sceneHeight);
  const auto scale = fit >= 1 ? std::floor(fit) : fit;
  return {std::floor((width - sceneWidth * scale) / 2), std::floor((height - sceneHeight * scale) / 2),
          sceneWidth * scale, sceneHeight * scale, 0, 1};
}

class MetalView {
public:
  MetalView(CAMetalLayer* layer, const GmxScene& scene) : layer_(layer), device_(MTLCreateSystemDefaultDevice()) {
    if (!device_ || ![device_ supportsFamily:MTLGPUFamilyMetal4]) {
      throw std::runtime_error("The current GPU does not support Metal 4");
    }

    layer_.device = device_;
    layer_.pixelFormat = scenePixelFormat;
    CGColorSpaceRef colorSpace = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    layer_.colorspace = colorSpace;
    CGColorSpaceRelease(colorSpace);
    queue_ = [device_ newMTL4CommandQueue];
    allocator_ = [device_ newCommandAllocator];
    commands_ = [device_ newCommandBuffer];
    finished_ = [device_ newSharedEvent];
    if (!queue_ || !allocator_ || !commands_ || !finished_) {
      throw std::runtime_error("Could not allocate Metal 4 submission resources");
    }
    [queue_ addResidencySet:layer_.residencySet];

    auto* libraryURL = [NSBundle.mainBundle URLForResource:@"OpenHotline" withExtension:@"metallib"];
    if (!libraryURL) throw std::runtime_error("The app bundle is missing OpenHotline.metallib");
    NSError* error = nil;
    id<MTLLibrary> library = [device_ newLibraryWithURL:libraryURL error:&error];
    if (!library) throw std::runtime_error(error.localizedDescription.UTF8String);
    id<MTL4Compiler> compiler = [device_ newCompilerWithDescriptor:[MTL4CompilerDescriptor new] error:&error];
    if (!compiler) throw std::runtime_error(error.localizedDescription.UTF8String);

    id<MTLRenderPipelineState> spritePipeline = makePipeline(compiler, library, @"staticSpriteVertex",
        @"staticSpriteFragment", BlendMode::PremultipliedAlpha);
    id<MTLRenderPipelineState> shadowPipeline = makePipeline(compiler, library, @"staticSpriteVertex",
        @"staticShadowFragment", BlendMode::Subtract);
    scene_ = renderStaticScene(scene, device_, queue_, spritePipeline, shadowPipeline);
    presentPipeline_ = makePipeline(compiler, library, @"presentVertex", @"presentFragment", BlendMode::Replace);
    auto* arguments = [MTL4ArgumentTableDescriptor new];
    arguments.maxTextureBindCount = 1;
    presentArguments_ = [device_ newArgumentTableWithDescriptor:arguments error:&error];
    residency_ = [device_ newResidencySetWithDescriptor:[MTLResidencySetDescriptor new] error:&error];
    if (!presentArguments_ || !residency_) throw std::runtime_error("Could not bind the GMX frame");
    [presentArguments_ setTexture:scene_.gpuResourceID atIndex:0];
    [residency_ addAllocation:scene_];
    [residency_ commit];
    [queue_ addResidencySet:residency_];
  }

  ~MetalView() {
    if (submitted_) [finished_ waitUntilSignaledValue:submitted_ timeoutMS:2000];
  }

  bool draw(CGSize size) {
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

    if (submitted_ && ![finished_ waitUntilSignaledValue:submitted_ timeoutMS:2000]) {
      throw std::runtime_error("Metal 4 did not finish the previous frame");
    }
    [allocator_ reset];
    [commands_ beginCommandBufferWithAllocator:allocator_];
    auto* pass = [MTL4RenderPassDescriptor new];
    auto* color = pass.colorAttachments[0];
    color.texture = drawable.texture;
    color.loadAction = MTLLoadActionClear;
    color.storeAction = MTLStoreActionStore;
    color.clearColor = MTLClearColorMake(0.04, 0.05, 0.07, 1);
    id<MTL4RenderCommandEncoder> encoder = [commands_ renderCommandEncoderWithDescriptor:pass];
    if (!encoder) throw std::runtime_error("Could not encode the Metal 4 render pass");
    [encoder setRenderPipelineState:presentPipeline_];
    [encoder setViewport:fittedViewport(drawable.texture, scene_)];
    [encoder setArgumentTable:presentArguments_ atStages:MTLRenderStageFragment];
    [encoder drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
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

  const char* deviceName() const { return device_.name.UTF8String; }

  void capture(const std::filesystem::path& output) const { writeScenePNG(scene_, output); }

private:
  CAMetalLayer* layer_;
  id<MTLDevice> device_;
  id<MTL4CommandQueue> queue_;
  id<MTL4CommandAllocator> allocator_;
  id<MTL4CommandBuffer> commands_;
  id<MTLSharedEvent> finished_;
  id<MTLTexture> scene_;
  id<MTLRenderPipelineState> presentPipeline_;
  id<MTL4ArgumentTable> presentArguments_;
  id<MTLResidencySet> residency_;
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
    const bool captureRequested = !capture.empty();
    Window window;
    window.open(scene.camera);
    MetalView renderer(window.layer(), scene);
    if (captureRequested) renderer.capture(std::filesystem::absolute(capture));
    const auto deadline = SDL_GetTicks() + 3000;
    bool needsFrame = true;

    for (;;) {
      @autoreleasepool {
        SDL_Event event{};
        if (needsFrame || !renderer.presented()) {
          while (SDL_PollEvent(&event)) {
            if (!windowEvent(event, needsFrame)) return captureRequested ? 1 : 0;
          }
          needsFrame = !renderer.draw(window.pixelSize());
          SDL_Delay(16);
        } else if (SDL_WaitEventTimeout(&event, 250) && !windowEvent(event, needsFrame)) {
          return captureRequested ? 1 : 0;
        }
        if (captureRequested && renderer.presented()) {
          std::printf("OpenHotline presented the %dx%d GMX frame on %s\n",
                      scene.camera.width, scene.camera.height, renderer.deviceName());
          return 0;
        }
        if (captureRequested && SDL_GetTicks() >= deadline) {
          throw std::runtime_error("Metal 4 did not report a presented frame");
        }
      }
    }
  }
}

}
