#include "Hatch.hpp"

#include "Angles.hpp"
#include "Mission.hpp"
#include "Palette.hpp"
#include "Player.hpp"
#include "PlayerCombat.hpp"
#include "PlayerMovement.hpp"
#include "PlayerView.hpp"
#include "Talk.hpp"
#include "Texts.hpp"
#include "WalkRoom.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>

// The secret of Full House: the manhole, the sewer and the man who dies there.
namespace oh {
namespace {

// The player stands here while he works on the grate and while he climbs down, from the middle of the manhole.
constexpr f32 openingPlace = 15;
constexpr f32 climbingPlace = 18;
constexpr f32 grateMoves = 20;
constexpr f32 openingEnds = 27;

}

xyz::polymorphic<Scene> HatchArt::start(WalkRoomState&) const { return makeScene<HatchScene>(*this); }

void HatchArt::depths(std::vector<i32>& depths) const {
  depths.push_back(climb.front().depth);
  if (!down) return;
  depths.push_back(arrow.depth);
  if (!covered()) return;
  depths.push_back(grate.depth);
  depths.push_back(open.front().depth);
}

bool HatchScene::ready(const SceneFacts& facts) const {
  if (hatch.used || progressOf(facts.state).shutsHatch) return false;
  // The biker goes down once, and comes back when he is done with the janitors.
  if (facts.room.rider) return art_->down != missionDone(facts.state);
  return !art_->down || missionDone(facts.state);
}

void HatchScene::hold(SceneHold& hold, const SceneFacts&) const {
  if (climb || hatch.opening) hold.keepsFacing = true;
}

void HatchScene::report(Progress& progress, const WalkRoomState&) const {
  if (climb && climb->leaves()) progress.climbsTo = &art_->destination;
}

std::optional<PlayerPose> HatchScene::playerPose(const SceneFacts& facts) const {
  if (!climb && !hatch.opening) return std::nullopt;
  PlayerPose pose;
  if (climb) play(pose, facts.room, facts.player, art_->climb, climb->frame, art_->down ? MaskPose::ClimbDown : MaskPose::ClimbUp);
  else play(pose, facts.room, facts.player, art_->open, *hatch.opening, MaskPose::Still);
  return pose;
}

Turn HatchScene::step(SceneStage stage, const SceneWorld& world) {
  // He stands on his feet again.
  if (stage == SceneStage::Arrival) climb.reset();
  if (stage != SceneStage::Fixtures || !act(world)) return Turn::Open;
  stepEnemies(world.room, std::nullopt, world.state, world.score);
  world.view.camera.center = glm::mix(world.view.camera.center, world.player.position, 0.1F);
  return Turn::Taken;
}

void HatchScene::startClimb(const SceneWorld& world) {
  hatch.used = true;
  if (art_->down && world.player.inventory.weapon != WeaponKind::None) {
    world.state.weapons.push_back(spawnWeaponDrop(world.player.inventory.weapon, world.player.position, -45, 2.5F, world.player.inventory.ammo, world.state.random));
    world.player.inventory.weapon = WeaponKind::None;
    world.player.inventory.ammo = 0;
  }
  world.player.position = art_->position + glm::vec2(art_->down ? climbingPlace : 0, 0);
  world.player.velocity = {0, 0};
  world.player.attacking = false;
  world.player.lock.reset();
  climb = Climb{.angle = std::remainder(world.player.facing, 360.0F)};
}

bool HatchScene::act(const SceneWorld& world) {
  const auto& art = *art_;
  if (hatch.grateSpeed > 0) {
    hatch.grateShift.x -= hatch.grateSpeed;
    hatch.grateAngle += hatch.grateSpin * hatch.grateSpeed;
    hatch.grateSpeed = std::max(0.0F, hatch.grateSpeed - 0.1F);
  }
  if (world.player.death || world.player.execution || world.player.shield) return false;
  if (climb) {
    stepClimb(world);
    return true;
  }
  if (hatch.opening) {
    stepOpening(world);
    return true;
  }
  if (!ready(world.facts()) || !overlaps(collisionShape(world.room.playerMask, world.player.position), art.touch)) return false;
  if (!art.down || !art.covered()) {
    startClimb(world);
    return true;
  }
  if (world.player.inventory.weapon != WeaponKind::Crowbar) return false;
  hatch.opening = 0.0F;
  world.player.position = art.position + glm::vec2(openingPlace, 0);
  world.player.velocity = {0, 0};
  world.player.facing = 90;
  world.player.attacking = false;
  world.player.lock.reset();
  return true;
}

void HatchScene::stepClimb(const SceneWorld& world) {
  climb->angle -= std::clamp(climb->angle, -6.0F, 6.0F);
  world.player.facing = climb->angle;
  if (climb->angle != 0) return;
  if (climb->wait > 0) {
    if (--climb->wait == 0 && (!art_->down || world.room.rider)) world.state.sounds.push_back(Sound::Ladder);
  } else {
    climb->frame = std::min(static_cast<f32>(art_->climb.size() - 1), climb->frame + 0.2F);
  }
}

void HatchScene::stepOpening(const SceneWorld& world) {
  *hatch.opening += 0.25F;
  if (*hatch.opening >= grateMoves && !hatch.open) {
    hatch.open = true;
    hatch.grateSpeed = 2.5F;
    hatch.grateSpin = std::uniform_real_distribution<f32>(-8, 8)(world.state.random);
    world.state.sounds.push_back(Sound::Manhole);
  }
  if (*hatch.opening >= openingEnds) {
    hatch.opening.reset();
    startClimb(world);
  }
}

void HatchScene::draw(std::vector<SpriteDraw>& draws, const SceneFacts& facts) const {
  const auto shaded = [&](const SpriteDraw& pose) {
    auto shade = pose;
    shade.position += glm::vec2(1, 1);
    shade.color = 0x80000000;
    draws.push_back(std::move(shade));
    draws.push_back(pose);
  };
  const auto& art = *art_;
  if (!art.down) return;
  if (art.covered()) {
    auto grate = art.grate;
    grate.position += hatch.grateShift;
    grate.rotation = hatch.grateAngle;
    if (hatch.open) shaded(grate);
    else draws.push_back(std::move(grate));
  }
  // The arrow shows the manhole only to a player who can open it.
  if (!ready(facts) || hatch.opening || (art.covered() && facts.player.inventory.weapon != WeaponKind::Crowbar)) return;
  auto arrow = art.arrow;
  arrow.position = art.position + glm::vec2(24 + 3 * gm::cosine(static_cast<f32>(facts.state.effects.ticks) * 4), 0);
  arrow.rotation = 270;
  draws.push_back(std::move(arrow));
}

}
