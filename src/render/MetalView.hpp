#pragma once
#include "inspector/Inspector.hpp"
#include "render/FramesInFlight.hpp"
#include "render/PauseRenderer.hpp"
#include "render/RoomRenderer.hpp"
#include "render/ScanlineRenderer.hpp"
#include "render/SceneRenderer.hpp"
#include "render/TextureAtlas.hpp"
#include "render/TrailRenderer.hpp"
#include "scene/GameLoop.hpp"
#include "scene/GmxScene.hpp"
#include "scene/PauseMenu.hpp"
#include "scene/ViewFit.hpp"
#include <types/types.h>
#import <Metal/Metal.h>
#import <QuartzCore/CAMetalLayer.h>
#include <SDL3/SDL.h>
#include <array>
#include <atomic>
#include <filesystem>
#include <memory>
#include <optional>

namespace oh {

// The shaders that the build has put into the app bundle.
id<MTLLibrary> bundledShaders(id<MTLDevice> device);

// Draws the frames of the game into a Metal layer, or a single scene into a file without a layer.
class MetalView {
public:
  // The root is the directory above the rooms.
  explicit MetalView(const std::filesystem::path& root, CAMetalLayer* layer = nil, const ScanlineArt* scanlineArt = nullptr,
                     const PauseArt* pauseArt = nullptr, bool compressFrames = false);
  ~MetalView();
  MetalView(const MetalView&) = delete;
  MetalView& operator=(const MetalView&) = delete;

  void showStatic(const GmxScene& scene);
  void showRoom(const Room& room);
  // For the frames with a full-screen scene.
  void showScenes();
  Inspector& enableInspector(SDL_Window* window);

  // Returns false when there was nothing to draw into.
  bool draw(CGSize size, const Frame& content = {});
  bool presented() const { return presented_->load(); }
  void capture(const GmxScene& scene, const std::filesystem::path& output) const;

private:
  static MTL4RenderPassDescriptor* renderPass(id<MTLTexture> target);
  void encodeContent(id<MTL4RenderCommandEncoder> encoder, const Frame& content, const std::optional<GmxScene>& picture, const ViewFit& fit, FrameTime time);
  // Names the memory of everything that a frame can draw. The atlas and the layer stay on the queue.
  void useResources() const;
  void waitForFrame(u64 frame) const;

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
  // Draws the controls of a touch screen over everything else.
  std::unique_ptr<SceneRenderer> controlsRenderer_;
  std::unique_ptr<Inspector> inspector_;
  PixelRect view_{};
  u64 submitted_ = 0;
  std::shared_ptr<std::atomic_bool> presented_ = std::make_shared<std::atomic_bool>(false);
};

}
