#pragma once

#include "scene/WalkSession.hpp"

#import <Metal/Metal.h>

#include <SDL3/SDL.h>
#include <utility>

namespace openhotline {

struct InspectorRequest {
  bool reset = false;
  bool step = false;
  bool stairTrial = false;
  bool briefcaseTrial = false;
  bool trainTrial = false;
  bool carTrial = false;
  bool alleyTrial = false;
  bool alleyDepartureTrial = false;
  bool scoreTrial = false;
  bool unlockTrial = false;
  bool recordingTrial = false;
  std::optional<std::pair<std::size_t, DoorTrial>> trial;
  std::optional<AiTrial> aiTrial;
  std::optional<std::pair<CombatTrial, WeaponKind>> combatTrial;
};

class WalkInspector {
public:
  WalkInspector(SDL_Window* window, id<MTLDevice> device, id<MTL4CommandQueue> queue);
  ~WalkInspector();

  void processEvent(const SDL_Event& event);
  void toggle();
  void render(MTL4RenderPassDescriptor* pass, id<MTL4CommandBuffer> commands,
              id<MTL4RenderCommandEncoder> encoder, MTLViewport viewport, const WalkRoom& room,
              const WalkSession* walk, float fade);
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
  int trialWeapon_ = 0;
  InspectorRequest request_;
};

}
