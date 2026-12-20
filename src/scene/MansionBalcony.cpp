#include "Mansion.hpp"

#include "Angles.hpp"
#include "Texts.hpp"
#include "WalkSession.hpp"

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

std::optional<WalkSession::ScriptedStep> WalkSession::balconyStep() {
  if (!state_.balcony) return std::nullopt;
  auto& balcony = *state_.balcony;
  const bool leaves = balcony.phase == BalconyPhase::Railing;
  if (balcony.phase != BalconyPhase::Approach && (!leaves || balcony.wait > 0)) return std::nullopt;
  const auto step = stepToward(player_.position, leaves ? railing : audience);
  if (glm::length(step) > 0) {
    player_.facing = directionOf(step);
    return ScriptedStep{step, 0.25F};
  }
  if (leaves) {
    balcony.phase = BalconyPhase::Mask;
    balcony.wait = 20;
    return ScriptedStep{};
  }
  player_.facing = directionOf(room_->balcony->oldMan - player_.position);
  balcony.phase = BalconyPhase::Talk;
  balcony.wait = 100;
  say({texts().speeches->old_man, Face::OldMan});
  return ScriptedStep{};
}

void WalkSession::balconyHolds(SceneHold& hold) const {
  if (!state_.balcony) return;
  hold.storyHud = hold.lit = hold.noCombat = true;
  if (!state_.balcony->holdsPlayer()) return;
  hold.locked = hold.looks = hold.safe = true;
  hold.turned = hold.keepsFacing = hold.hidesCrosshair = true;
}

void WalkSession::stepBalcony() {
  if (!state_.balcony) return;
  auto& balcony = *state_.balcony;
  const auto& art = *room_->balcony;
  const auto passes = [&](f32 before, f32 frame) { return before < frame && balcony.frame >= frame; };
  if (balcony.revolver) slideRevolver(*balcony.revolver);
  if (balcony.death) *balcony.death = std::min(static_cast<f32>(art.death.size() - 2), *balcony.death + 0.5F);
  if (balcony.bullet) {
    *balcony.bullet += 12.0F * directionVector(player_.facing);
    if (overlaps(collisionShape(art.mask, art.oldMan), collisionShape(room_->enemyAssets.bulletMask, *balcony.bullet, player_.facing))) {
      balcony.bullet.reset();
      balcony.death = 0;
      squirtBlood(state_.effects, art.oldMan + glm::vec2(5, -8), 60, 10, 8);
      for (const f32 turn : {-25.0F, 0.0F, 25.0F}) addBloodCloud(state_.effects, art.oldMan - glm::vec2(4, 8), 60 + turn, 1.5F, 60 + turn, 1.1F);
    }
  }
  for (auto& cloud : balcony.smoke) {
    if (cloud) *cloud += animationSpeed;
  }
  stepPhoto();

  switch (balcony.phase) {
    case BalconyPhase::Entry:
      if (dead() || player_.position.y >= roomLine) break;
      player_.velocity = {0, 0};
      player_.attacking = false;
      player_.secondaryHold = 0;
      player_.lock.reset();
      balcony.phase = BalconyPhase::Approach;
      break;
    case BalconyPhase::Approach: break;
    case BalconyPhase::Talk:
      if (talking()) {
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
        balcony.bullet = player_.position + 24.0F * directionVector(player_.facing);
        state_.sounds.push_back(Sound::Magnum);
      }
      if (balcony.frame < static_cast<f32>(art.shot.size() - 1)) break;
      const auto hand = player_.position + glm::vec2(5, 5);
      balcony.revolver = Revolver{.position = hand, .previous = hand, .direction = -45, .angle = randomAngle(), .spin = 1};
      player_.inventory = {};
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
      removeMask();
      balcony.frame += animationSpeed;
      if (balcony.frame > throwFrame && !balcony.maskThrown) {
        balcony.maskThrown = true;
        throwMask(state_.effects, player_.position - glm::vec2(12, 0), player_.mask);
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
      if (passes(before, 13)) state_.sounds.push_back(Sound::Lighter);
      if (passes(before, 52)) balcony.smoke[0] = 0;
      if (passes(before, 92)) balcony.smoke[1] = 0;
      if (passes(before, 122)) {
        const auto pocket = player_.position - glm::vec2(7, 13);
        balcony.photo = BalconyState::Photo{.position = pocket, .previous = pocket};
      }
      break;
    }
  }
}

f32 WalkSession::randomAngle() {
  return std::uniform_real_distribution<f32>(0, 360)(state_.effects.random);
}

