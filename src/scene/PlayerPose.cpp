#include "PlayerPose.hpp"

#include "Player.hpp"
#include "WalkRoom.hpp"

#include <algorithm>

namespace oh {

void addMasked(PlayerPose& pose, const WalkRoom& room, const Player& player, const SpriteDraw& body, MaskPose maskPose, usize frame, f32 side) {
  pose.parts.push_back({.sprite = &body, .direction = player.facing, .side = side});
  if (!player.masked) return;
  pose.parts.push_back({.sprite = &room.masks.at(static_cast<usize>(player.mask)), .direction = player.facing, .side = side, .head = maskOffset(maskPose, frame),
                        .depth = body.depth, .shadow = PlayerPose::maskShadow});
}

void addStandingLegs(PlayerPose& pose, const WalkRoom& room, const Player& player) {
  pose.parts.push_back({.sprite = &room.legs.front(), .direction = player.strideDirection});
}

void play(PlayerPose& pose, const WalkRoom& room, const Player& player, const std::vector<SpriteDraw>& frames, f32 time, MaskPose maskPose, f32 side) {
  const auto frame = std::min(static_cast<usize>(time), frames.size() - 1);
  addMasked(pose, room, player, frames[frame], maskPose, frame, side);
}

usize callFrame(i32 steps) { return static_cast<usize>(static_cast<f32>(steps) * 0.15F); }

void call(PlayerPose& pose, const WalkRoom& room, const Player& player, const std::vector<SpriteDraw>& frames, i32 steps) {
  addStandingLegs(pose, room, player);
  play(pose, room, player, frames, static_cast<f32>(callFrame(steps)), MaskPose::Walk, player.scaleY);
}

PlayerPose carrying(const WalkRoom& room, const Player& player, const std::vector<SpriteDraw>& frames) {
  PlayerPose pose{.parts = {}, .light = player.muzzleLight, .lightDepth = std::nullopt};
  pose.parts.push_back({.sprite = &room.legs[static_cast<usize>(player.stride)], .direction = player.strideDirection});
  const auto frame = static_cast<usize>(player.stride * 0.5F) % frames.size();
  addMasked(pose, room, player, frames[frame], MaskPose::Walk, frame, player.scaleY);
  return pose;
}

}
