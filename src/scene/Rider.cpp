#include "Rider.hpp"

#include "Angles.hpp"
#include "EnemyRules.hpp"
#include "Gunfire.hpp"
#include "PlayerCombat.hpp"
#include "PlayerMovement.hpp"
#include "Texts.hpp"
#include "WalkSession.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <array>
#include <cmath>

namespace oh {
namespace {

constexpr f32 attackSpeed = 0.5F;
constexpr i32 swingReload = 15;
constexpr i32 tossReload = 30;
constexpr f32 knifeSpeed = 12;

void appendWithShadow(std::vector<SpriteDraw>& draws, SpriteDraw pose) {
  auto shade = pose;
  shade.position += glm::vec2(1, 1);
  shade.color = 0x80000000;
  draws.push_back(std::move(shade));
  draws.push_back(std::move(pose));
}

const SpriteDraw& at(const std::vector<SpriteDraw>& frames, f32 frame) {
  return frames[std::min(static_cast<usize>(std::max(0.0F, frame)), frames.size() - 1)];
}

SpriteDraw placed(SpriteDraw pose, glm::vec2 position, f32 direction) {
  pose.position = position;
  pose.rotation = direction;
  return pose;
}

void tossKnife(Player& player, const PlayerWorld& world) {
  --player.inventory.knives;
  auto position = player.position;
  const auto along = directionVector(player.facing);
  for (i32 pixel = 0; pixel < 12; ++pixel) {
    if (!combatLineClear(world.room, world.state, position, position + along)) break;
    position += along;
  }
  world.state.knives.push_back({.position = position, .previous = position, .direction = player.facing, .speed = knifeSpeed, .angle = player.facing,
                           .spin = randomInt(world.state.random, 0, 1) == 0 ? -1.0F : 1.0F});
  world.state.sounds.push_back(Sound::Throw);
}

// The cleaver, the boot and the knives.
void fightAsRider(Player& player, const PlayerWorld& world, const WalkInput& input) {
  const auto& art = *world.room.rider;
  if (player.attacking) {
    player.attackFrame += attackSpeed;
    if (player.attackFrame >= static_cast<f32>(player.throwsKnife ? art.toss.size() : art.swing.size())) player.attacking = false;
  }
  if (input.executePressed && player.reload == 0) startExecution(player, world);
  if (player.execution) return;
  const auto start = [&](bool toss) {
    player.attacking = true;
    player.throwsKnife = toss;
    player.attackFrame = 0;
    player.reload = toss ? tossReload : swingReload;
  };
  if (player.reload == 0 && (input.attackHeld || input.attackPressed)) {
    start(false);
    world.state.sounds.push_back(Sound::Swing);
  } else if (player.reload == 0 && (input.secondaryHeld || input.secondaryPressed) && !takeHiddenMask(player, world) && player.inventory.knives > 0) {
    start(true);
    tossKnife(player, world);
  }
  if (!player.attacking || player.throwsKnife) return;
  const auto ahead = directionVector(player.facing);
  if (breakGlass(world.room, world.state, collisionShape(world.room.playerMask, player.position + 12.0F * ahead), ahead)) shakeCamera(world.state.effects, 4);
  // The cleaver cuts like an axe.
  playerMelee(world.room, player.position, player.facing, {.weapon = WeaponKind::Axe}, world.state, world.score);
}

// scrKnifeThrowHits. The knife stays in the body.
bool knifeHits(const PlayerWorld& world, const RiderKnife& knife) {
  const auto blade = collisionShape(world.room.rider->knifeMask, knife.position, knife.angle);
  for (auto& enemy : world.state.enemies) {
    if (!combatTarget(enemy) || enemy.kind == EnemyKind::Dog || enemy.kind == EnemyKind::Brute ||
        !overlaps(blade, enemyShape(world.room, enemy, enemy.position))) continue;
    auto& random = world.state.random;
    const bool armed = enemy.weapon != WeaponKind::None || enemy.kind == EnemyKind::Smoke || enemy.kind == EnemyKind::Pee;
    world.score.record(armed ? CombatAward::KnifeThrowKillArmedEnemy : CombatAward::KnifeThrowKillUnarmedEnemy, enemy.position, exposureFactor(world.state));
    dropEnemyWeapon(enemy, world.state.weapons, random, knife.direction + randomBetween(random, -70, -30), randomBetween(random, 2, 4));
    killEnemy(enemy, EnemySprite::BackCut, randomInt(random, 11, 12), knife.direction, randomBetween(random, 1.5F, 2.5F));
    spillBlood(world.state.effects, enemy.position, knife.direction, {.sprays = 2, .drops = 1, .clouds = 1});
    shakeCamera(world.state.effects, 3);
    world.state.sounds.push_back(Sound::Cut);
    return true;
  }
  return false;
}

}

// objPlayerBikerHouse takes his place wherever nobody is left to fight.
bool WalkSession::riderArmed() const {
  // After the talk he takes out his cleaver again, until both of them are dead.
  if (state_.janitors) return state_.janitors->phase == JanitorsState::Phase::Over && !state_.janitors->finish;
  return !peaceful(room_->id) && !(state_.phoneRaid && state_.phoneRaid->handsFree) && (!state_.hideout || state_.hideout->phase == HideoutState::Phase::Hidden);
}

// The source takes the biker out of the room while a scene shows him with somebody else, and then nobody moves the view.
void WalkSession::riderHolds(SceneHold& hold) const {
  if (helmetFrame_) hold.locked = hold.looks = hold.viewStands = true;
  if (state_.hideout && state_.hideout->held()) hold.locked = hold.looks = hold.viewStands = hold.safe = true;
  // objMCBartender holds the view at him, like objDumpster.
  if (state_.bar && state_.bar->phase != BarState::Phase::Over) hold.locked = hold.looks = hold.viewFixed = hold.viewReturns = true;
}

void WalkSession::stepRider(const WalkInput& input) {
  if (player_.execution) {
    stepExecution(player_, world(), input.attackPressed);
    return;
  }
  // The next click takes the cleaver out again.
  if (state_.phoneRaid && (input.attackPressed || input.secondaryPressed) && player_.reload == 0) state_.phoneRaid->handsFree = false;
  if (!riderArmed()) {
    player_.attacking = false;
    if (player_.reload > 0) --player_.reload;
    return;
  }
  if (player_.reload > 0) --player_.reload;
  fightAsRider(player_, world(), input);
}

void WalkSession::stepKnives() {
  if (!room_->rider) return;
  const auto& blade = room_->enemyAssets.weaponMask;
  const auto rules = world();
  std::erase_if(state_.knives, [&](RiderKnife& knife) {
    knife.previous = knife.position;
    if (knife.speed <= 0) {
      if (dead() || executing() || !overlaps(collisionShape(room_->playerMask, player_.position), collisionShape(blade, knife.position))) return false;
      ++player_.inventory.knives;
      state_.sounds.push_back(Sound::PickUp);
      return true;
    }
    if (knife.bounced) {
      knife.angle += knife.spin * knife.speed * 10;
      knife.speed = std::max(0.0F, knife.speed - 0.2F);
    }
    const EnemyEnvironment world{*room_, room_->geometry(state_), state_.doors};
    const auto delta = knife.speed * directionVector(knife.direction);
    const auto steps = std::max(1, static_cast<i32>(std::ceil(knife.speed / 2)));
    const auto part = delta / static_cast<f32>(steps);
    const auto inDoor = [&](glm::vec2 place) {
      for (usize door = 0; door < state_.doors.size(); ++door) {
        if (overlaps(collisionShape(blade, place), state_.doors[door].shape(room_->doors[door]))) return true;
      }
      return false;
    };
    for (i32 step = 0; step < steps; ++step) {
      const auto next = knife.position + part;
      if (!clearOfWalls(world, collisionShape(blade, next))) {
        // It sticks there.
        knife.speed = 0;
        state_.sounds.push_back(Sound::WallHit);
        return false;
      }
      if (inDoor(next)) {
        const bool sideways = inDoor(knife.position + glm::vec2(part.x, 0));
        const bool upright = inDoor(knife.position + glm::vec2(0, part.y));
        knife.direction = directionOf({sideways || !upright ? -delta.x : delta.x, upright || !sideways ? -delta.y : delta.y});
        knife.speed *= 0.3F;
        knife.bounced = true;
        state_.sounds.push_back(Sound::WallHit);
        return false;
      }
      knife.position = next;
      const auto edge = collisionShape(blade, next);
      breakGlass(*room_, state_, edge, delta);
      burstAquarium(*room_, state_, edge);
      if (knifeHits(rules, knife) || knifeHitsOffice(knife)) return true;
    }
    return false;
  });
}

// The motorcycle waits until everything here is done.
bool WalkSession::bikeReady() const {
  if (!room_->bike) return false;
  if (room_->id == RoomId::BikerBar) return state_.bar->phase == BarState::Phase::Over;
  return inHomeHall(room_->id) ? player_.inventory.order : missionDone();
}

void WalkSession::stepBike() {
  if (!bikeReady() || executing()) return;
  const auto& bike = *room_->bike;
  // He puts on his helmet first.
  if (bareheaded_ && !helmetFrame_ && glm::distance(player_.position, bike.pose.position) < 34) helmetFrame_ = 0.0F;
  // The source wants him within six pixels of the middle, so he often stood beside the motorcycle and nothing happened.
  // Here he can get on along its whole side.
  if (bareheaded_ || std::abs(player_.position.x - bike.pose.position.x) >= bike.bounds.right - bike.pose.position.x) return;
  const auto body = collisionShape(room_->playerMask, player_.position);
  for (const bool below : {false, true}) {
    auto side = bike.bounds;
    side.top += below ? 8.0F : -8.0F;
    side.bottom += below ? 8.0F : -8.0F;
    if (!overlaps(body, side)) continue;
    car_.phase = CarPhase::Boarding;
    mount_ = MountState{.fromBelow = below};
    player_.velocity = {0, 0};
    player_.attacking = false;
    return;
  }
}

void WalkSession::stepBikeRide() {
  if (car_.phase == CarPhase::Departing) return;
  if (mount_.approaches) {
    // The first picture shows him there, with his face to the motorcycle.
    const auto seat = room_->bike->pose.position + glm::vec2(1, mount_.fromBelow ? 16 : -16);
    const auto way = seat - player_.position;
    const auto distance = glm::length(way);
    constexpr f32 walkSpeed = 3;
    player_.facing = mount_.fromBelow ? 90.0F : 270.0F;
    if (distance > 0) player_.strideDirection = directionOf(way);
    player_.stride = std::fmod(player_.stride + 0.12F * std::min(distance, walkSpeed), static_cast<f32>(room_->legs.size()));
    player_.position = distance > walkSpeed ? player_.position + way * (walkSpeed / distance) : seat;
    mount_.approaches = distance > walkSpeed;
    return;
  }
  mount_.frame += 0.15F;
  if (mount_.frame < static_cast<f32>(room_->bike->mount.size() - 1)) return;
  state_.sounds.push_back(Sound::BikeStart);
  car_.phase = CarPhase::Departing;
}

void WalkSession::stepHelmet() {
  if (!helmetFrame_) return;
  *helmetFrame_ += 0.1F;
  // The source leaves out the last picture, the only one with the helmet on his head. At the motorcycle he got on at once then.
  if (*helmetFrame_ < static_cast<f32>(room_->rider->helmet.size())) return;
  helmetFrame_.reset();
  bareheaded_ = false;
}

// objMCBartender and objBartender.
void WalkSession::stepBar() {
  if (!state_.bar || state_.bar->phase == BarState::Phase::Over) return;
  auto& bar = *state_.bar;
  if (auto& keeper = bar.keeper) {
    if (keeper->frame == 0 && keeper->speed < 2) {
      slideMask(state_.effects, keeper->position + glm::vec2(32, 0), 2.5F, aubreyMask);
      keeper->frame = 1;
    }
    keeper->position.x += keeper->speed;
    keeper->speed = std::max(0.0F, keeper->speed - 0.1F);
    if (keeper->speed <= 0.1F && keeper->frame < 3) keeper->frame = std::min(3.0F, keeper->frame + 0.2F);
    else if (keeper->speed <= 0.1F && !keeper->spoke) {
      keeper->spoke = true;
      talk_.say(player_, {texts().speeches->bar_keeper_talks, Face::BarKeeper});
      bar.phase = BarState::Phase::Answer;
    }
  }
  switch (bar.phase) {
    case BarState::Phase::Silence:
      bar.frame = std::fmod(bar.frame + 0.2F, static_cast<f32>(room_->bar->shake.size()));
      if (--bar.wait > 0) break;
      talk_.say(player_, {texts().speeches->biker_wants_out, Face::Biker});
      bar.phase = BarState::Phase::Threat;
      break;
    case BarState::Phase::Threat:
      bar.frame = std::fmod(bar.frame + 0.2F, static_cast<f32>(room_->bar->shake.size()));
      if (talking()) break;
      bar.phase = BarState::Phase::Push;
      bar.frame = 0;
      break;
    case BarState::Phase::Push:
      bar.frame = std::min(9.0F, bar.frame + 0.2F);
      if (bar.frame >= 5 && !bar.keeper) bar.keeper = BarState::Keeper{.position = room_->bar->position + glm::vec2(16, 0)};
      break;
    case BarState::Phase::Answer:
      if (!talking()) bar.phase = BarState::Phase::Over;
      break;
    case BarState::Phase::Over: break;
  }
}

// objSushiGuy and objBikerSushi.
void WalkSession::stepHideout() {
  if (!state_.hideout) return;
  auto& man = *state_.hideout;
  const auto& art = *room_->hideout;
  using Phase = HideoutState::Phase;
  if (man.phase == Phase::Hidden && remainingEnemies() == 0 && !player_.shield) room_->unlockDoors(state_);
  const auto turn = [&] { man.direction = turnToward(man.direction, directionOf(player_.position - man.position), 10); };
  switch (man.phase) {
    case Phase::Hidden:
      man.frame = std::fmod(man.frame + 0.15F, static_cast<f32>(art.shake.size()));
      if (dead() || executing() || player_.position.x <= 456 || player_.position.y <= 352) break;
      man.phase = Phase::Noticed;
      man.frame = 0;
      player_.attacking = false;
      break;
    case Phase::Noticed:
      man.frame = std::min(3.0F, man.frame + 0.2F);
      turn();
      if (!overlaps(collisionShape(room_->playerMask, player_.position), collisionShape(art.mask, man.position))) break;
      man.direction = directionOf(man.position - player_.position);
      man.position = (man.position + player_.position) * 0.5F;
      man.phase = Phase::Silence;
      man.wait = 60;
      man.frame = 0;
      player_.velocity = {0, 0};
      break;
    case Phase::Silence:
    case Phase::Question:
    case Phase::Pause:
    case Phase::Answer:
      man.frame = std::fmod(man.frame + 0.2F, static_cast<f32>(art.held.size()));
      if (man.phase == Phase::Silence && --man.wait <= 0) {
        talk_.say(player_, {texts().speeches->biker_asks, Face::Biker});
        man.phase = Phase::Question;
      } else if (man.phase == Phase::Question && !talking()) {
        man.phase = Phase::Pause;
        man.wait = 30;
      } else if (man.phase == Phase::Pause && --man.wait <= 0) {
        talk_.say(player_, {texts().speeches->hideout_man_talks, Face::HideoutMan});
        man.phase = Phase::Answer;
      } else if (man.phase == Phase::Answer && !talking()) {
        const auto place = man.position;
        man.position = place + 12.0F * directionVector(man.direction);
        man.direction += 180;
        man.frame = 3;
        man.phase = Phase::Over;
        if (placeFree(player_, ground(), place)) player_.position = place;
        completeMission();
      }
      break;
    case Phase::Over: break;
  }
}

void WalkSession::stepBanners() {
  for (usize index = 0; index < room_->banners.size(); ++index) {
    auto& frame = state_.banners[index];
    const auto& bounds = room_->banners[index].bounds;
    const auto push = [&](f32 speed) {
      if (speed > 0 && frame > 0.3F) frame -= randomBetween(state_.effects.random, 0.3F, 0.4F);
      if (speed < 0 && frame < 5.7F) frame += randomBetween(state_.effects.random, 0.3F, 0.4F);
    };
    bool touched = false;
    const auto touch = [&](const CollisionShape& body, f32 speed) {
      if (!overlaps(body, bounds)) return;
      touched = true;
      push(speed);
    };
    if (!dead()) touch(collisionShape(room_->playerMask, player_.position), player_.velocity.x);
    for (const auto& enemy : state_.enemies) {
      if (combatTarget(enemy)) touch(enemyShape(*room_, enemy, enemy.position), enemy.speed * directionVector(enemy.direction).x);
    }
    if (!touched) frame += std::clamp(3 - frame, -0.15F, 0.15F);
    frame = std::clamp(frame, 0.0F, static_cast<f32>(room_->banners[index].frames.size()) - 0.01F);
  }
}

void WalkSession::appendRiderSceneDraws(std::vector<SpriteDraw>& draws) const {
  if (room_->bike) {
    const auto& bike = *room_->bike;
    auto pose = bike.pose;
    if (car_.phase != CarPhase::Parked && !mount_.approaches) {
      pose = placed(at(bike.mount, mount_.frame), bike.pose.position, bike.pose.rotation);
      pose.scale.y = mount_.fromBelow ? -1.0F : 1.0F;
    }
    appendWithShadow(draws, std::move(pose));
  }
  if (state_.bar) {
    if (const auto& keeper = state_.bar->keeper) appendWithShadow(draws, placed(at(room_->bar->keeper, keeper->frame), keeper->position, 0));
  }
  if (state_.hideout) {
    const auto& man = *state_.hideout;
    const auto& art = *room_->hideout;
    using Phase = HideoutState::Phase;
    const auto& frames = man.phase == Phase::Hidden ? art.shake : man.held() ? art.held : art.calm;
    appendWithShadow(draws, placed(at(frames, man.frame), man.position, man.direction));
  }
  for (usize index = 0; index < room_->banners.size(); ++index) draws.push_back(at(room_->banners[index].frames, state_.banners[index]));
  for (const auto& knife : state_.knives) appendWithShadow(draws, placed(room_->rider->knife, knife.position, knife.angle));
}

void WalkSession::appendRiderDraws(std::vector<SpriteDraw>& draws) const {
  const auto& art = *room_->rider;
  if ((car_.phase != CarPhase::Parked && !mount_.approaches) || (state_.hideout && state_.hideout->held())) return;
  if (raidTurnsPlayer()) {
    appendRaidRider(draws);
    return;
  }
  const auto body = [&](const std::vector<SpriteDraw>& frames, f32 frame) { appendWithShadow(draws, placed(at(frames, frame), player_.position, player_.facing)); };
  if (appendBusyRider(draws)) return;
  if (state_.bar && state_.bar->phase != BarState::Phase::Over) {
    const bool shakes = state_.bar->phase <= BarState::Phase::Threat;
    appendWithShadow(draws, placed(at(shakes ? room_->bar->shake : room_->bar->push, state_.bar->frame), player_.position, 0));
    return;
  }
  if (player_.execution) {
    const auto& assets = room_->enemyAssets;
    if (player_.execution->blow == WeaponKind::Knife) {
      body(art.slit, player_.execution->frame);
      return;
    }
    const bool stomps = player_.execution->blow == WeaponKind::Axe;
    auto bottom = placed(at(assets.art(stomps ? EnemySprite::Hewn : EnemySprite::BluntKill).frames, stomps ? player_.execution->frame : player_.execution->hurt),
                         player_.position, player_.facing);
    const auto& frames = stomps ? art.stomp : art.chop;
    bottom.depth = frames.front().depth;
    appendWithShadow(draws, std::move(bottom));
    body(frames, player_.execution->frame);
    return;
  }
  appendLight(draws, state_.effects, player_.position, art.armed.front().depth, 0);
  appendWithShadow(draws, placed(room_->legs[static_cast<usize>(player_.stride)], player_.position, player_.strideDirection));
  if (state_.story && state_.story->onPhone) {
    body(room_->home->call, static_cast<f32>(state_.story->phoneSteps) * 0.15F);
    return;
  }
  if (helmetFrame_) {
    body(art.helmet, *helmetFrame_);
    return;
  }
  if (player_.attacking) {
    body(player_.throwsKnife ? art.toss : art.swing, player_.attackFrame);
    return;
  }
  const auto& walk = bareheaded_ ? art.bare : riderArmed() ? art.armed : art.unarmed;
  body(walk, std::fmod(player_.stride * 0.5F, static_cast<f32>(walk.size())));
}

}