// A photograph flies away over the city.
void WalkSession::stepPhoto() {
  if (!state_.balcony->photo) return;
  auto& photo = *state_.balcony->photo;
  photo.previous = photo.position;
  ++photo.steps;
  photo.direction += 2 * std::cos(glm::radians(photo.turn));
  photo.turn += 2;
  photo.position += 1.5F * directionVector(photo.direction);
  // It rises faster than the view while the picture fades.
  if (state_.balcony->over()) ++photo.lift;
  photo.frame += animationSpeed;
  const auto& flips = room_->balcony->photo;
  if (photo.frame < static_cast<f32>(flips[photo.flip].size())) return;
  photo.frame = 0;
  photo.flip = std::uniform_int_distribution<usize>(0, flips.size() - 1)(state_.effects.random);
}

// The view leaves the player and goes with the photograph. In the source the player holds it back, and the photograph
// flies out of the picture.
bool WalkSession::followPhoto() {
  if (!state_.balcony || !state_.balcony->photo) return false;
  const auto place = state_.balcony->photo->position;
  const auto offset = place - glm::vec2(room_->scenery.camera.width, room_->scenery.camera.height) * 0.5F;
  view_.camera.center = glm::mix(view_.camera.center, place, 0.2F);
  view_.camera.angle = glm::length(offset) * std::sin(2 * std::atan2(offset.y, offset.x)) / 160;
  return true;
}

f32 WalkSession::balconyVolume() const {
  if (!state_.balcony || state_.balcony->phase != BalconyPhase::Railing || state_.balcony->wait == 0) return 1;
  return static_cast<f32>(state_.balcony->wait) / musicFade;
}

// The pictures of the player in front of the old man and at the railing. Returns false while he only walks.
bool WalkSession::addBalconyPose(PlayerPose& pose) const {
  if (!state_.balcony || state_.balcony->wait > 0) return false;
  const auto& balcony = *state_.balcony;
  const auto& art = *room_->balcony;
  const auto frame = static_cast<usize>(balcony.frame);
  const auto at = [&](const std::vector<SpriteDraw>& frames) -> const SpriteDraw& { return frames[std::min(frame, frames.size() - 1)]; };
  if (balcony.phase != BalconyPhase::Aim && balcony.phase != BalconyPhase::Mask && balcony.phase != BalconyPhase::Smoke) return false;
  addStandingLegs(pose);
  if (balcony.phase == BalconyPhase::Aim) {
    addMasked(pose, at(art.shot), MaskPose::Walk, frame);
    return true;
  }
  if (balcony.phase == BalconyPhase::Smoke) {
    pose.parts.push_back({.sprite = &at(art.ending), .direction = player_.facing});
    return true;
  }
  pose.parts.push_back({.sprite = &at(art.throwMask), .direction = player_.facing});
  if (balcony.maskThrown) return true;
  // First it is on his head, and then in his hand.
  const bool worn = frame < 3;
  pose.parts.push_back({.sprite = &(worn ? room_->masks : art.masks).at(static_cast<usize>(player_.mask)), .direction = player_.facing,
                        .place = player_.position + (worn ? 0.0F : frame == 3 ? 4.0F : frame == 4 ? 6.0F : 7.0F) * directionVector(player_.facing),
                        .head = worn ? maskOffset(MaskPose::Walk, frame) : glm::vec2(0), .shadow = std::nullopt});
  return true;
}

void WalkSession::appendBalconyDraws(std::vector<SpriteDraw>& draws) const {
  if (!state_.balcony) return;
  const auto& balcony = *state_.balcony;
  const auto& art = *room_->balcony;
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
    auto bullet = room_->bullet.front();
    bullet.position = *balcony.bullet;
    bullet.rotation = player_.facing;
    draws.push_back(std::move(bullet));
  }
  if (balcony.revolver) shaded(room_->lastGun->gun, balcony.revolver->position, balcony.revolver->angle);
  for (usize index = 0; index < balcony.smoke.size(); ++index) {
    const auto& cloud = balcony.smoke[index];
    if (!cloud || *cloud > lastSmokeFrame) continue;
    shaded(art.smoke[static_cast<usize>(*cloud)], player_.position + (index == 0 ? 8.0F : 12.0F) * directionVector(player_.facing), player_.facing);
  }
  if (balcony.photo) {
    auto photo = art.photo[balcony.photo->flip][static_cast<usize>(balcony.photo->frame)];
    photo.position = balcony.photo->position - glm::vec2(0, balcony.photo->lift);
    draws.push_back(std::move(photo));
  }
}

}
