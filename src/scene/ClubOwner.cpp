#include "ClubOwner.hpp"

#include "Angles.hpp"
#include "EnemyRules.hpp"
#include "PlayerCombat.hpp"
#include "PlayerMovement.hpp"
#include "Texts.hpp"
#include "WalkSession.hpp"

#include <glm/geometric.hpp>

#include <algorithm>
#include <array>
#include <cmath>

namespace oh {
namespace {

// The player has come through the door of the office.
constexpr CollisionBox office{424, 0, 608, 96};
constexpr i32 pauseBeforeTalk = 20;
constexpr f32 talkSpeed = 0.2F;
constexpr f32 fallSpeed = 0.125F;
// He steps back before this frame and begs in the last ones.
constexpr f32 stumbles = 6;
constexpr f32 stepBack = 0.5F;
constexpr f32 lies = 15;
constexpr f32 begs = 12;
constexpr f32 begsAgain = 15.25F;
// The player kneels on his chest, which is this far from his feet.
constexpr f32 chest = 14;
constexpr f32 finishDistance = 12;

constexpr f32 finishSpeed = 0.15F;
constexpr f32 finishFrames = 82;
// The blows of objPKillOwner: how much blood flies, and nothing at first. The last one ends the mission.
struct Blow {
  f32 frame;
  i32 squirts;
  i32 clouds;
};
constexpr std::array blows{Blow{2.5F, 0, 0}, Blow{7.5F, 0, 0}, Blow{12.5F, 0, 0}, Blow{17.5F, 0, 0}, Blow{22.5F, 0, 0}, Blow{27.5F, 2, 4}, Blow{32.5F, 2, 4},
                           Blow{37.5F, 2, 4}, Blow{45.5F, 4, 6}, Blow{52.5F, 4, 6}, Blow{59.5F, 4, 6}, Blow{71.5F, 8, 12}};
constexpr f32 glassesFly = 7.5F;

f32 random(EffectState& effects, f32 minimum, f32 maximum) {
  return std::uniform_real_distribution<f32>(minimum, maximum)(effects.random);
}

void bleedFace(EffectState& effects, glm::vec2 face, const Blow& blow) {
  const auto near = [&] { return face + glm::vec2(random(effects, -1, 1), random(effects, -1, 1)); };
  for (i32 index = 0; index < blow.squirts; ++index) sprayWound(effects, near(), random(effects, 0, 360));
  for (i32 index = 0; index < blow.clouds; ++index) {
    const auto away = random(effects, 0, 360);
    addBloodCloud(effects, near(), away, random(effects, 0, 3), away, random(effects, 0.5F, 0.8F));
  }
}

}

void WalkSession::ownerHolds(SceneHold& hold) const {
  if (!state_.owner) return;
  if (state_.owner->holdsPlayer()) hold.locked = hold.looks = hold.safe = hold.storyHud = hold.lit = true;
  if (finishesOwner()) hold.locked = hold.pinned = hold.safe = hold.turned = hold.keepsFacing = true;
}

bool WalkSession::finishesOwner() const {
  return state_.owner && state_.owner->phase == ClubOwnerPhase::Finish;
}

// The source opens these doors without a sign, and also destroys the banner for the clear stage.
void WalkSession::openOffice() {
  if (remainingEnemies() > 0 || player_.shield) return;
  bool opens = false;
  for (usize index = 0; index < state_.doors.size(); ++index) {
    if (!state_.doors[index].locked(room_->doors[index])) continue;
    state_.doors[index].unlocked = opens = true;
  }
  if (opens) room_->updateGeometry(state_);
}

void WalkSession::stepClubOwner() {
  if (!state_.owner) return;
  auto& owner = *state_.owner;
  owner.previous = owner.position;
  if (dead()) return;
  const auto turnToPlayer = [&] { owner.direction = turnToward(owner.direction, directionOf(player_.position - owner.position), 10); };
  const auto beg = [&] { owner.frame = owner.frame < begsAgain ? owner.frame + fallSpeed : begs; };
  switch (owner.phase) {
    case ClubOwnerPhase::Waiting:
      openOffice();
      if (executing() || player_.shield || player_.position.y >= office.bottom || player_.position.x <= office.left || player_.position.x >= office.right) break;
      owner.phase = ClubOwnerPhase::Notice;
      owner.wait = pauseBeforeTalk;
      player_.velocity = {0, 0};
      player_.attacking = false;
      player_.secondaryHold = 0;
      player_.lock.reset();
      break;
    case ClubOwnerPhase::Notice:
      turnToPlayer();
      if (--owner.wait > 0) break;
      talk_.say(player_, {texts().speeches->club_owner_denies, Face::ClubOwner});
      owner.phase = ClubOwnerPhase::Talk;
      owner.frame = 0;
      break;
    case ClubOwnerPhase::Talk:
      owner.frame += talkSpeed;
      if (talking()) break;
      owner.phase = ClubOwnerPhase::Fall;
      owner.frame = 0;
      break;
    case ClubOwnerPhase::Fall:
      owner.frame += fallSpeed;
      if (owner.frame < stumbles) {
        owner.position.y -= stepBack;
        turnToPlayer();
      }
      if (owner.frame < lies) break;
      talk_.say(player_, {texts().speeches->club_owner_pleads, Face::ClubOwnerScared});
      owner.phase = ClubOwnerPhase::Plea;
      break;
    case ClubOwnerPhase::Plea:
      beg();
      if (!talking()) owner.phase = ClubOwnerPhase::Begging;
      break;
    case ClubOwnerPhase::Begging: {
      beg();
      // The source takes the wrong coordinate for the height of this place, and the angle of the room for the last picture.
      // The man would turn around while the player grabs him.
      const auto place = owner.position - chest * directionVector(owner.direction);
      if (glm::distance(place, player_.position) >= finishDistance) break;
      if (player_.inventory.weapon != WeaponKind::None) letGoOfWeapon(player_, state_, 1);
      owner.phase = ClubOwnerPhase::Finish;
      owner.frame = 0;
      player_.position = owner.position;
      player_.facing = owner.direction - 180;
      player_.velocity = {0, 0};
      player_.attacking = false;
      player_.secondaryHold = 0;
      player_.wounds = 0;
      break;
    }
    case ClubOwnerPhase::Finish: finishOwner(); break;
    case ClubOwnerPhase::Dead: break;
  }
}

void WalkSession::finishOwner() {
  auto& owner = *state_.owner;
  auto& effects = state_.effects;
  const auto before = std::exchange(owner.frame, owner.frame + finishSpeed);
  const auto passes = [&](f32 frame) { return before < frame && owner.frame >= frame; };
  for (const auto& blow : blows) {
    if (!passes(blow.frame)) continue;
    if (blow.squirts == 0) {
      state_.sounds.push_back(random(effects, 0, 1) < 0.5F ? Sound::DoorHit : Sound::Punch);
      continue;
    }
    state_.sounds.insert(state_.sounds.end(), {Sound::Hit, Sound::Punch});
    shakeCamera(effects, 5);
    bleedFace(effects, owner.position + 21.0F * directionVector(player_.facing), blow);
    if (&blow == &blows.back()) completeMission();
  }
  if (passes(glassesFly)) dropGlasses(effects, owner.position + 34.0F * directionVector(player_.facing - 8), player_.facing - random(effects, 70, 110));
  if (owner.frame < finishFrames) return;

  addBloodPool(effects, owner.position + 24.0F * directionVector(player_.facing));
  score_.record(CombatAward::WeaponExecution, owner.position, exposureFactor(state_));
  owner.phase = ClubOwnerPhase::Dead;
  player_.reload = 30;
  for (i32 pixel = 0; pixel < 16 && !placeFree(player_, ground(), player_.position); ++pixel) player_.position -= directionVector(player_.facing);
}

void WalkSession::appendClubOwnerDraws(std::vector<SpriteDraw>& draws) const {
  if (!state_.owner) return;
  const auto& owner = *state_.owner;
  const auto& art = *room_->owner;
  const auto append = [&](SpriteDraw pose, f32 rotation) {
    pose.position = owner.position;
    pose.rotation = rotation;
    auto shade = pose;
    shade.position += glm::vec2(1, 1);
    shade.color = 0x80000000;
    draws.push_back(std::move(shade));
    draws.push_back(std::move(pose));
  };
  switch (owner.phase) {
    case ClubOwnerPhase::Waiting:
    case ClubOwnerPhase::Notice: append(art.fall.front(), owner.direction); break;
    case ClubOwnerPhase::Talk: append(art.talk[static_cast<usize>(owner.frame) % art.talk.size()], owner.direction); break;
    case ClubOwnerPhase::Fall:
    case ClubOwnerPhase::Plea:
    case ClubOwnerPhase::Begging: append(art.fall[std::min(static_cast<usize>(owner.frame), art.fall.size() - 1)], owner.direction); break;
    // The player is in this picture, so it belongs to his pose.
    case ClubOwnerPhase::Finish: break;
    case ClubOwnerPhase::Dead: append(art.corpse, owner.direction - 180); break;
  }
}

}
