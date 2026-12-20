#include "ClubOwner.hpp"

#include "Angles.hpp"
#include "Blend.hpp"
#include "EnemyRules.hpp"
#include "Hud.hpp"
#include "Mission.hpp"
#include "Player.hpp"
#include "PlayerCombat.hpp"
#include "PlayerMovement.hpp"
#include "Results.hpp"
#include "Talk.hpp"
#include "Texts.hpp"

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

xyz::polymorphic<Scene> ClubOwnerArt::start(WalkRoomState&) const {
  auto scene = makeScene<ClubOwnerScene>(*this);
  dynamic_cast<ClubOwnerScene&>(*scene).owner = {.position = position, .previous = position, .direction = direction};
  return scene;
}

void ClubOwnerArt::depths(std::vector<i32>& depths) const {
  for (const auto* draw : {&fall.front(), &finish.front(), &corpse}) depths.push_back(draw->depth);
}

void ClubOwnerScene::hold(SceneHold& hold, const SceneFacts&) const {
  hold.speaker = owner.position - glm::vec2(0, 32);
  if (owner.holdsPlayer()) hold.locked = hold.looks = hold.safe = hold.storyHud = hold.lit = true;
  if (owner.phase == ClubOwnerPhase::Finish) hold.locked = hold.pinned = hold.safe = hold.turned = hold.keepsFacing = true;
}

void ClubOwnerScene::report(Progress& progress, const WalkRoomState&) const {
  // The way into the office opens without a word.
  progress.banner = Progress::Banner::None;
  if (owner.phase != ClubOwnerPhase::Dead) progress.stairsOpen = false;
}

void ClubOwnerScene::blend(const Scene&, f32 amount) { owner.position = blendPosition(owner.previous, owner.position, amount); }

std::optional<PlayerPose> ClubOwnerScene::playerPose(const SceneFacts& facts) const {
  if (owner.phase != ClubOwnerPhase::Finish) return std::nullopt;
  PlayerPose pose;
  play(pose, facts.room, facts.player, art_->finish, owner.frame, MaskPose::OwnerFinish);
  return pose;
}

Turn ClubOwnerScene::step(SceneStage stage, const SceneWorld& world) {
  if (stage == SceneStage::Opponents) act(world);
  return Turn::Open;
}

void ClubOwnerScene::openOffice(const SceneWorld& world) const {
  if (remainingEnemies(world.state) > 0 || world.player.shield) return;
  world.room.unlockDoors(world.state);
}

void ClubOwnerScene::act(const SceneWorld& world) {
  owner.previous = owner.position;
  if (world.player.death) return;
  const auto turnToPlayer = [&] { owner.direction = turnToward(owner.direction, directionOf(world.player.position - owner.position), 10); };
  const auto beg = [&] { owner.frame = owner.frame < begsAgain ? owner.frame + fallSpeed : begs; };
  switch (owner.phase) {
    case ClubOwnerPhase::Waiting:
      openOffice(world);
      if (world.player.execution || world.player.shield || world.player.position.y >= office.bottom || world.player.position.x <= office.left || world.player.position.x >= office.right) break;
      owner.phase = ClubOwnerPhase::Notice;
      owner.wait = pauseBeforeTalk;
      world.player.velocity = {0, 0};
      world.player.attacking = false;
      world.player.secondaryHold = 0;
      world.player.lock.reset();
      break;
    case ClubOwnerPhase::Notice:
      turnToPlayer();
      if (--owner.wait > 0) break;
      world.talk.say(world.player, {texts().speeches->club_owner_denies, Face::ClubOwner});
      owner.phase = ClubOwnerPhase::Talk;
      owner.frame = 0;
      break;
    case ClubOwnerPhase::Talk:
      owner.frame += talkSpeed;
      if (world.talk.talking()) break;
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
      world.talk.say(world.player, {texts().speeches->club_owner_pleads, Face::ClubOwnerScared});
      owner.phase = ClubOwnerPhase::Plea;
      break;
    case ClubOwnerPhase::Plea:
      beg();
      if (!world.talk.talking()) owner.phase = ClubOwnerPhase::Begging;
      break;
    case ClubOwnerPhase::Begging: {
      beg();
      // The source takes the wrong coordinate for the height of this place, and the angle of the room for the last picture.
      // The man would turn around while the player grabs him.
      const auto place = owner.position - chest * directionVector(owner.direction);
      if (glm::distance(place, world.player.position) >= finishDistance) break;
      if (world.player.inventory.weapon != WeaponKind::None) letGoOfWeapon(world.player, world.state, 1);
      owner.phase = ClubOwnerPhase::Finish;
      owner.frame = 0;
      world.player.position = owner.position;
      world.player.facing = owner.direction - 180;
      world.player.velocity = {0, 0};
      world.player.attacking = false;
      world.player.secondaryHold = 0;
      world.player.wounds = 0;
      break;
    }
    case ClubOwnerPhase::Finish: die(world); break;
    case ClubOwnerPhase::Dead: break;
  }
}

void ClubOwnerScene::die(const SceneWorld& world) {
  auto& effects = world.state.effects;
  const auto before = std::exchange(owner.frame, owner.frame + finishSpeed);
  const auto passes = [&](f32 frame) { return before < frame && owner.frame >= frame; };
  for (const auto& blow : blows) {
    if (!passes(blow.frame)) continue;
    if (blow.squirts == 0) {
      world.state.sounds.push_back(random(effects, 0, 1) < 0.5F ? Sound::DoorHit : Sound::Punch);
      continue;
    }
    world.state.sounds.insert(world.state.sounds.end(), {Sound::Hit, Sound::Punch});
    shakeCamera(effects, 5);
    bleedFace(effects, owner.position + 21.0F * directionVector(world.player.facing), blow);
    if (&blow == &blows.back()) completeMission(world.state, world.hud);
  }
  if (passes(glassesFly)) dropGlasses(effects, owner.position + 34.0F * directionVector(world.player.facing - 8), world.player.facing - random(effects, 70, 110));
  if (owner.frame < finishFrames) return;

  addBloodPool(effects, owner.position + 24.0F * directionVector(world.player.facing));
  world.score.record(CombatAward::WeaponExecution, owner.position, exposureFactor(world.state));
  owner.phase = ClubOwnerPhase::Dead;
  world.player.reload = 30;
  for (i32 pixel = 0; pixel < 16 && !placeFree(world.player, world.players().ground(), world.player.position); ++pixel) world.player.position -= directionVector(world.player.facing);
}

void ClubOwnerScene::draw(std::vector<SpriteDraw>& draws, const SceneFacts&) const {
  const auto& art = *art_;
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
