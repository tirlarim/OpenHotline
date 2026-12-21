#pragma once
#include "scene/GameLoop.hpp"
#include <types/types.h>
#import <Metal/Metal.h>
#include <SDL3/SDL.h>
#include <utility>

namespace oh {

class Inspector {
public:
  Inspector(SDL_Window* window, id<MTLDevice> device, id<MTL4CommandQueue> queue);
  ~Inspector();

  void processEvent(const SDL_Event& event);
  void toggle();
  void hide() { if (visible_) toggle(); }
  void render(MTL4RenderPassDescriptor* pass, id<MTL4CommandBuffer> commands,
              id<MTL4RenderCommandEncoder> encoder, MTLViewport viewport, glm::vec2 viewSize, const Room& room,
              const RoomSession* walk, usize slot);
  InspectorRequest takeRequest() { return std::exchange(request_, {}); }
  bool paused() const { return paused_; }
  bool invulnerable() const { return invulnerable_; }
  bool captureKeyboard() const;
  bool captureMouse() const;

private:
  bool visible_ = false;
  bool paused_ = false;
  bool invulnerable_ = false;
  bool showPaths_ = true;
  bool showCollisions_ = false;
  i32 trialWeapon_ = 0;
  InspectorRequest request_;
};

}
