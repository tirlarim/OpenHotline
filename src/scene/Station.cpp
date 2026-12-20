#include "Station.hpp"

#include "Angles.hpp"
#include "EnemyRules.hpp"
#include "Mission.hpp"
#include "Palette.hpp"
#include "Player.hpp"
#include "PlayerCombat.hpp"
#include "PlayerMovement.hpp"
#include "Talk.hpp"
#include "Texts.hpp"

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

xyz::polymorphic<Scene> StationArt::start(WalkRoomState&) const {
  auto scene = makeScene<StationScene>(*this);
  auto& station = dynamic_cast<StationScene&>(*scene);
  station.alarms.resize(detectors.size());
  if (prison) station.prison = PrisonState{.prisoner = prison->prisoner};
  return scene;
}

void StationArt::depths(std::vector<i32>& depths) const {
  if (!detectors.empty()) depths.push_back(detectors.front().gate.depth);
  if (!prison) return;
  const auto& art = *prison;
  for (const auto* draw : {&art.keys, &art.files, &art.walk.front(), &art.beaten, &art.strangle.front(), &art.dead.front(), &art.arrow}) depths.push_back(draw->depth);
}

bool StationScene::ringing() const {
  return std::ranges::any_of(alarms, [](i32 rest) { return rest > 0; });
}

void StationScene::hold(SceneHold& hold, const SceneFacts& facts) const {
  hold.alarm = ringing();
  if (!prison) return;
  const auto chief = std::ranges::find(facts.state.enemies, EnemyKind::Chief, &EnemyState::kind);
  const bool speech = prison->chief == PrisonState::Chief::Speech && chief != facts.state.enemies.end();
  hold.speaker = speech ? chief->position : prison->prisoner;
  using enum PrisonerPhase;
  if (prison->chief == PrisonState::Chief::Speech || prison->unlocking || prison->phase == Excuses || prison->phase == Falling ||
      prison->phase == Confession || prison->phase == Strangled) hold.locked = hold.looks = hold.lit = true;
  if (prison->phase == Strangled || prison->unlocking) hold.turned = hold.keepsFacing = true;
}

void StationScene::report(Progress& progress, const WalkRoomState&) const {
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

bool StationScene::stopBullet(const Bullet& bullet, const CollisionShape& shape, const WalkRoom&, WalkRoomState& state) {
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
    world.talk.sayAsBoss(world.player, BossTalk::ChiefOrders, {texts().speeches->chief_orders, Face::Chief});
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
  const auto& art = *art_->prison;
  const auto shape = [&](glm::vec2 shift) { return collisionShape(art.prisonerMask, prison->prisoner + shift); };
  const auto blocked = [&](glm::vec2 shift) {
    return std::ranges::any_of(world.room.geometry(world.state).obstacles, [&](const CollisionBox& box) { return overlaps(shape(shift), box); });
  };
  const auto fallDown = [&](f32 direction, bool shot) {
    prison->phase = PrisonerPhase::Falling;
    prison->direction = direction;
    prison->speed = 1;
    prison->wasShot = shot;
    prison->wait = painLength;
    world.player.attacking = false;
  };
  const auto inside = [&] { return !world.player.death && world.player.position.y < art.cell.y && world.player.position.x > art.cell.x; };
  switch (prison->phase) {
    case PrisonerPhase::Pacing:
      if (inside() && !world.player.execution && !prison->unlocking) {
        prison->phase = PrisonerPhase::Excuses;
        prison->wait = silence;
        world.talk.say(world.player, {texts().speeches->prisoner_excuses, Face::Prisoner});
        break;
      }
      if (prison->speed > 0 && blocked(prison->speed * directionVector(prison->direction))) {
        prison->leftward = !prison->leftward;
        prison->speed = 0;
        prison->frame = 0;
      } else if (prison->speed > 0) {
        prison->prisoner += prison->speed * directionVector(prison->direction);
        prison->frame = std::fmod(prison->frame + 0.1F, static_cast<f32>(art.walk.size()));
      } else if (prison->direction < (prison->leftward ? 180.0F : 360.0F)) {
        prison->direction += 10;
      } else {
        prison->direction = prison->leftward ? 180.0F : 0.0F;
        prison->speed = 0.5F;
      }
      break;
    case PrisonerPhase::Excuses:
      prison->direction = turnToward(prison->direction, directionOf(world.player.position - prison->prisoner), 10);
      if (!world.talk.talking() && --prison->wait <= 0) prison->phase = PrisonerPhase::Standing;
      break;
    case PrisonerPhase::Standing: {
      if (inside()) prison->direction = turnToward(prison->direction, directionOf(world.player.position - prison->prisoner), 10);
      if (const auto bullets = std::exchange(prison->bullets, 0); bullets > 0) {
        spillBlood(world.state.effects, prison->prisoner, prison->push, {.sprays = 2 * bullets, .drops = 1 + bullets / 2, .clouds = bullets});
        fallDown(prison->push, true);
        break;
      }
      // The source knows only fists and the night stick here, because it expects nothing else. Every other blow would do nothing.
      const bool strikes = world.player.attacking && !isGun(world.player.inventory.weapon);
      if (!strikes || !overlaps(collisionShape(world.room.playerMask, world.player.position + 12.0F * directionVector(world.player.facing)), shape({0, 0}))) break;
      const auto away = directionOf(prison->prisoner - world.player.position);
      shakeCamera(world.state.effects, 7);
      world.state.sounds.insert(world.state.sounds.end(), {Sound::Hit, Sound::Punch});
      spillBlood(world.state.effects, prison->prisoner, away);
      fallDown(away, false);
      break;
    }
    case PrisonerPhase::Falling:
      if (prison->speed > 0) {
        const auto step = prison->speed * directionVector(prison->direction);
        if (!blocked(step)) prison->prisoner += step;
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

bool StationScene::takeThings(const SceneWorld& world) {
  if (!prison || world.player.death) return false;
  const auto reaches = [&](const CollisionBox& thing) {
    return overlaps(reach(world.player, world.room), thing) || overlaps(collisionShape(world.room.playerMask, world.player.position), thing);
  };
  const bool keys = !prison->keysTaken && reaches(art_->prison->keysBounds);
  const bool files = !prison->filesTaken && prison->filesKnown() && reaches(art_->prison->filesBounds);
  if (!keys && !files) return false;
  if (keys) prison->keysTaken = true;
  else prison->filesTaken = true;
  world.state.sounds.push_back(Sound::PickUp);
  return true;
}

bool StationScene::unlockCell(const SceneWorld& world) {
  if (!prison || !prison->keysTaken || remainingEnemies(world.state) > 0 || world.player.execution || world.player.shield) return false;
  const auto index = art_->prison->door;
  auto bounds = world.room.doors[index].bounds;
  bounds.bottom += 4;
  if (world.state.doors[index].unlocked || !overlaps(collisionShape(world.room.playerMask, world.player.position), bounds)) return false;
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
    appendShadowed(draws, alarms[index] > 0 ? detector.alarm[frame] : detector.gate, {2, 3});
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
    appendShadowed(draws, art.files, {0, 0});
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
  if (prison->phase == PrisonerPhase::Dead) appendShadowed(draws, std::move(body), {1, 1});
  else draws.push_back(std::move(body));
}

}
