#pragma once

#include "FramesInFlight.hpp"
#include "scene/GmxScene.hpp"

#include <types/types.h>

#import <Metal/Metal.h>

#include <memory>
#include <optional>
#include <span>

namespace openhotline {

class TextureAtlas;
class WalkSession;
struct WalkRoom;
struct PausePicture;
struct ViewLight;
struct ViewBeam;

inline constexpr auto scenePixelFormat = MTLPixelFormatBGRA8Unorm;

// Subtract is the GameMaker bm_subtract. Despite its name, it multiplies the picture by one minus the color.
// The last two take pictures with straight alpha, as the surfaces of GameMaker have it, for normal and for additive drawing.
enum class BlendMode { Replace, PremultipliedAlpha, Subtract, StraightAlpha, StraightAdditive };

id<MTLRenderPipelineState> makePipeline(id<MTL4Compiler> compiler, id<MTLLibrary> library,
                                        NSString* vertex, NSString* fragment, BlendMode blend);
id<MTLTexture> renderStaticScene(const GmxScene& scene, const TextureAtlas& atlas, id<MTLRenderPipelineState> sprites,
                                 id<MTLRenderPipelineState> shadows);
void writeScenePNG(id<MTLTexture> texture, const std::filesystem::path& output);

// Position in time of one rendered frame.
struct FrameTime {
  usize slot;
  // Counts 60 Hz steps. Random flicker changes once per step, so it does not speed up with the display.
  u64 step;
};

// The renderers keep a reference to the atlas.
// The encode functions take a frame slot below maxFramesInFlight. The caller first waits until the GPU
// has finished the last frame of that slot. Destroying a renderer requires that all frames are finished.
class ScanlineRenderer {
public:
  ScanlineRenderer(const ScanlineArt& art, const TextureAtlas& atlas, id<MTLRenderPipelineState> pipeline);
  ~ScanlineRenderer();

  void encode(id<MTL4RenderCommandEncoder> encoder, glm::vec2 viewScale, FrameTime time);

private:
  struct Resources;
  std::unique_ptr<Resources> resources_;
};

// Keeps one finished frame and draws it behind the pause menu.
class PauseRenderer {
public:
  PauseRenderer(id<MTLDevice> device, id<MTL4CommandQueue> queue, id<MTLRenderPipelineState> pipeline);
  ~PauseRenderer();

  bool holds(glm::uvec2 size) const;
  // Returns a new render target for the frame. All earlier frames must be finished.
  id<MTLTexture> createPicture(glm::uvec2 size);
  // The pixel size is the size of a GMX pixel as a share of the picture.
  void encode(id<MTL4RenderCommandEncoder> encoder, const PausePicture& look, glm::vec2 pixelSize, usize slot);

private:
  struct Resources;
  std::unique_ptr<Resources> resources_;
};

// Keeps the picture of a PictureTrail from step to step.
class TrailRenderer {
public:
  TrailRenderer(const TextureAtlas& atlas, id<MTLRenderPipelineState> sprites, id<MTLRenderPipelineState> straight, id<MTLRenderPipelineState> additive);
  ~TrailRenderer();

  // Goes on to the step of the trail, in passes of its own. Call this before the pass that draws the scene.
  void advance(id<MTL4CommandBuffer> commands, const PictureTrail& trail, usize slot);
  // Adds the picture to the scene.
  void encode(id<MTL4RenderCommandEncoder> encoder, const PictureTrail& trail, glm::vec2 viewSize, usize slot);

private:
  struct Resources;
  std::unique_ptr<Resources> resources_;
};

// Draws a whole scene that is new in every frame, such as the results.
// A transparent clear color keeps the picture behind the scene.
class SceneRenderer {
public:
  SceneRenderer(const TextureAtlas& atlas, id<MTLRenderPipelineState> sprites, id<MTLRenderPipelineState> shadows);
  ~SceneRenderer();

  void encode(id<MTL4RenderCommandEncoder> encoder, const GmxScene& scene, FrameTime time, TrailRenderer* trail = nullptr);

private:
  struct Resources;
  std::unique_ptr<Resources> resources_;
};

// At night a room is black and full of dust. At dusk it is half as bright.
enum class Darkness { Night, Dusk };

// Covers a dark room except around its lights.
class DarknessRenderer {
public:
  DarknessRenderer(id<MTLDevice> device, id<MTL4CommandQueue> queue, id<MTLRenderPipelineState> pipeline, Darkness darkness);
  ~DarknessRenderer();

  void encode(id<MTL4RenderCommandEncoder> encoder, std::span<const ViewLight> lights, std::span<const ViewBeam> beams, glm::vec2 view,
              FrameTime time);

private:
  struct Resources;
  std::unique_ptr<Resources> resources_;
};

class WalkRenderer {
public:
  WalkRenderer(const WalkRoom& room, const TextureAtlas& atlas, id<MTLRenderPipelineState> sprites,
               id<MTLRenderPipelineState> shadows, id<MTLRenderPipelineState> darkness);
  ~WalkRenderer();

  // The cursor is relative to the center of the view. Without one, only the rest of the interface is drawn.
  // See screenFade for the fade.
  void encode(id<MTL4RenderCommandEncoder> encoder, const WalkSession& player, bool leaving, glm::vec2 viewSize,
              std::optional<glm::vec2> cursor, f32 fade, FrameTime time);

private:
  struct Resources;
  std::unique_ptr<Resources> resources_;
};

}
