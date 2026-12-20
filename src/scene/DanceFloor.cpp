#include "DanceFloor.hpp"

#include "Angles.hpp"
#include "Palette.hpp"
#include "WalkSession.hpp"

// The colors of GameMaker have a hue, a saturation and a value.
#define GLM_ENABLE_EXPERIMENTAL
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtx/color_space.hpp>

#include <algorithm>
#include <cmath>

namespace oh {
namespace {

constexpr f32 spotSpeed = 4;
constexpr f32 spotRadius = 16;
constexpr i32 pulseSteps = 8;
constexpr i32 patternSteps = 4;
constexpr i32 beams = 4;

f32 below(std::mt19937& random, f32 limit) {
  return std::uniform_real_distribution<f32>(0, limit)(random);
}

// GML compares round(random(steps)) with a number, which is true once in this many steps.
bool happens(std::mt19937& random, f32 steps) {
  return below(random, steps) < 1;
}

// A light grows with the way from its lamp.
f32 spotScale(glm::vec2 lamp, glm::vec2 spot) {
  return 1 + glm::distance(lamp, spot) / 256;
}

f32 lampAngle(usize index, f32 ticks) {
  return static_cast<f32>(index) * 37 + ticks * 4;
}

}

std::vector<SpotlightState> startSpotlights(const DanceFloor& floor, std::mt19937& random) {
  std::vector<SpotlightState> spots;
  for (const auto& light : floor.spotlights) {
    spots.push_back({.position = light.lamp.position, .previous = light.lamp.position, .direction = below(random, 360), .speed = spotSpeed});
  }
  return spots;
}

// In the source furniture stops the light like a wall. It sticks there half of the time, and it can even leave its area.
// Here it passes over everything.
void stepSpotlights(const DanceFloor& floor, std::vector<SpotlightState>& spots, std::mt19937& random) {
  for (usize index = 0; index < spots.size(); ++index) {
    auto& spot = spots[index];
    const auto& area = floor.spotlights[index].area;
    spot.previous = spot.position;
    auto velocity = spot.speed * directionVector(spot.direction);
    if (spot.position.y - spotRadius < area.top) velocity.y = std::abs(velocity.y);
    if (spot.position.y + spotRadius > area.bottom) velocity.y = -std::abs(velocity.y);
    if (spot.position.x - spotRadius < area.left) velocity.x = std::abs(velocity.x);
    if (spot.position.x + spotRadius > area.right) velocity.x = -std::abs(velocity.x);
    if (spot.speed > 0) spot.direction = directionOf(velocity);
    if (happens(random, 15)) spot.direction += below(random, 90) - 45;
    spot.color = glm::rgbColor(glm::vec3(below(random, 360), below(random, 1), 1));
    // Now and then it stops, and goes on in another direction.
    if (happens(random, 50 + 10 * spot.speed)) {
      if (spot.speed > 0) {
        spot.speed = 0;
      } else {
        spot.speed = spotSpeed;
        spot.direction = below(random, 360);
      }
    }
    spot.position += spot.speed * directionVector(spot.direction);
  }
}

bool lightsOn(i32 ticks) {
  constexpr i32 calm = 200;
  constexpr i32 flashing = 260;
  constexpr i32 pause = 60;
  if (ticks < calm) return true;
  const auto phase = (ticks - calm) % (flashing + pause);
  return phase >= flashing || phase % 2 == 1;
}

void WalkSession::appendDanceFloorDraws(std::vector<SpriteDraw>& draws) const {
  if (!room_->danceFloor) return;
  const auto& floor = *room_->danceFloor;
  const auto ticks = state_.effects.ticks;
  const auto time = static_cast<f32>(ticks);
  const auto wave = [](f32 middle, f32 degrees) { return middle + middle * gm::cosine(degrees); };
  const auto pattern = static_cast<usize>(ticks / patternSteps) % floor.patterns.size();
  // Each tile flickers on its own, but the same step always looks the same.
  auto random = std::minstd_rand(static_cast<u32>(ticks) * 31U + 11);
  std::uniform_real_distribution<f32> share(0, 1);
  const auto place = [&](const SpriteDraw& picture, glm::vec2 position, glm::vec3 color) -> SpriteDraw& {
    auto& draw = draws.emplace_back(picture);
    draw.position = position;
    draw.color = gm::pack(color);
    return draw;
  };
  for (const auto& tile : floor.tiles) {
    const auto diagonal = (tile.position.x + tile.position.y) * 0.25F + time;
    const auto hue = glm::mix(gm::aqua, gm::fuchsia, wave(0.5F, (tile.position.y * 0.1F + time) * 7));
    const auto pale = glm::mix(gm::white, gm::gray, wave(0.25F, diagonal * 9));
    const auto color = glm::mix(hue, pale, wave(0.25F, diagonal * 0.2F));
    place(floor.patterns[pattern], tile.position, color);
    place(floor.frame.front(), tile.position, glm::mix(color, gm::white, wave(0.5F, diagonal * 12)));
    const auto warm = glm::mix(gm::yellow, gm::red, 0.25F + 0.25F * share(random));
    // The source divides the step by two once too often and never shows the last two pictures of the pulse.
    const auto& glow = floor.glow[static_cast<usize>((tile.start + ticks) % pulseSteps / 2)];
    place(glow[pattern % glow.size()], tile.position, glm::mix(color, warm, share(random)) * wave(0.5F, diagonal * 30)).additive = true;
  }
  for (usize index = 0; index < floor.lamps.size(); ++index) {
    draws.push_back(floor.lamps[index]);
    draws.back().rotation = lampAngle(index, time - 1 + viewAmount_);
  }
  for (usize index = 0; index < floor.spotlights.size(); ++index) {
    draws.push_back(floor.spotlights[index].lamp);
    draws.back().rotation = directionOf(state_.spotlights[index].position - draws.back().position);
  }
}

void WalkSession::appendSpots(std::vector<ViewLight>& lights, glm::vec2 viewSize) const {
  if (!room_->danceFloor || !lightsOn(state_.effects.ticks)) return;
  for (usize index = 0; index < state_.spotlights.size(); ++index) {
    const auto& spot = state_.spotlights[index];
    const auto radius = spotRadius * spotScale(room_->danceFloor->spotlights[index].lamp.position, spot.position);
    // The edge of the circle is brighter than its middle.
    lights.push_back({.position = view_.camera.toView(spot.position, viewSize), .radius = radius, .color = spot.color * 0.5F, .person = false,
                      .edge = spot.color, .steady = true});
  }
}

std::vector<ViewBeam> WalkSession::viewBeams(glm::vec2 viewSize) const {
  std::vector<ViewBeam> result;
  if (!room_->danceFloor || !lightsOn(state_.effects.ticks)) return result;
  const auto& floor = *room_->danceFloor;
  constexpr f32 gap = 5;
  const auto add = [&](glm::vec2 start, glm::vec2 left, glm::vec2 right, glm::vec3 color, glm::vec3 end) {
    result.push_back({{view_.camera.toView(start, viewSize), view_.camera.toView(left, viewSize), view_.camera.toView(right, viewSize)}, color, end});
  };
  for (usize index = 0; index < floor.lamps.size(); ++index) {
    constexpr f32 length = 80;
    constexpr f32 half = 25;
    const auto center = floor.lamps[index].position;
    const auto turn = lampAngle(index, static_cast<f32>(state_.effects.ticks) - 1 + viewAmount_);
    for (i32 beam = 0; beam < beams; ++beam) {
      const auto angle = turn + static_cast<f32>(beam) * 90;
      const auto color = glm::mix(gm::yellow, gm::orange, 0.5F + 0.5F * gm::cosine(turn * 0.71F + static_cast<f32>(beam) * 90));
      add(center + gap * directionVector(angle), center + length * directionVector(angle - half), center + length * directionVector(angle + half),
          color, gm::black);
    }
  }
  for (usize index = 0; index < state_.spotlights.size(); ++index) {
    const auto& spot = state_.spotlights[index];
    const auto lamp = floor.spotlights[index].lamp.position;
    const auto angle = directionOf(spot.position - lamp);
    const auto side = spotRadius * spotScale(lamp, spot.position) * directionVector(angle + 90);
    add(lamp + gap * directionVector(angle), spot.position + side, spot.position - side, spot.color, spot.color * 0.5F);
  }
  return result;
}

}
