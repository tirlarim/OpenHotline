#include "WalkSession.hpp"

#include "Angles.hpp"
#include "Palette.hpp"
#include "PlayerMovement.hpp"
#include "Texts.hpp"
#include "errors/RuntimeError.hpp"

#include <glm/geometric.hpp>

#include <algorithm>
#include <ranges>

namespace oh {
void aimLight(const WalkRoom& room, WalkRoomState& state, glm::vec3 color, f32 target) {
  for (usize index = 0; index < room.lights.size(); ++index) {
    if (room.lights[index].color == color) state.story->lights[index].target = target;
  }
}

std::optional<glm::vec2> brightLight(const WalkRoom& room, const WalkRoomState& state) {
  for (usize index = 0; state.story && index < room.lights.size(); ++index) {
    if (state.story->lights[index].target == 1) return room.lights[index].position;
  }
  return std::nullopt;
}

void WalkSession::stepLights() {
  if (!state_.story) return;
  for (auto& light : state_.story->lights) light.strength += std::clamp(light.target - light.strength, -0.05F, 0.05F);
}

void WalkSession::storyHolds(SceneHold& hold) const {
  if (!state_.story) return;
  hold.storyHud = hold.lit = true;
  if (state_.story->over) hold.locked = hold.looks = true;
}

std::optional<glm::vec3> WalkSession::panelColor() const {
  if (!state_.story || !inDream(room_->id)) return std::nullopt;
  for (usize index = 0; index < room_->lights.size(); ++index) {
    if (state_.story->lights[index].target == 1) return room_->lights[index].color;
  }
  return std::nullopt;
}

std::vector<ViewLight> WalkSession::viewLights(glm::vec2 viewSize) const {
  std::vector<ViewLight> result;
  appendSpots(result, viewSize);
  if (!state_.story || room_->lights.empty()) return result;
  const auto add = [&](glm::vec2 position, f32 radius, glm::vec3 color, bool person) {
    result.push_back({view_.camera.toView(position, viewSize), radius, color, person});
  };
  for (usize index = 0; index < room_->lights.size(); ++index) {
    const auto& light = room_->lights[index];
    if (const auto strength = state_.story->lights[index].strength; strength > 0) add(light.position, light.radius, light.color * strength, false);
  }
  constexpr f32 personRadius = 32;
  const auto hold = sceneHold();
  if (!dead() && !hold.gone) add(player_.position, personRadius, gm::gray, true);
  if (hold.glow) add(*hold.glow, personRadius, gm::gray, true);
  for (const auto& enemy : state_.enemies) {
    if (enemy.active && !enemy.corpse && !enemy.knockedOut) add(enemy.position, personRadius, gm::gray, true);
  }
  return result;
}

}
