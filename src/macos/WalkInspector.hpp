#pragma once

#include "scene/Trials.hpp"

#include <types/types.h>

#import <Metal/Metal.h>

#include <SDL3/SDL.h>
#include <utility>

namespace openhotline {

struct InspectorRequest {
  bool reset = false;
  bool step = false;
  std::optional<RunTrial> runTrial;
  std::optional<std::pair<usize, DoorTrial>> doorTrial;
  std::optional<AiTrial> aiTrial;
  std::optional<std::pair<CombatTrial, WeaponKind>> combatTrial;

  bool restarts() const { return reset || runTrial || doorTrial || aiTrial || combatTrial; }
};

class WalkInspector {
public:
  WalkInspector(SDL_Window* window, id<MTLDevice> device, id<MTL4CommandQueue> queue);
  ~WalkInspector();

  void processEvent(const SDL_Event& event);
  void toggle();
  void hide() { if (visible_) toggle(); }
  void render(MTL4RenderPassDescriptor* pass, id<MTL4CommandBuffer> commands,
              id<MTL4RenderCommandEncoder> encoder, MTLViewport viewport, glm::vec2 viewSize, const WalkRoom& room,
              const WalkSession* walk, usize slot);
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
  i32 trialWeapon_ = 0;
  InspectorRequest request_;
};

}
