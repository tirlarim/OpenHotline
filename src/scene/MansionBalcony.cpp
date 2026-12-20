#include "Mansion.hpp"

#include "Angles.hpp"
#include "Blend.hpp"
#include "Effects.hpp"
#include "Hud.hpp"
#include "Player.hpp"
#include "PlayerView.hpp"
#include "Talk.hpp"
#include "Texts.hpp"
#include "WalkRoom.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>

namespace oh {
namespace {

// The player enters the room of the old man here and walks to a place in front of him.
constexpr f32 roomLine = 224;
constexpr glm::vec2 audience{240, 144};
constexpr glm::vec2 railing{224, 28};
constexpr f32 animationSpeed = 0.15F;
constexpr f32 shotFrame = 9;
constexpr f32 throwFrame = 16;
constexpr f32 lastSmokeFrame = 7.7F;
constexpr i32 musicFade = 60;

// One pixel in both directions until he is there, so he walks diagonally at first.
glm::vec2 stepToward(glm::vec2 from, glm::vec2 to) {
  return glm::clamp(to - from, -1.0F, 1.0F);
}

}

xyz::polymorphic<Scene> BalconyArt::start(WalkRoomState&) const { return makeScene<BalconyScene>(*this); }

void BalconyArt::depths(std::vector<i32>& depths) const {
  for (const auto* picture : {&talk.front(), &smoke.front(), &photo.front().front()}) depths.push_back(picture->depth);
}

void BalconyScene::hold(SceneHold& hold, const SceneFacts&) const {
  hold.speaker = art_->oldMan;
  hold.storyHud = hold.lit = hold.noCombat = true;
  if (balcony.phase == BalconyPhase::Railing && balcony.wait > 0) hold.musicVolume = static_cast<f32>(balcony.wait) / musicFade;
  if (!balcony.holdsPlayer()) return;
  hold.cursor = CursorAction::None;
  hold.locked = hold.looks = hold.safe = true;
  hold.turned = hold.keepsFacing = hold.hidesCrosshair = true;
}

void BalconyScene::report(Progress& progress, const WalkRoomState&) const {
  progress.stageClear = false;
  progress.shutsElevators = true;
  // The old man is dead and the photograph has flown away.
  progress.credits = balcony.over();
}

void BalconyScene::blend(const Scene&, f32 amount) {
  if (auto& photo = balcony.photo) {
    photo->position = glm::mix(photo->previous, photo->position, amount);
    if (photo->lift > 0) photo->lift -= 1 - amount;
  }
  if (balcony.revolver) balcony.revolver->position = glm::mix(balcony.revolver->previous, balcony.revolver->position, amount);
}

std::optional<Music> BalconyScene::music(const WalkRoomState&) const {
  const bool changes = balcony.phase > BalconyPhase::Railing || (balcony.phase == BalconyPhase::Railing && balcony.wait == 0);
  return changes ? std::optional(Music::ElectricDreams) : std::nullopt;
}

Turn BalconyScene::step(SceneStage stage, const SceneWorld& world) {
  if (stage == SceneStage::Walk) walk(world);
  if (stage == SceneStage::Finale) act(world);
  if (stage != SceneStage::Camera || !balcony.photo) return Turn::Open;
  // The view leaves the player and goes with the photograph. In the source the player holds it back, and the photograph
  // flies out of the picture.
  follow(world.view, world.room, balcony.photo->position, 0.2F);
  return Turn::Taken;
}

void BalconyScene::walk(const SceneWorld& world) {
  const bool leaves = balcony.phase == BalconyPhase::Railing;
  if (balcony.phase != BalconyPhase::Approach && (!leaves || balcony.wait > 0)) return;
  world.script.emplace();
  const auto step = stepToward(world.player.position, leaves ? railing : audience);
  if (glm::length(step) > 0) {
    world.player.facing = directionOf(step);
    *world.script = {step, 0.25F};
    return;
  }
  if (leaves) {
    balcony.phase = BalconyPhase::Mask;
    balcony.wait = 20;
    return;
  }
  world.player.facing = directionOf(art_->oldMan - world.player.position);
  balcony.phase = BalconyPhase::Talk;
  balcony.wait = 100;
  world.talk.say(world.player, {texts().speeches->old_man, Face::OldMan});
}

void BalconyScene::act(const SceneWorld& world) {
  const auto& art = *art_;
  const auto passes = [&](f32 before, f32 frame) { return before < frame && balcony.frame >= frame; };
  if (balcony.revolver) slideRevolver(*balcony.revolver, world.room, world.state);
  if (balcony.death) *balcony.death = std::min(static_cast<f32>(art.death.size() - 2), *balcony.death + 0.5F);
  if (balcony.bullet) flyBullet(world);
  for (auto& cloud : balcony.smoke) {
    if (cloud) *cloud += animationSpeed;
  }
  flyPhoto(world);

  switch (balcony.phase) {
    case BalconyPhase::Entry:
      if (world.player.death || world.player.position.y >= roomLine) break;
      world.player.velocity = {0, 0};
      world.player.attacking = false;
      world.player.secondaryHold = 0;
      world.player.lock.reset();
      balcony.phase = BalconyPhase::Approach;
      break;
    case BalconyPhase::Approach: break;
    case BalconyPhase::Talk:
      if (world.talk.talking()) {
        balcony.talkFrame = std::fmod(balcony.talkFrame + 0.1F, static_cast<f32>(art.talk.size()));
      } else if (balcony.wait > 0) {
        --balcony.wait;
      } else {
        balcony.phase = BalconyPhase::Aim;
        balcony.frame = 0;
      }
      break;
    case BalconyPhase::Aim: {
      const auto before = balcony.frame;
      balcony.frame += animationSpeed;
      if (passes(before, shotFrame)) {
        balcony.bullet = world.player.position + 24.0F * directionVector(world.player.facing);
        world.state.sounds.push_back(Sound::Magnum);
      }
      if (balcony.frame < static_cast<f32>(art.shot.size() - 1)) break;
      const auto hand = world.player.position + glm::vec2(5, 5);
      balcony.revolver = Revolver{.position = hand, .previous = hand, .direction = -45, .angle = std::uniform_real_distribution<f32>(0, 360)(world.state.effects.random), .spin = 1};
      world.player.inventory = {};
      balcony.phase = BalconyPhase::Railing;
      balcony.wait = musicFade;
      balcony.frame = 0;
      break;
    }
    case BalconyPhase::Railing:
      // The music changes when this is over.
      if (balcony.wait > 0) --balcony.wait;
      break;
    case BalconyPhase::Mask: {
      if (balcony.wait > 0) {
        --balcony.wait;
        break;
      }
      world.player.masked = false;
      balcony.frame += animationSpeed;
      if (balcony.frame > throwFrame && !balcony.maskThrown) {
        balcony.maskThrown = true;
        throwMask(world.state.effects, world.player.position - glm::vec2(12, 0), world.player.mask);
      }
      if (balcony.frame < static_cast<f32>(art.throwMask.size() - 1)) break;
      balcony.phase = BalconyPhase::Smoke;
      balcony.wait = 30;
      balcony.frame = 0;
      break;
    }
    case BalconyPhase::Smoke: {
      if (balcony.wait > 0) {
        --balcony.wait;
        break;
      }
      const auto before = balcony.frame;
      balcony.frame = std::min(static_cast<f32>(art.ending.size() - 1), balcony.frame + animationSpeed);
      if (passes(before, 13)) world.state.sounds.push_back(Sound::Lighter);
      if (passes(before, 52)) balcony.smoke[0] = 0;
      if (passes(before, 92)) balcony.smoke[1] = 0;
      if (passes(before, 122)) {
        const auto pocket = world.player.position - glm::vec2(7, 13);
        balcony.photo = BalconyState::Photo{.position = pocket, .previous = pocket};
      }
      break;
    }
  }
}

void BalconyScene::flyBullet(const SceneWorld& world) {
  const auto& art = *art_;
  *balcony.bullet += 12.0F * directionVector(world.player.facing);
  if (!overlaps(collisionShape(art.mask, art.oldMan), collisionShape(world.room.enemyAssets.bulletMask, *balcony.bullet, world.player.facing))) return;
  balcony.bullet.reset();
  balcony.death = 0;
  squirtBlood(world.state.effects, art.oldMan + glm::vec2(5, -8), 60, 10, 8);
  for (const f32 turn : {-25.0F, 0.0F, 25.0F}) addBloodCloud(world.state.effects, art.oldMan - glm::vec2(4, 8), 60 + turn, 1.5F, 60 + turn, 1.1F);
}

// A photograph flies away over the city.
void BalconyScene::flyPhoto(const SceneWorld& world) {
  if (!balcony.photo) return;
  auto& photo = *balcony.photo;
  photo.previous = photo.position;
  ++photo.steps;
  photo.direction += 2 * std::cos(glm::radians(photo.turn));
  photo.turn += 2;
  photo.position += 1.5F * directionVector(photo.direction);
  // It rises faster than the view while the picture fades.
  if (balcony.over()) ++photo.lift;
  photo.frame += animationSpeed;
  const auto& flips = art_->photo;
  if (photo.frame < static_cast<f32>(flips[photo.flip].size())) return;
  photo.frame = 0;
  photo.flip = std::uniform_int_distribution<usize>(0, flips.size() - 1)(world.state.effects.random);
}

// In front of the old man and at the railing.
std::optional<PlayerPose> BalconyScene::playerPose(const SceneFacts& facts) const {
  if (balcony.wait > 0) return std::nullopt;
  const auto& art = *art_;
  const auto frame = static_cast<usize>(balcony.frame);
  const auto at = [&](const std::vector<SpriteDraw>& frames) -> const SpriteDraw& { return frames[std::min(frame, frames.size() - 1)]; };
  if (balcony.phase != BalconyPhase::Aim && balcony.phase != BalconyPhase::Mask && balcony.phase != BalconyPhase::Smoke) return std::nullopt;
  PlayerPose pose{.parts = {}, .light = facts.player.muzzleLight, .lightDepth = std::nullopt};
  addStandingLegs(pose, facts.room, facts.player);
  if (balcony.phase == BalconyPhase::Aim) {
    addMasked(pose, facts.room, facts.player, at(art.shot), MaskPose::Walk, frame);
    return pose;
  }
  if (balcony.phase == BalconyPhase::Smoke) {
    pose.parts.push_back({.sprite = &at(art.ending), .direction = facts.player.facing});
    return pose;
  }
  pose.parts.push_back({.sprite = &at(art.throwMask), .direction = facts.player.facing});
  if (balcony.maskThrown) return pose;
  // First it is on his head, and then in his hand.
  const bool worn = frame < 3;
  pose.parts.push_back({.sprite = &(worn ? facts.room.masks : art.masks).at(static_cast<usize>(facts.player.mask)), .direction = facts.player.facing,
                        .place = facts.player.position + (worn ? 0.0F : frame == 3 ? 4.0F : frame == 4 ? 6.0F : 7.0F) * directionVector(facts.player.facing),
                        .head = worn ? maskOffset(MaskPose::Walk, frame) : glm::vec2(0), .shadow = std::nullopt});
  return pose;
}

void BalconyScene::draw(std::vector<SpriteDraw>& draws, const SceneFacts& facts) const {
  const auto& art = *art_;
  const auto shaded = [&](SpriteDraw pose, glm::vec2 position, f32 rotation) {
    pose.position = position;
    pose.rotation = rotation;
    auto shade = pose;
    shade.position += glm::vec2(1, 1);
    shade.color = 0x80000000;
    draws.push_back(std::move(shade));
    draws.push_back(std::move(pose));
  };
  draws.push_back(balcony.death ? art.death[static_cast<usize>(*balcony.death)] : art.talk[static_cast<usize>(balcony.talkFrame)]);
  if (balcony.bullet) {
    auto bullet = facts.room.bullet.front();
    bullet.position = *balcony.bullet;
    bullet.rotation = facts.player.facing;
    draws.push_back(std::move(bullet));
  }
  if (balcony.revolver) shaded(facts.room.lastGun->gun, balcony.revolver->position, balcony.revolver->angle);
  for (usize index = 0; index < balcony.smoke.size(); ++index) {
    const auto& cloud = balcony.smoke[index];
    if (!cloud || *cloud > lastSmokeFrame) continue;
    shaded(art.smoke[static_cast<usize>(*cloud)], facts.player.position + (index == 0 ? 8.0F : 12.0F) * directionVector(facts.player.facing), facts.player.facing);
  }
  if (balcony.photo) {
    auto photo = art.photo[balcony.photo->flip][static_cast<usize>(balcony.photo->frame)];
    photo.position = balcony.photo->position - glm::vec2(0, balcony.photo->lift);
    draws.push_back(std::move(photo));
  }
}

}
