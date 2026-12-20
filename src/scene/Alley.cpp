#include "Alley.hpp"

#include "Angles.hpp"
#include "Blend.hpp"
#include "Mission.hpp"
#include "Player.hpp"
#include "Talk.hpp"
#include "Texts.hpp"
#include "WornMask.hpp"

#include <glm/trigonometric.hpp>

#include <algorithm>
#include <cmath>

namespace oh {

xyz::polymorphic<Scene> AlleyArt::start(WalkRoomState&) const { return makeScene<AlleyScene>(*this); }

void AlleyArt::depths(std::vector<i32>& depths) const {
  depths.push_back(frames.front().depth);
  depths.push_back(vomitFrames.front().depth);
}

bool AlleyScene::cleared(const WalkRoomState& state) const { return encounter && remainingEnemies(state) == 0; }

void AlleyScene::hold(SceneHold& hold, const SceneFacts& facts) const {
  if (facts.player.vomitFrame) hold.locked = hold.keepsFacing = hold.cameraStops = true;
  if (!encounter) return;
  const auto hobo = std::ranges::find(facts.state.enemies, EnemyKind::Hobo, &EnemyState::kind);
  if (hobo != facts.state.enemies.end()) hold.speaker = hobo->position;
  if (encounter->depositing()) hold.keepsFacing = true;
  if (encounter->deposits || encounter->depositing()) hold.locked = hold.blind = hold.viewFixed = hold.enemiesWait = true;
}

void AlleyScene::report(Progress& progress, const WalkRoomState& state) const {
  progress.missionDone = cleared(state);
  progress.objectiveDone = progress.carReady = cleared(state);
  progress.banner = Progress::Banner::Chapter;
  if (encounter) progress.stageClear = cleared(state);
}

std::optional<Music> AlleyScene::music(const WalkRoomState& state) const {
  return encounter && !cleared(state) ? std::optional(Music::Release) : std::nullopt;
}

void AlleyScene::blend(const Scene& previous, f32 amount) {
  arrowPhase_ = blendDirection(dynamic_cast<const AlleyScene&>(previous).arrowPhase_, arrowPhase_, amount);
}

Turn AlleyScene::step(SceneStage stage, const SceneWorld& world) {
  if (stage == SceneStage::Talks) sicken(world);
  if (stage == SceneStage::Use && (world.input.attackHeld || world.input.attackPressed) && deposit(world)) return Turn::Taken;
  if (stage != SceneStage::Surroundings) return Turn::Open;
  arrowPhase_ = std::fmod(arrowPhase_ + 8.0F, 360.0F);
  if (!encounter) return Turn::Open;
  encounter->deposits = encounter->depositing();
  if (encounter->lidFrame() < 3) ++encounter->ticks;
  // A retry does not repeat the way to the dumpster.
  if (encounter->deposits && !encounter->depositing()) world.state.checkpoint = true;
  return Turn::Open;
}

bool AlleyScene::deposit(const SceneWorld& world) {
  if (encounter || !world.player.inventory.briefcase) return false;
  const auto bin = art_->frames.front().position;
  const auto probe = world.player.position + 12.0F * directionVector(world.player.facing);
  // objDumpster checks the player's forward mask from the left side of the opening.
  if (world.player.position.x >= bin.x + 40 || !overlaps(collisionShape(world.room.playerMask, probe), art_->bounds)) {
    return false;
  }

  world.player.inventory = {};
  world.player.velocity = {0, 0};
  world.player.attacking = false;
  world.player.facing = directionOf(bin + glm::vec2(20, 12) - world.player.position);
  encounter.emplace();
  world.state.enemies.push_back(spawnEnemy({EnemyKind::Hobo, {52, 304}, std::nullopt}, world.state.random));
  world.talk.sayAsBoss(world.player, BossTalk::Hobo, {texts().speeches->alley_hobo, Face::Hobo});
  return true;
}

void AlleyScene::sicken(const SceneWorld& world) const {
  constexpr f32 frameSpeed = 0.2F;
  constexpr f32 soundFrame = 25;
  if (world.player.sicknessDelay && --*world.player.sicknessDelay <= 0) {
    world.player.sicknessDelay.reset();
    // A player who already stands at the car gets away with it.
    const auto& car = world.room.car;
    if (!car || !overlaps(collisionShape(world.room.playerMask, world.player.position), car->boardingBounds)) {
      world.player.vomitFrame = 0.0F;
      // objPVomit leaves a new player with empty hands.
      world.player.inventory = {};
    }
  }
  if (!world.player.vomitFrame) return;
  auto& frame = *world.player.vomitFrame;
  if (frame <= soundFrame && frame + frameSpeed > soundFrame) world.state.sounds.push_back(Sound::Vomit);
  frame += frameSpeed;
  if (frame < static_cast<f32>(art_->vomitFrames.size() - 1)) return;
  addVomit(world.state.effects, world.player.position, world.player.facing);
  world.player.vomitFrame.reset();
  world.player.masked = false;
}

void AlleyScene::draw(std::vector<SpriteDraw>& draws, const SceneFacts&) const {
  const auto& pose = art_->frames[encounter ? encounter->lidFrame() : 0];
  auto shadow = pose;
  shadow.position += glm::vec2(2, 3);
  shadow.color = 0x80000000;
  draws.push_back(std::move(shadow));
  draws.push_back(pose);
  if (!encounter) {
    auto arrow = art_->arrow;
    arrow.position.y += 3.0F * std::cos(glm::radians(arrowPhase_));
    draws.push_back(std::move(arrow));
  }
}

std::optional<PlayerPose> AlleyScene::playerPose(const SceneFacts& facts) const {
  const auto& player = facts.player;
  PlayerPose pose;
  if (encounter && encounter->depositing()) {
    play(pose, facts.room, player, art_->depositFrames, static_cast<f32>(1 + encounter->ticks / 2), MaskPose::Walk);
    return pose;
  }
  if (!player.vomitFrame) return std::nullopt;
  const auto frame = static_cast<usize>(*player.vomitFrame);
  pose.parts.push_back({.sprite = &art_->vomitFrames[std::min(frame, art_->vomitFrames.size() - 1)], .direction = player.facing});
  if (*player.vomitFrame >= 3 || !player.masked) return pose;
  // The player pulls the mask off with the frames of putting it on in reverse.
  pose.parts.push_back({.sprite = &maskCovers(player, facts.room).at(static_cast<usize>(3 - *player.vomitFrame)), .direction = player.facing,
                        .depth = art_->vomitFrames.front().depth, .shadow = std::nullopt});
  return pose;
}

}
