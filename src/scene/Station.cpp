#include "Station.hpp"
#include "Angles.hpp"
#include "EnemyRules.hpp"
#include "Mission.hpp"
#include "Palette.hpp"
#include "Player.hpp"
#include "PlayerCombat.hpp"
#include "PlayerMovement.hpp"
#include "SpriteDraws.hpp"
#include "Talk.hpp"
#include "Texts.hpp"
#include <glm/geometric.hpp>
#include <algorithm>
#include <cmath>

namespace oh {
namespace {

constexpr i32 alarmLength = 180;
constexpr f32 alarmSpeed = 0.25F;

// The pause of half a second after somebody has spoken.
constexpr i32 silence = 30;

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

}

xyz::polymorphic<Scene> StationArt::start(RoomState&) const {
  auto scene = makeScene<StationScene>(*this);
  auto& station = dynamic_cast<StationScene&>(*scene);
  station.alarms.resize(detectors.size());
  if (prison) station.prison = PrisonState{.prisoner = prison->prisoner};
  return scene;
}

bool StationScene::ringing() const {
  return std::ranges::any_of(alarms, [](i32 rest) { return rest > 0; });
}

void StationScene::hold(SceneHold& hold, const SceneFacts& facts) const {
  if (!prison) return;
  const auto chief = std::ranges::find(facts.state.enemies, EnemyKind::Chief, &EnemyState::kind);
  const bool speech = prison->chief == PrisonState::Chief::Speech && chief != facts.state.enemies.end();
  hold.camera.speaker = speech ? chief->position : prison->prisoner;
  using enum PrisonerPhase;
  const bool watches = prison->chief == PrisonState::Chief::Speech || prison->unlocking || prison->phase == Excuses || prison->phase == Falling ||
                       prison->phase == Confession || prison->phase == Strangled;
  if (watches) {
    hold.player.limitTo(PlayerControl::Look);
    hold.picture.lit = true;
  }
  if (prison->phase == Strangled || prison->unlocking) hold.player.turned = true;
  if (reachesThings(facts.player, facts.room)) hold.picture.use = UseAction::Take;
  else if (reachesLock(facts.player, facts.room, facts.state)) hold.picture.use = UseAction::Open;
}

bool StationScene::reachesThings(const Player& player, const Room& room) const {
  if (!prison || player.death) return false;
  const auto reaches = [&](const CollisionBox& thing) {
    return overlaps(reach(player, room), thing) || overlaps(collisionShape(room.playerMask, player.position), thing);
  };
  return (!prison->keysTaken && reaches(art_->prison->keysBounds)) || (!prison->filesTaken && prison->filesKnown() && reaches(art_->prison->filesBounds));
}

bool StationScene::reachesLock(const Player& player, const Room& room, const RoomState& state) const {
  if (!prison || !prison->keysTaken || remainingEnemies(state) > 0 || player.execution || player.shield) return false;
  const auto index = art_->prison->door;
  auto bounds = room.doors[index].bounds;
  bounds.bottom += 4;
  return !state.doors[index].unlocked && overlaps(collisionShape(room.playerMask, player.position), bounds);
}

void StationScene::report(Progress& progress, const RoomState&) const {
  if (ringing()) progress.alarm = true;
  if (!prison) return;
  progress.banner = Progress::Banner::Mission;
  if (prison->filesTaken) return;
  // The files of the police have to come along.
  progress.shutsElevators = true;
  progress.stageClear = false;
}

std::optional<PlayerPose> StationScene::playerPose(const SceneFacts& facts) const {
  if (!prison) return std::nullopt;
  PlayerPose pose;
  if (prison->phase == PrisonerPhase::Strangled) {
    play(pose, facts.room, facts.player, art_->prison->strangle, prison->frame, MaskPose::Strangle);
    return pose;
  }
  if (!prison->unlocking) return std::nullopt;
  addStandingLegs(pose, facts.room, facts.player);
  play(pose, facts.room, facts.player, art_->prison->unlock, *prison->unlocking, MaskPose::Still);
  return pose;
}

Turn StationScene::step(SceneStage stage, const SceneWorld& world) {
  const auto& input = world.input;
  if (stage == SceneStage::Use && prison) {
    if ((input.attackPressed || input.secondaryPressed || input.executePressed) && unlockCell(world)) return Turn::Taken;
    if (input.attackPressed) takeThings(world);
    if (!input.secondaryReleased || world.player.secondaryHold >= Player::dropHoldSteps || !takeThings(world)) return Turn::Open;
    world.player.secondaryHold = 0;
    return Turn::Taken;
  }
  if (stage == SceneStage::Arrival) std::ranges::fill(alarms, 0);
  if (stage != SceneStage::Fixtures) return Turn::Open;
  stepDetectors(world);
  if (!prison) return Turn::Open;
  stepSpeech(world);
  if (prison->unlocking) {
    *prison->unlocking += unlockSpeed;
    if (*prison->unlocking >= static_cast<f32>(art_->prison->unlock.size())) prison->unlocking.reset();
  }
  stepPrisoner(world);
  return Turn::Open;
}

bool StationScene::stopBullet(const Bullet& bullet, const CollisionShape& shape, const Room&, RoomState& state) {
  const auto direction = bullet.direction;
  if (!prison || prison->phase != PrisonerPhase::Standing) return false;
  if (!overlaps(shape, collisionShape(art_->prison->prisonerMask, prison->prisoner))) return false;
  ++prison->bullets;
  prison->push = direction;
  addBloodCloud(state.effects, prison->prisoner, direction - 170, 1, direction - 170, 0.9F);
  return true;
}

void StationScene::stepDetectors(const SceneWorld& world) {
  const auto shape = collisionShape(world.room.playerMask, world.player.position);
  for (usize index = 0; index < art_->detectors.size(); ++index) {
    auto& rest = alarms[index];
    if (rest > 0) --rest;
    if (world.player.death || !metal(world.player.inventory) || !overlaps(shape, art_->detectors[index].bounds)) continue;
    if (rest == 0) {
      // All gates share one siren.
      if (!ringing()) world.state.sounds.push_back(Sound::Alarm);
      hearShot(world.room, world.player.position, world.state);
    }
    rest = alarmLength;
  }
}

void StationScene::stepSpeech(const SceneWorld& world) {
  if (prison->chief == PrisonState::Chief::Over) return;
  const auto chief = std::ranges::find(world.state.enemies, EnemyKind::Chief, &EnemyState::kind);
  if (chief == world.state.enemies.end() || !combatTarget(*chief)) {
    prison->chief = PrisonState::Chief::Over;
    return;
  }
  if (prison->chief == PrisonState::Chief::Arrival) {
    if (prison->wait > 0) --prison->wait;
    if (prison->wait > 0 || world.player.death || world.player.execution || world.player.shield) return;
    prison->chief = PrisonState::Chief::Speech;
    prison->wait = silence;
    world.talk.sayOpening(world.player, Opening::Chief, {texts().speeches->chief_orders, Face::Chief});
    return;
  }
  if (world.talk.talking()) return;
  if (chief->mode == EnemyMode::Idle) {
    chief->mode = EnemyMode::Rise;
    chief->frame = 0;
  }
  if (--prison->wait > 0) return;
  prison->chief = PrisonState::Chief::Over;
  // GMX creates a new player after the speech, so a mask that survives a bullet does it once more.
  world.player.wounds = 0;
}

// objPrisoner, objAssassinGround and objAssassinDie.
void StationScene::stepPrisoner(const SceneWorld& world) {
  const auto inside = [&] { return !world.player.death && world.player.position.y < art_->prison->cell.y && world.player.position.x > art_->prison->cell.x; };
  switch (prison->phase) {
    case PrisonerPhase::Pacing:
      if (inside() && !world.player.execution && !prison->unlocking) {
        prison->phase = PrisonerPhase::Excuses;
        prison->wait = silence;
        world.talk.say(world.player, {texts().speeches->prisoner_excuses, Face::Prisoner});
        break;
      }
      pace(world);
      break;
    case PrisonerPhase::Excuses:
      prison->direction = turnToward(prison->direction, directionOf(world.player.position - prison->prisoner), 10);
      if (!world.talk.talking() && --prison->wait <= 0) prison->phase = PrisonerPhase::Standing;
      break;
    case PrisonerPhase::Standing:
      if (inside()) prison->direction = turnToward(prison->direction, directionOf(world.player.position - prison->prisoner), 10);
      takeBlow(world);
      break;
    case PrisonerPhase::Falling:
      if (prison->speed > 0) {
        const auto step = prison->speed * directionVector(prison->direction);
        if (!blocked(world, step)) prison->prisoner += step;
        prison->speed = std::max(0.0F, prison->speed - 0.5F);
      }
      if (--prison->wait > 0) break;
      prison->phase = PrisonerPhase::Confession;
      prison->wait = silence;
      world.talk.say(world.player, prison->wasShot ? Speech{texts().speeches->prisoner_shot, Face::Prisoner} : Speech{texts().speeches->prisoner_beaten, Face::PrisonerHurt});
      break;
    case PrisonerPhase::Confession:
      if (!world.talk.talking() && --prison->wait <= 0) prison->phase = PrisonerPhase::Lying;
      break;
    case PrisonerPhase::Lying:
      if (world.player.death || world.player.execution || glm::distance(prison->prisoner, world.player.position) >= grasp) break;
      letGoOfWeapon(world.player, world.state, 1);
      prison->phase = PrisonerPhase::Strangled;
      prison->frame = 0;
      world.player.position = prison->prisoner;
      world.player.facing = prison->direction;
      world.player.velocity = {0, 0};
      world.player.attacking = false;
      world.player.secondaryHold = 0;
      break;
    case PrisonerPhase::Strangled:
      prison->frame += strangleSpeed;
      if (prison->frame < strangleLength) break;
      prison->phase = PrisonerPhase::Dead;
      for (i32 pixel = 0; pixel < 16 && !placeFree(world.player, world.players().ground(), world.player.position); ++pixel) world.player.position -= directionVector(prison->direction);
      break;
    case PrisonerPhase::Dead: break;
  }
}

bool StationScene::blocked(const SceneWorld& world, glm::vec2 shift) const {
  const auto shape = collisionShape(art_->prison->prisonerMask, prison->prisoner + shift);
  return std::ranges::any_of(world.room.geometry(world.state).obstacles, [&](const CollisionBox& box) { return overlaps(shape, box); });
}

// He walks from one wall to the other.
void StationScene::pace(const SceneWorld& world) {
  if (prison->speed > 0 && blocked(world, prison->speed * directionVector(prison->direction))) {
    prison->leftward = !prison->leftward;
    prison->speed = 0;
    prison->frame = 0;
  } else if (prison->speed > 0) {
    prison->prisoner += prison->speed * directionVector(prison->direction);
    prison->frame = std::fmod(prison->frame + 0.1F, static_cast<f32>(art_->prison->walk.size()));
  } else if (prison->direction < (prison->leftward ? 180.0F : 360.0F)) {
    prison->direction += 10;
  } else {
    prison->direction = prison->leftward ? 180.0F : 0.0F;
    prison->speed = 0.5F;
  }
}

void StationScene::takeBlow(const SceneWorld& world) {
  const auto fallDown = [&](f32 direction, bool shot) {
    prison->phase = PrisonerPhase::Falling;
    prison->direction = direction;
    prison->speed = 1;
    prison->wasShot = shot;
    prison->wait = painLength;
    world.player.attacking = false;
  };
  if (const auto bullets = std::exchange(prison->bullets, 0); bullets > 0) {
    spillBlood(world.state.effects, prison->prisoner, prison->push, {.sprays = 2 * bullets, .drops = 1 + bullets / 2, .clouds = bullets});
    fallDown(prison->push, true);
    return;
  }
  // The source knows only fists and the night stick here, because it expects nothing else. Every other blow would do nothing.
  const bool strikes = world.player.attacking && !isGun(world.player.inventory.weapon);
  if (!strikes || !overlaps(collisionShape(world.room.playerMask, world.player.position + 12.0F * directionVector(world.player.facing)), collisionShape(art_->prison->prisonerMask, prison->prisoner))) return;
  const auto away = directionOf(prison->prisoner - world.player.position);
  shakeCamera(world.state.effects, 7);
  world.state.sounds.insert(world.state.sounds.end(), {Sound::Hit, Sound::Punch});
  spillBlood(world.state.effects, prison->prisoner, away);
  fallDown(away, false);
}

bool StationScene::takeThings(const SceneWorld& world) {
  if (!reachesThings(world.player, world.room)) return false;
  const auto reaches = [&](const CollisionBox& thing) {
    return overlaps(reach(world.player, world.room), thing) || overlaps(collisionShape(world.room.playerMask, world.player.position), thing);
  };
  const bool keys = !prison->keysTaken && reaches(art_->prison->keysBounds);
  if (keys) prison->keysTaken = true;
  else prison->filesTaken = true;
  world.state.sounds.push_back(Sound::PickUp);
  return true;
}

bool StationScene::unlockCell(const SceneWorld& world) {
  if (!reachesLock(world.player, world.room, world.state)) return false;
  const auto index = art_->prison->door;
  world.state.doors[index].unlocked = true;
  world.room.updateGeometry(world.state);
  letGoOfWeapon(world.player, world.state, 1);
  prison->unlocking = 0;
  world.player.facing = 90;
  // He steps back, so his hand reaches the lock and not through the bars.
  constexpr glm::vec2 back{0, 5};
  if (placeFree(world.player, world.players().ground(), world.player.position + back)) world.player.position += back;
  world.player.velocity = {0, 0};
  world.player.attacking = false;
  world.player.secondaryHold = 0;
  world.state.sounds.push_back(Sound::PickUp);
  return true;
}

void StationScene::draw(std::vector<SpriteDraw>& draws, const SceneFacts& facts) const {
  const auto ticks = static_cast<f32>(facts.state.effects.ticks);
  for (usize index = 0; index < art_->detectors.size(); ++index) {
    const auto& detector = art_->detectors[index];
    const auto frame = static_cast<usize>(ticks * alarmSpeed) % detector.alarm.size();
    appendWithShadow(draws, alarms[index] > 0 ? detector.alarm[frame] : detector.gate, {2, 3});
  }
  if (!prison) return;
  const auto& art = *art_->prison;
  const auto arrow = [&](glm::vec2 place, f32 rotation) {
    auto sign = art.arrow;
    sign.position = place;
    sign.rotation = rotation;
    draws.push_back(std::move(sign));
  };
  const auto bob = 4 * gm::cosine(ticks * 8);
  if (!prison->keysTaken) {
    appendTreasure(draws, art.keys, ticks * 4);
    arrow(art.keys.position + glm::vec2(0, bob - 12), 0);
  }
  if (!prison->filesTaken && prison->filesKnown()) {
    appendTreasure(draws, art.files, ticks * 4);
    arrow(art.files.position + glm::vec2(0, 12 + bob), 180);
  } else if (!prison->filesTaken) {
    appendWithShadow(draws, art.files, {0, 0});
  }
  const auto& door = facts.room.doors[art.door].draw;
  if (prison->keysTaken && !facts.state.doors[art.door].unlocked && remainingEnemies(facts.state) == 0) {
    arrow(door.position + glm::vec2(16, 16 - 3 * gm::cosine(ticks * 8)), 180);
  }

  if (prison->phase == PrisonerPhase::Strangled) return;
  auto body = prison->phase == PrisonerPhase::Dead ? art.dead[prison->wasShot ? 1 : 0] :
              prison->phase < PrisonerPhase::Falling ? art.walk[static_cast<usize>(prison->frame) % art.walk.size()] : prison->wasShot ? art.shot : art.beaten;
  body.position = prison->prisoner;
  body.rotation = prison->direction;
  // Only the dead body has a shadow in the source.
  if (prison->phase == PrisonerPhase::Dead) appendWithShadow(draws, std::move(body), {1, 1});
  else draws.push_back(std::move(body));
}

}
