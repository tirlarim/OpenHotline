#include "MetalView.hpp"
#include "errors/RuntimeError.hpp"
#include "render/GpuGate.hpp"
#include "render/Pipeline.hpp"
#include "render/StaticScene.hpp"
#include <logger/Logger.hpp>

namespace oh {

id<MTLLibrary> bundledShaders(id<MTLDevice> device) {
  auto* url = [NSBundle.mainBundle URLForResource:@"OpenHotline" withExtension:@"metallib"];
  if (!url) throw RuntimeError("The app bundle is missing OpenHotline.metallib");
  NSError* error = nil;
  id<MTLLibrary> library = [device newLibraryWithURL:url error:&error];
  if (!library) throw RuntimeError(error.localizedDescription.UTF8String);
  return library;
}

MetalView::MetalView(const std::filesystem::path& root, CAMetalLayer* layer, const ScanlineArt* scanlineArt,
                     const PauseArt* pauseArt, bool compressFrames)
    : layer_(layer), device_(openDevice()), pauseArt_(pauseArt) {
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
  keepResident(queue_, layer_.residencySet);
  presentPipeline_ = makePipeline(compiler, library, @"presentVertex", @"presentFragment", BlendMode::Replace);
  controlsRenderer_ = std::make_unique<SceneRenderer>(*atlas_, spritePipeline_, shadowPipeline_);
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

void MetalView::showStatic(const GmxScene& scene) {
  waitForFrame(submitted_);
  walker_.reset();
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
}

void MetalView::showRoom(const Room& room) {
  waitForFrame(submitted_);
  sceneRenderer_.reset();
  residency_ = nil;
  presentArguments_ = nil;
  scene_ = nil;
  walker_ = std::make_unique<RoomRenderer>(room, *atlas_, spritePipeline_, shadowPipeline_, darknessPipeline_, dizzinessPipeline_);
  view_ = room.view;
}

void MetalView::showScenes() {
  waitForFrame(submitted_);
  walker_.reset();
  trailRenderer_.reset();
  sceneRenderer_ = std::make_unique<SceneRenderer>(*atlas_, spritePipeline_, shadowPipeline_);
  view_ = {0, 0, 480, 270};
}

Inspector& MetalView::enableInspector(SDL_Window* window) {
  inspector_ = std::make_unique<Inspector>(window, device_, queue_);
  return *inspector_;
}

MetalView::~MetalView() {
  if (submitted_) [finished_ waitUntilSignaledValue:submitted_ timeoutMS:2000];
  inspector_.reset();
}

bool MetalView::draw(CGSize size, const Frame& content) {
  const auto& [walk, room, scene, fade, leaving, step, cursor, pause, controls] = content;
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
    if (!pauseRenderer_) pauseRenderer_ = std::make_unique<PauseRenderer>(device_, pausePipeline_);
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
  if (!controls.empty()) {
    // The controls stand in the corners of the window. Their scene has whole pixels, so its viewport is a little larger.
    const auto window = fitView(glm::dvec2(pixels), view_, ViewMode::Fill);
    const GmxScene buttons{.camera = sceneCamera(window.view), .clearColor = 0, .draws = controls};
    const auto scale = window.size / glm::dvec2(window.view);
    [encoder setViewport:{0, 0, buttons.camera.width * scale.x, buttons.camera.height * scale.y, 0, 1}];
    controlsRenderer_->encode(encoder, buttons, time);
  }
  [encoder setViewport:viewport];
  if (scanlines_) scanlines_->encode(encoder, fit.view / glm::vec2(view_.width, view_.height), time);
  if (inspector_ && room) inspector_->render(pass, commands_, encoder, viewport, fit.view, *room, walk ? &*walk : nullptr, slot);
  [encoder endEncoding];
  useResources();
  [commands_ endCommandBuffer];

  submitted_ = frame;
  submit(queue_, commands_, finished_, submitted_, drawable);
  return true;
}

void MetalView::capture(const GmxScene& scene, const std::filesystem::path& output) const {
  writeScenePNG(renderStaticScene(scene, *atlas_, spritePipeline_, shadowPipeline_), output);
  Logger::info("Captured the {}x{} GMX frame on {}", scene.camera.width, scene.camera.height, device_.name.UTF8String);
}

MTL4RenderPassDescriptor* MetalView::renderPass(id<MTLTexture> target) {
  auto* pass = [MTL4RenderPassDescriptor new];
  auto* color = pass.colorAttachments[0];
  color.texture = target;
  color.loadAction = MTLLoadActionClear;
  color.storeAction = MTLStoreActionStore;
  color.clearColor = MTLClearColorMake(0, 0, 0, 1);
  return pass;
}

void MetalView::encodeContent(id<MTL4RenderCommandEncoder> encoder, const Frame& content, const std::optional<GmxScene>& picture, const ViewFit& fit, FrameTime time) {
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

void MetalView::useResources() const {
  if (residency_) [commands_ useResidencySet:residency_];
  const auto use = [&](const auto& renderer) {
    if (renderer) renderer->use(commands_);
  };
  use(walker_);
  use(sceneRenderer_);
  use(trailRenderer_);
  use(scanlines_);
  use(pauseRenderer_);
  use(menuRenderer_);
  use(controlsRenderer_);
}

void MetalView::waitForFrame(u64 frame) const {
  if (frame && ![finished_ waitUntilSignaledValue:frame timeoutMS:2000]) {
    throw RuntimeError("Metal 4 did not finish frame {}", frame);
  }
}

}
