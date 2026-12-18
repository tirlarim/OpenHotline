#include "MacApp.hpp"

#import <AppKit/AppKit.h>
#import <Metal/Metal.h>
#import <QuartzCore/CAMetalLayer.h>

#include <SDL3/SDL.h>
#include <SDL3/SDL_metal.h>

#include <atomic>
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

  void open() {
    constexpr auto flags = SDL_WINDOW_METAL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
    window_ = SDL_CreateWindow("OpenHotline", 960, 640, flags);
    if (!window_) throw sdlError("Could not create a window");
    view_ = SDL_Metal_CreateView(window_);
    if (!view_) throw sdlError("Could not create an SDL Metal view");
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

class MetalView {
public:
  explicit MetalView(CAMetalLayer* layer) : layer_(layer), device_(MTLCreateSystemDefaultDevice()) {
    if (!device_ || ![device_ supportsFamily:MTLGPUFamilyMetal4]) {
      throw std::runtime_error("The current GPU does not support Metal 4");
    }

    layer_.device = device_;
    layer_.pixelFormat = MTLPixelFormatBGRA8Unorm;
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
    color.clearColor = MTLClearColorMake(0.09, 0.14, 0.17, 1);
    id<MTL4RenderCommandEncoder> encoder = [commands_ renderCommandEncoderWithDescriptor:pass];
    if (!encoder) throw std::runtime_error("Could not encode the Metal 4 render pass");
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

private:
  CAMetalLayer* layer_;
  id<MTLDevice> device_;
  id<MTL4CommandQueue> queue_;
  id<MTL4CommandAllocator> allocator_;
  id<MTL4CommandBuffer> commands_;
  id<MTLSharedEvent> finished_;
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

int runMacApp(bool checkWindow) {
  @autoreleasepool {
    Window window;
    window.open();
    MetalView renderer(window.layer());
    const auto deadline = SDL_GetTicks() + 3000;
    bool needsFrame = true;

    for (;;) {
      @autoreleasepool {
        SDL_Event event{};
        if (SDL_WaitEventTimeout(&event, needsFrame || !renderer.presented() ? 16 : 250)) {
          do {
            if (!windowEvent(event, needsFrame)) return checkWindow ? 1 : 0;
          } while (SDL_PollEvent(&event));
        }
        if (needsFrame || !renderer.presented()) {
          needsFrame = !renderer.draw(window.pixelSize());
        }
        if (checkWindow && renderer.presented()) {
          std::printf("OpenHotline presented a Metal 4 frame on %s\n", renderer.deviceName());
          return 0;
        }
        if (checkWindow && SDL_GetTicks() >= deadline) {
          throw std::runtime_error("Metal 4 did not report a presented frame");
        }
      }
    }
  }
}

}
