#pragma once
#include "FramesInFlight.hpp"
#include <types/types.h>
#include <glm/vec2.hpp>
#import <Metal/Metal.h>
#include <memory>
#include <optional>

namespace oh {

class TextureAtlas;
class WalkSession;
struct WalkRoom;

// Draws a room with everybody in it, and the interface over it.
class WalkRenderer {
public:
  WalkRenderer(const WalkRoom& room, const TextureAtlas& atlas, id<MTLRenderPipelineState> sprites,
               id<MTLRenderPipelineState> shadows, id<MTLRenderPipelineState> darkness, id<MTLRenderPipelineState> dizziness = nil);
  ~WalkRenderer();

  // Call this before the pass of a frame. If the player is dizzy, it draws the room into a picture of its own, and the
  // next encode shows that picture instead of the room. The arguments are the same as there.
  void prepare(id<MTL4CommandBuffer> commands, glm::uvec2 pixels, const WalkSession& player, bool leaving, glm::vec2 viewSize,
               std::optional<glm::vec2> cursor, f32 fade, FrameTime time);

  // The cursor is relative to the center of the view. Without one, only the rest of the interface is drawn.
  // See screenFade for the fade.
  void encode(id<MTL4RenderCommandEncoder> encoder, const WalkSession& player, bool leaving, glm::vec2 viewSize,
              std::optional<glm::vec2> cursor, f32 fade, FrameTime time);

private:
  // Collects the vertices of a frame.
  void build(const WalkSession& player, bool leaving, glm::vec2 viewSize, std::optional<glm::vec2> cursor, f32 fade, FrameTime time);
  void encodeQuads(id<MTL4RenderCommandEncoder> encoder, usize first, usize last) const;

  struct Resources;
  std::unique_ptr<Resources> resources_;
};

}
