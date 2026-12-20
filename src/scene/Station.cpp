#include "Station.hpp"

#include "Angles.hpp"
#include "EnemyRules.hpp"
#include "Palette.hpp"
#include "PlayerCombat.hpp"
#include "PlayerMovement.hpp"
#include "Texts.hpp"
#include "WalkSession.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>

namespace oh {
namespace {

constexpr i32 alarmLength = 180;
constexpr f32 alarmSpeed = 0.25F;

// The pause of half a second after somebody has spoken.
constexpr i32 silence = 30;

constexpr f32 armSpeed = 0.15F;
// The chief shoots with one hand in the first half of his animation and with the other one in the second half.
constexpr f32 chiefRest = 16;
constexpr f32 chiefRound = 15;
constexpr f32 chiefFrameSpeed = 0.25F;
constexpr i32 chiefReload = 2;

constexpr f32 unlockSpeed = 0.15F;
constexpr f32 strangleSpeed = 0.15F;
constexpr f32 strangleLength = 49;
constexpr f32 grasp = 6;
constexpr i32 painLength = 100;

// The list of weapons that a detector does not notice, from the Step event of objMetalDetector.
bool metal(const PlayerInventory& inventory) {
  switch (inventory.weapon) {
    case WeaponKind::None:
    case WeaponKind::Bat:
    case WeaponKind::Cue:
    case WeaponKind::BrokenCue:
    case WeaponKind::NightStick: return false;
    default: return true;
  }
}

void appendShadowed(std::vector<SpriteDraw>& draws, SpriteDraw pose, glm::vec2 shift) {
  auto shade = pose;
  shade.position += shift;
  shade.color = 0x80000000;
  draws.push_back(std::move(shade));
  draws.push_back(std::move(pose));
}

}

void stepChief(const EnemyEnvironment& world, EnemyState& chief, std::optional<glm::vec2> player, WalkRoomState& state, MissionScore& score) {
  const auto frames = [&](EnemySprite sprite) { return static_cast<f32>(world.room.enemyAssets.art(sprite).frames.size()); };
  if (chief.mode == EnemyMode::Idle) {
    chief.frame = std::fmod(chief.frame + 0.1F, frames(EnemySprite::ChiefTalk));
    return;
  }
  if (chief.mode == EnemyMode::Rise) {
    chief.frame += armSpeed;
    if (chief.frame < frames(EnemySprite::ChiefArm)) return;
    chief.mode = EnemyMode::Patrol;
    chief.frame = chiefRest;
  }
  if (!bleed(chief, state, score)) return;
  if (player && look(world, chief, *player) != Sight::Blocked) {
    chief.mode = EnemyMode::Aim;
    chief.direction = turnToward(chief.direction, directionOf(*player - chief.position), 10);
    chief.frame = chief.frame < chiefRound ? chief.frame + chiefFrameSpeed : 0;
  } else {
    chief.mode = EnemyMode::Patrol;
    chief.frame = std::min(chiefRest, chief.frame + chiefFrameSpeed);
  }
  const bool left = chief.frame >= 2 && chief.frame < 7;
  const bool right = chief.frame >= 10 && chief.frame < chiefRound;
  if (!left && !right) return;
  if (chief.attackReload > 0) {
    --chief.attackReload;
    return;
  }
  chief.attackReload = chiefReload;
  const auto muzzle = chief.position + 27.0F * directionVector(chief.direction + (left ? 20.0F : -20.0F));
  state.bullets.push_back({muzzle, muzzle, muzzle, chief.direction + randomBetween(state.random, -4, 4), 16, true});
  state.sounds.push_back(Sound::SubmachineGun);
}

bool hitPrisoner(const WalkRoom& room, WalkRoomState& state, const CollisionShape& shape, f32 direction) {
  if (!state.prison || state.prison->phase != PrisonerPhase::Standing) return false;
  if (!overlaps(shape, collisionShape(room.prison->prisonerMask, state.prison->prisoner))) return false;
  ++state.prison->bullets;
  state.prison->push = direction;
  addBloodCloud(state.effects, state.prison->prisoner, direction - 170, 1, direction - 170, 0.9F);
  return true;
}

void WalkSession::stepDetectors() {
  const auto shape = collisionShape(room_->playerMask, player_.position);
  for (usize index = 0; index < room_->detectors.size(); ++index) {
    auto& rest = state_.alarms[index];
    if (rest > 0) --rest;
    if (dead() || !metal(player_.inventory) || !overlaps(shape, room_->detectors[index].bounds)) continue;
    if (rest == 0) {
      // All gates share one siren.
      if (!ringing()) state_.sounds.push_back(Sound::Alarm);
      hearShot(*room_, player_.position, state_);
    }
    rest = alarmLength;
  }
}

bool WalkSession::ringing() const {
  return std::ranges::any_of(state_.alarms, [](i32 rest) { return rest > 0; });
}

void WalkSession::stationHolds(SceneHold& hold) const {
  if (!state_.prison) return;
  const auto& prison = *state_.prison;
  using enum PrisonerPhase;
  if (prison.chief == PrisonState::Chief::Speech || prison.unlocking || prison.phase == Excuses || prison.phase == Falling ||
      prison.phase == Confession || prison.phase == Strangled) hold.locked = hold.looks = hold.lit = true;
  if (stranglesPrisoner() || prison.unlocking) hold.turned = hold.keepsFacing = true;
}

bool WalkSession::stranglesPrisoner() const {
  return state_.prison && state_.prison->phase == PrisonerPhase::Strangled;
}

void WalkSession::stepStation() {
  stepDetectors();
  if (!state_.prison) return;
  stepSpeechOfChief();
  auto& prison = *state_.prison;
  if (prison.unlocking) {
    *prison.unlocking += unlockSpeed;
    if (*prison.unlocking >= static_cast<f32>(room_->prison->unlock.size())) prison.unlocking.reset();
  }
  stepPrisoner();
}

void WalkSession::stepSpeechOfChief() {
  auto& prison = *state_.prison;
  if (prison.chief == PrisonState::Chief::Over) return;
  const auto chief = std::ranges::find(state_.enemies, EnemyKind::Chief, &EnemyState::kind);
  if (chief == state_.enemies.end() || !combatTarget(*chief)) {
    prison.chief = PrisonState::Chief::Over;
    return;
  }
  if (prison.chief == PrisonState::Chief::Arrival) {
    if (prison.wait > 0) --prison.wait;
    if (prison.wait > 0 || dead() || executing() || player_.shield) return;
    prison.chief = PrisonState::Chief::Speech;
    prison.wait = silence;
    talk_.sayAsBoss(player_, BossTalk::ChiefOrders, {texts().speeches->chief_orders, Face::Chief});
    return;
  }
  if (talking()) return;
  if (chief->mode == EnemyMode::Idle) {
    chief->mode = EnemyMode::Rise;
    chief->frame = 0;
  }
  if (--prison.wait > 0) return;
  prison.chief = PrisonState::Chief::Over;
  // GMX creates a new player after the speech, so a mask that survives a bullet does it once more.
  player_.wounds = 0;
}

// objPrisoner, objAssassinGround and objAssassinDie.
void WalkSession::stepPrisoner() {
  auto& prison = *state_.prison;
  const auto& art = *room_->prison;
  const auto shape = [&](glm::vec2 shift) { return collisionShape(art.prisonerMask, prison.prisoner + shift); };
  const auto blocked = [&](glm::vec2 shift) {
    return std::ranges::any_of(room_->geometry(state_).obstacles, [&](const CollisionBox& box) { return overlaps(shape(shift), box); });
  };
  const auto fallDown = [&](f32 direction, bool shot) {
    prison.phase = PrisonerPhase::Falling;
    prison.direction = direction;
    prison.speed = 1;
    prison.wasShot = shot;
    prison.wait = painLength;
    player_.attacking = false;
  };
  const auto inside = [&] { return !dead() && player_.position.y < art.cell.y && player_.position.x > art.cell.x; };
  switch (prison.phase) {
    case PrisonerPhase::Pacing:
      if (inside() && !executing() && !prison.unlocking) {
        prison.phase = PrisonerPhase::Excuses;
        prison.wait = silence;
        talk_.say(player_, {texts().speeches->prisoner_excuses, Face::Prisoner});
        break;
      }
      if (prison.speed > 0 && blocked(prison.speed * directionVector(prison.direction))) {
        prison.leftward = !prison.leftward;
        prison.speed = 0;
        prison.frame = 0;
      } else if (prison.speed > 0) {
        prison.prisoner += prison.speed * directionVector(prison.direction);
        prison.frame = std::fmod(prison.frame + 0.1F, static_cast<f32>(art.walk.size()));
      } else if (prison.direction < (prison.leftward ? 180.0F : 360.0F)) {
        prison.direction += 10;
      } else {
        prison.direction = prison.leftward ? 180.0F : 0.0F;
        prison.speed = 0.5F;
      }
      break;
    case PrisonerPhase::Excuses:
      prison.direction = turnToward(prison.direction, directionOf(player_.position - prison.prisoner), 10);
      if (!talking() && --prison.wait <= 0) prison.phase = PrisonerPhase::Standing;
      break;
    case PrisonerPhase::Standing: {
      if (inside()) prison.direction = turnToward(prison.direction, directionOf(player_.position - prison.prisoner), 10);
      if (const auto bullets = std::exchange(prison.bullets, 0); bullets > 0) {
        spillBlood(state_.effects, prison.prisoner, prison.push, {.sprays = 2 * bullets, .drops = 1 + bullets / 2, .clouds = bullets});
        fallDown(prison.push, true);
        break;
      }
      // The source knows only fists and the night stick here, because it expects nothing else. Every other blow would do nothing.
      const bool strikes = player_.attacking && !isGun(player_.inventory.weapon);
      if (!strikes || !overlaps(collisionShape(room_->playerMask, player_.position + 12.0F * directionVector(player_.facing)), shape({0, 0}))) break;
      const auto away = directionOf(prison.prisoner - player_.position);
      shakeCamera(state_.effects, 7);
      state_.sounds.insert(state_.sounds.end(), {Sound::Hit, Sound::Punch});
      spillBlood(state_.effects, prison.prisoner, away);
      fallDown(away, false);
      break;
    }
    case PrisonerPhase::Falling:
      if (prison.speed > 0) {
        const auto step = prison.speed * directionVector(prison.direction);
        if (!blocked(step)) prison.prisoner += step;
        prison.speed = std::max(0.0F, prison.speed - 0.5F);
      }
      if (--prison.wait > 0) break;
      prison.phase = PrisonerPhase::Confession;
      prison.wait = silence;
      talk_.say(player_, prison.wasShot ? Speech{texts().speeches->prisoner_shot, Face::Prisoner} : Speech{texts().speeches->prisoner_beaten, Face::PrisonerHurt});
      break;
    case PrisonerPhase::Confession:
      if (!talking() && --prison.wait <= 0) prison.phase = PrisonerPhase::Lying;
      break;
    case PrisonerPhase::Lying:
      if (dead() || executing() || glm::distance(prison.prisoner, player_.position) >= grasp) break;
      letGoOfWeapon(player_, state_, 1);
      prison.phase = PrisonerPhase::Strangled;
      prison.frame = 0;
      player_.position = prison.prisoner;
      player_.facing = prison.direction;
      player_.velocity = {0, 0};
      player_.attacking = false;
      player_.secondaryHold = 0;
      break;
    case PrisonerPhase::Strangled:
      prison.frame += strangleSpeed;
      if (prison.frame < strangleLength) break;
      prison.phase = PrisonerPhase::Dead;
      for (i32 pixel = 0; pixel < 16 && !placeFree(player_, ground(), player_.position); ++pixel) player_.position -= directionVector(prison.direction);
      break;
    case PrisonerPhase::Dead: break;
  }
}

bool WalkSession::takeKeys() {
  if (!state_.prison || dead()) return false;
  auto& prison = *state_.prison;
  const auto reaches = [&](const CollisionBox& thing) {
    return overlaps(reach(player_, *room_), thing) || overlaps(collisionShape(room_->playerMask, player_.position), thing);
  };
  const bool keys = !prison.keysTaken && reaches(room_->prison->keysBounds);
  const bool files = !prison.filesTaken && prison.filesKnown() && reaches(room_->prison->filesBounds);
  if (!keys && !files) return false;
  if (keys) prison.keysTaken = true;
  else prison.filesTaken = true;
  state_.sounds.push_back(Sound::PickUp);
  return true;
}

// Returns true when the player begins to open the cell.
bool WalkSession::unlockCell() {
  if (!state_.prison || !state_.prison->keysTaken || remainingEnemies() > 0 || executing() || player_.shield) return false;
  const auto index = room_->prison->door;
  auto bounds = room_->doors[index].bounds;
  bounds.bottom += 4;
  if (state_.doors[index].unlocked || !overlaps(collisionShape(room_->playerMask, player_.position), bounds)) return false;
  state_.doors[index].unlocked = true;
  room_->updateGeometry(state_);
  letGoOfWeapon(player_, state_, 1);
  state_.prison->unlocking = 0;
  player_.facing = 90;
  // He steps back, so his hand reaches the lock and not through the bars.
  constexpr glm::vec2 back{0, 5};
  if (placeFree(player_, ground(), player_.position + back)) player_.position += back;
  player_.velocity = {0, 0};
  player_.attacking = false;
  player_.secondaryHold = 0;
  state_.sounds.push_back(Sound::PickUp);
  return true;
}

void WalkSession::appendStationDraws(std::vector<SpriteDraw>& draws) const {
  const auto ticks = static_cast<f32>(state_.effects.ticks);
  for (usize index = 0; index < room_->detectors.size(); ++index) {
    const auto& detector = room_->detectors[index];
    const auto frame = static_cast<usize>(ticks * alarmSpeed) % detector.alarm.size();
    appendShadowed(draws, state_.alarms[index] > 0 ? detector.alarm[frame] : detector.gate, {2, 3});
  }
  if (!state_.prison) return;
  const auto& prison = *state_.prison;
  const auto& art = *room_->prison;
  const auto arrow = [&](glm::vec2 place, f32 rotation) {
    auto sign = art.arrow;
    sign.position = place;
    sign.rotation = rotation;
    draws.push_back(std::move(sign));
  };
  const auto bob = 4 * gm::cosine(ticks * 8);
  if (!prison.keysTaken) {
    appendTreasure(draws, art.keys, ticks * 4);
    arrow(art.keys.position + glm::vec2(0, bob - 12), 0);
  }
  if (!prison.filesTaken && prison.filesKnown()) {
    appendTreasure(draws, art.files, ticks * 4);
    arrow(art.files.position + glm::vec2(0, 12 + bob), 180);
  } else if (!prison.filesTaken) {
    appendShadowed(draws, art.files, {0, 0});
  }
  const auto& door = room_->doors[art.door].draw;
  if (prison.keysTaken && !state_.doors[art.door].unlocked && remainingEnemies() == 0) {
    arrow(door.position + glm::vec2(16, 16 - 3 * gm::cosine(ticks * 8)), 180);
  }

  if (prison.phase == PrisonerPhase::Strangled) return;
  auto body = prison.phase == PrisonerPhase::Dead ? art.dead[prison.wasShot ? 1 : 0] :
              prison.phase < PrisonerPhase::Falling ? art.walk[static_cast<usize>(prison.frame) % art.walk.size()] : prison.wasShot ? art.shot : art.beaten;
  body.position = prison.prisoner;
  body.rotation = prison.direction;
  // Only the dead body has a shadow in the source.
  if (prison.phase == PrisonerPhase::Dead) appendShadowed(draws, std::move(body), {1, 1});
  else draws.push_back(std::move(body));
}

}
