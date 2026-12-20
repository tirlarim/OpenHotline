#pragma once

#include "GmxScene.hpp"
#include "Mask.hpp"

#include <types/types.h>

#include <glm/vec2.hpp>

#include <optional>
#include <vector>

namespace oh {

struct Player;
struct WalkRoom;

// What the player looks like at one moment, and nothing about how it gets to the screen.
struct PlayerPose {
  struct Part {
    // A frame of the room, which outlives the pose.
    const SpriteDraw* sprite;
    f32 direction = 0;
    // A negative value mirrors it.
    f32 side = 1;
    // Another place in the room than the one of the player.
    std::optional<glm::vec2> place;
    // From the middle of the body to the head. It turns with the body.
    glm::vec2 head{0, 0};
    // Another depth than the one of the sprite.
    std::optional<i32> depth;
    // The color of the shadow. Not everything has one.
    std::optional<u32> shadow = bodyShadow;
    // The sprite keeps the place and the direction that it has in the room.
    bool placed = false;
  };

  static constexpr u32 bodyShadow = 0x80000000;
  static constexpr u32 maskShadow = 0x40000000;

  // From the lowest one to the highest one.
  std::vector<Part> parts;
  // A player who can act stands in a faint light. A shot makes it brighter by this.
  std::optional<f32> light;
  // Another depth for it than the one of the body of this room.
  std::optional<i32> lightDepth;
};

// The body of the player and the mask on it, whose place depends on the frame of this animation.
void addMasked(PlayerPose& pose, const WalkRoom& room, const Player& player, const SpriteDraw& body, MaskPose maskPose, usize frame, f32 side = 1);
// A player who stands still and does something with his hands.
void addStandingLegs(PlayerPose& pose, const WalkRoom& room, const Player& player);
// Runs once and then stays at its last frame.
void play(PlayerPose& pose, const WalkRoom& room, const Player& player, const std::vector<SpriteDraw>& frames, f32 time, MaskPose maskPose, f32 side = 1);
// The telephone calls of the story all have the same speed.
usize callFrame(i32 steps);
void call(PlayerPose& pose, const WalkRoom& room, const Player& player, const std::vector<SpriteDraw>& frames, i32 steps);
// He walks with both hands full.
PlayerPose carrying(const WalkRoom& room, const Player& player, const std::vector<SpriteDraw>& frames);

}
