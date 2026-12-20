#include "WalkSession.hpp"

#include "Angles.hpp"
#include "Palette.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>

namespace oh {
namespace {

// The fastest regular movement is a thrown weapon at 8 pixels per step. Anything above this limit is a jump,
// such as the start of an execution or an enemy standing up beside a wall, and must not slide.
constexpr f32 jumpDistance = 10.0F;

glm::vec2 blendPosition(glm::vec2 from, glm::vec2 to, f32 amount) {
  return glm::distance(from, to) > jumpDistance ? to : glm::mix(from, to, amount);
}

f32 blendDirection(f32 from, f32 to, f32 amount) {
  return to - std::remainder(to - from, 360.0F) * (1 - amount);
}

void blendEnemies(std::vector<EnemyState>& enemies, const std::vector<EnemyState>& previous, f32 amount) {
  // Enemies keep their index. New ones are appended and appear in place.
  const auto count = std::min(enemies.size(), previous.size());
  for (usize index = 0; index < count; ++index) {
    auto& enemy = enemies[index];
    const auto& before = previous[index];
    enemy.position = blendPosition(before.position, enemy.position, amount);
    // A different sprite, such as a fall, starts with its own orientation.
    if (before.sprite() == enemy.sprite()) enemy.direction = blendDirection(before.direction, enemy.direction, amount);
  }
}

void blendWeapons(std::vector<WeaponDrop>& weapons, const std::vector<WeaponDrop>& previous, f32 amount) {
  // Pickups erase weapons and drops append them, but the order stays the same. Skip the erased ones.
  const auto same = [](const WeaponDrop& before, const WeaponDrop& weapon) {
    return before.kind == weapon.kind && before.ammo == weapon.ammo && before.spin == weapon.spin &&
           before.scaleY == weapon.scaleY && glm::distance(before.position, weapon.position) <= jumpDistance;
  };
  auto next = previous.begin();
  for (auto& weapon : weapons) {
    const auto before = std::find_if(next, previous.end(), [&](const WeaponDrop& candidate) { return same(candidate, weapon); });
    if (before == previous.end()) continue;
    weapon.position = glm::mix(before->position, weapon.position, amount);
    weapon.angle = glm::mix(before->angle, weapon.angle, amount);
    next = before + 1;
  }
}

}

WalkSession WalkSession::between(const WalkSession& previous, f32 amount) const {
  auto view = *this;
  view.viewAmount_ = amount;
  if (previous.room_ != room_) return view;
  const auto& effects = state_.effects;
  view.camera_.center += glm::mix(effects.previousShakeOffset, effects.shakeOffset, amount);
  if (amount >= 1) return view;

  view.position_ = blendPosition(previous.position_, position_, amount);
  view.facing_ = blendDirection(previous.facing_, facing_, amount);
  view.strideDirection_ = blendDirection(previous.strideDirection_, strideDirection_, amount);
  view.arrowPhase_ = blendDirection(previous.arrowPhase_, arrowPhase_, amount);
  view.camera_.center += glm::mix(previous.camera_.center - camera_.center, glm::vec2(0), amount);
  for (auto* const list : {&view.state_.effects.particles, &view.state_.effects.stains}) {
    for (auto& effect : *list) effect.position = glm::mix(effect.previous, effect.position, amount);
  }
  for (auto& bullet : view.state_.bullets) bullet.position = glm::mix(bullet.previous, bullet.position, amount);
  for (auto& knife : view.state_.knives) knife.position = glm::mix(knife.previous, knife.position, amount);
  for (auto& drop : view.state_.water) drop.position = glm::mix(drop.previous, drop.position, amount);
  view.camera_.angle = glm::mix(previous.camera_.angle, camera_.angle, amount);
  view.cursorReach_ = glm::mix(previous.cursorReach_, cursorReach_, amount);
  view.cursorLean_ = glm::mix(previous.cursorLean_, cursorLean_, amount);
  view.car_.departureSteps = glm::mix(previous.car_.departureSteps, car_.departureSteps, amount);

  blendEnemies(view.state_.enemies, previous.state_.enemies, amount);
  blendWeapons(view.state_.weapons, previous.state_.weapons, amount);
  const auto doors = std::min(state_.doors.size(), previous.state_.doors.size());
  for (usize index = 0; index < doors; ++index) {
    view.state_.doors[index].angle = glm::mix(previous.state_.doors[index].angle, state_.doors[index].angle, amount);
  }
  for (auto& spot : view.state_.spotlights) spot.position = glm::mix(spot.previous, spot.position, amount);
  if (auto& biker = view.state_.biker) {
    biker->position = blendPosition(biker->previous, biker->position, amount);
    if (biker->cleaver) biker->cleaver->position = blendPosition(biker->cleaver->previous, biker->cleaver->position, amount);
  }
  if (auto& raid = view.state_.phoneRaid) {
    for (auto& person : raid->people) person.position = blendPosition(person.previous, person.position, amount);
    if (raid->intruder) raid->intruder->position = blendPosition(raid->intruder->previous, raid->intruder->position, amount);
  }
  if (auto& raid = view.state_.raid; raid && previous.state_.raid) {
    const auto& before = *previous.state_.raid;
    raid->leader = blendPosition(before.leader, raid->leader, amount);
    raid->beam = blendPosition(before.beam, raid->beam, amount);
    const auto officers = std::min(raid->officers.size(), before.officers.size());
    for (usize index = 0; index < officers; ++index) {
      auto& body = raid->officers[index].body;
      const auto& past = before.officers[index].body;
      body.position = blendPosition(past.position, body.position, amount);
      if (body.knockedOut == past.knockedOut) body.direction = blendDirection(past.direction, body.direction, amount);
    }
  }
  if (auto& van = view.state_.van) {
    van->position = glm::mix(van->previous, van->position, amount);
    van->angle = glm::mix(van->previousAngle, van->angle, amount);
    van->driver = blendPosition(van->previousDriver, van->driver, amount);
    const auto blend = [&](auto& things) {
      for (auto& thing : things) thing.position = glm::mix(thing.previous, thing.position, amount);
    };
    blend(van->bottles);
    blend(van->burning);
    blend(van->leaves);
  }
  if (auto& ward = view.state_.hospital; ward && previous.state_.hospital) {
    const auto& before = *previous.state_.hospital;
    const auto staff = std::min(ward->staff.size(), before.staff.size());
    for (usize index = 0; index < staff; ++index) {
      ward->staff[index].position = blendPosition(before.staff[index].position, ward->staff[index].position, amount);
      ward->staff[index].direction = blendDirection(before.staff[index].direction, ward->staff[index].direction, amount);
    }
    ward->vision.dizziness = glm::mix(before.vision.dizziness, ward->vision.dizziness, amount);
    for (usize index = 0; index < ward->vision.ghosts.size(); ++index) {
      auto& ghost = ward->vision.ghosts[index];
      ghost.offset = glm::mix(before.vision.ghosts[index].offset, ghost.offset, amount);
    }
  }
  if (auto& cleaner = view.state_.cleaner) cleaner->position = blendPosition(cleaner->previous, cleaner->position, amount);
  if (auto& janitors = view.state_.janitors; janitors && janitors->body) janitors->body->position = glm::mix(janitors->body->previous, janitors->body->position, amount);
  if (auto& owner = view.state_.owner) owner->position = blendPosition(owner->previous, owner->position, amount);
  if (auto& hall = view.state_.hall) {
    hall->boss = glm::mix(hall->previousBoss, hall->boss, amount);
    hall->guard.position = blendPosition(hall->guard.previous, hall->guard.position, amount);
    for (auto& panther : hall->panthers) panther.position = blendPosition(panther.previous, panther.position, amount);
    for (auto& knife : hall->knives) knife.position = glm::mix(knife.previous, knife.position, amount);
    if (hall->revolver) hall->revolver->position = glm::mix(hall->revolver->previous, hall->revolver->position, amount);
  }
  if (auto& balcony = view.state_.balcony) {
    if (balcony->photo) balcony->photo->position = glm::mix(balcony->photo->previous, balcony->photo->position, amount);
    if (balcony->photo && balcony->photo->lift > 0) balcony->photo->lift -= 1 - amount;
    if (balcony->revolver) balcony->revolver->position = glm::mix(balcony->revolver->previous, balcony->revolver->position, amount);
  }
  if (auto& producer = view.state_.producer) producer->position = blendPosition(producer->previous, producer->position, amount);
  if (auto& bomb = view.state_.bomb) {
    for (auto* const body : {&bomb->tinker, &bomb->guard}) body->position = glm::mix(body->previous, body->position, amount);
    for (auto& leaf : bomb->leaves) leaf.body.position = glm::mix(leaf.body.previous, leaf.body.position, amount);
  }
  if (view.state_.briefcase && previous.state_.briefcase) {
    auto& item = *view.state_.briefcase;
    const auto& before = *previous.state_.briefcase;
    item.position = blendPosition(before.position, item.position, amount);
    item.angle = glm::mix(before.angle, item.angle, amount);
    item.phase = blendDirection(before.phase, item.phase, amount);
  }
  return view;
}

bool WalkSession::mayAim() const {
  // Nobody plays beside the hospital bed, and the end of the dream is out of the hands of the player.
  return !(room_->hospital && room_->hospital->talk) && !(state_.coma && state_.coma->ends());
}

bool WalkSession::showsCrosshair() const {
  // There is nothing to aim at while somebody speaks, the view is away from the player, or he drives off. The crosshair belongs to him, so it
  // could not even reach all of the picture. The source hides it too, but only during the talks of peaceful rooms.
  return mayAim() && !talking() && !viewAway_ && car_.phase == CarPhase::Parked && !ritualHoldsPlayer() && !(state_.balcony && state_.balcony->holdsPlayer());
}

// The source moves the crosshair at once. It jumped out and came back with the view, and each touch of Shift shook it.
void WalkSession::reachFurther(f32 reach) {
  // As fast as the camera, so the two movements cancel each other on the screen.
  cursorReach_ = glm::mix(cursorReach_, reach, 0.1F);
}

// The source forgets that the view leans to the middle of the room. On one side the crosshair did not reach the edge of the
// picture, and on the other side it left the picture.
void WalkSession::leanCursor(glm::vec2 lean) { cursorLean_ = glm::mix(cursorLean_, lean, 0.1F); }

glm::vec2 WalkSession::cursorOffset(glm::vec2 look) const {
  // objEffector adds the distance of the mouse from the middle of the screen to the player, not to the view.
  // The crosshair therefore runs along with him, and neither the lag nor the tilt of the camera changes the aim.
  return look * cursorReach_ + cursorLean_;
}

glm::mat2 FollowCamera::rotation() const {
  const auto c = gm::cosine(angle);
  const auto s = gm::sine(angle);
  return {c, -s, s, c};
}

glm::vec2 WalkSession::viewPosition(glm::vec2 position, glm::vec2 viewSize) const {
  return camera_.rotation() * (position - camera_.center) + viewSize * 0.5F;
}

std::optional<glm::vec2> WalkSession::aimOffset(std::optional<glm::vec2> look) const {
  if (const auto target = lockedPlace()) return *target - position_;
  return look ? std::optional(cursorOffset(*look)) : std::nullopt;
}

void WalkSession::aimAt(glm::vec2 look) {
  const bool trainLocked = state_.train && state_.train->controlsLocked();
  if (!mayAim() || (state_.hospital && !patientTurns())) return;
  if (dead() || executing() || finishesProducer() || finishesOwner() || shield_ || climb_ || ledgeWalk_ || state_.hatch.opening || (state_.biker && state_.biker->holdsPlayer()) || raidTurnsPlayer() || hiddenByVan() || hiddenInHall() || janitorsHoldAim() || (state_.balcony && state_.balcony->holdsPlayer()) || vomiting() || trainLocked || depositingBriefcase() || car_.phase != CarPhase::Parked) return;
  const auto aim = *aimOffset(look);
  if (glm::length(aim) > 0.5F) facing_ = directionOf(aim);
}

}
