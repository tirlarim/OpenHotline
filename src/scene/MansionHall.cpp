#include "Mansion.hpp"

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
#include <utility>

namespace oh {
namespace {

// The player stops fighting here and walks up to the desk.
constexpr f32 entryLine = 476;
constexpr f32 deskLine = 240;
constexpr f32 biteDistance = 12;
constexpr f32 bladeDistance = 38;
constexpr f32 touchDistance = 12;
constexpr f32 knifeSpeed = 12;
// The frame in which the player gets off the bodyguard, and the last one of that animation.
constexpr f32 offFrame = 33;
constexpr f32 chokeEnd = 37;
constexpr i32 turnEnd = 4;
constexpr i32 firstRing = 60;
constexpr i32 ringInterval = 200;

bool passes(f32 before, f32 after, f32 frame) { return before < frame && after >= frame; }

}

bool WalkSession::hallHoldsPlayer() const {
  return (state_.hall && state_.hall->holdsPlayer()) || (state_.balcony && state_.balcony->holdsPlayer());
}

// Nothing in the mansion hurts a player who watches a scene, and neither does the bullet that the boss keeps for himself.
bool WalkSession::safeInMansion() const {
  return hallHoldsPlayer() || (state_.hall && state_.hall->shotHimself);
}

std::optional<glm::vec2> hallTarget(const HallState& hall, usize index) {
  if (index < hall.panthers.size()) return hall.panthers[index].pose == PantherPose::Dead ? std::nullopt : std::optional(hall.panthers[index].position);
  const bool guard = index == hall.panthers.size();
  if (guard) return hall.phase < HallPhase::Choke ? std::optional(hall.guard.position) : std::nullopt;
  return hall.phase < HallPhase::Silence ? std::optional(hall.boss) : std::nullopt;
}

usize hallTargets(const HallState& hall) { return hall.panthers.size() + 2; }

void WalkSession::hallHolds(SceneHold& hold) const {
  if (!state_.hall) return;
  const auto& hall = *state_.hall;
  hold.storyHud = hold.lit = true;
  if (hall.phase != HallPhase::Call) {
    hold.speaker = hall.looksAtPhone() ? room_->hall->phone.front().position : hall.phase == HallPhase::Challenge ? hall.guard.position : hall.boss;
  }
  if (hall.holdsPlayer()) hold.locked = hold.looks = true;
  if (safeInMansion()) hold.safe = true;
  if (hall.calm()) hold.noCombat = hold.centered = true;
  if (hiddenInHall()) hold.turned = hold.keepsFacing = true;
  if (hall.looksAtPhone()) hold.showsSpeaker = true;
}

// The walls, the doors and the furniture are in the way of a glance. The pool is not.
bool WalkSession::clearInHall(glm::vec2 from, glm::vec2 to) const {
  const auto delta = to - from;
  const auto samples = static_cast<i32>(std::round(glm::length(delta) / 4));
  const auto& obstacles = room_->geometry(state_).obstacles;
  for (i32 index = 1; index <= samples; ++index) {
    const auto shape = collisionShape(room_->enemyAssets.weaponMask, from + delta * (static_cast<f32>(index) / static_cast<f32>(samples)));
    if (std::ranges::any_of(obstacles, [&](const CollisionBox& box) { return overlaps(shape, box) && box != room_->hall->pool; })) return false;
  }
  return true;
}

// The closest place where the player can stand and that he can walk to.
std::optional<glm::vec2> WalkSession::standNear(glm::vec2 place, f32 reach) const {
  const auto& grid = room_->geometry(state_).navigation;
  const auto region = grid.region(player_.position);
  const auto stands = [&](glm::vec2 spot) { return placeFree(player_, ground(), spot) && (region.empty() || grid.inRegion(region, spot)); };
  if (stands(place)) return place;
  for (f32 distance = 2; distance <= reach; distance += 2) {
    for (f32 direction = 0; direction < 360; direction += 15) {
      const auto spot = place + distance * directionVector(direction);
      if (stands(spot)) return spot;
    }
  }
  return std::nullopt;
}

// The trophy and the knives are the only weapons of this fight. In the source one that fell into the middle of the pool
// was lost, and then nothing could end the fight. Here it drifts to the edge.
void WalkSession::returnHallWeapons() {
  constexpr i32 interval = 20;
  constexpr f32 reach = 26;
  constexpr f32 wholeRoom = 400;
  if (++state_.hall->clock % interval != 0 || dead()) return;
  for (auto& weapon : state_.weapons) {
    if (weapon.speed > 0 || (weapon.kind != WeaponKind::Trophy && weapon.kind != WeaponKind::ThrowingKnife) || standNear(weapon.position, reach)) continue;
    const auto target = standNear(weapon.position, wholeRoom);
    if (!target) continue;
    if (!combatLineClear(*room_, state_, weapon.position, *target)) {
      weapon.position = *target;
      continue;
    }
    weapon.direction = directionOf(*target - weapon.position);
    // With a friction of 0.1 it comes to rest there.
    weapon.speed = std::sqrt(0.2F * glm::distance(*target, weapon.position));
  }
}

void WalkSession::letGoForScene() {
  if (player_.inventory.weapon != WeaponKind::None) letGoOfWeapon(player_, state_, 1);
  player_.inventory = {};
  player_.velocity = {0, 0};
  player_.attacking = false;
  player_.throwsKnife = false;
  player_.secondaryHold = 0;
  player_.lock.reset();
}

// The player can act again, but not with the click that ended the scene.
void WalkSession::returnFromScene(i32 reload) {
  player_.reload = reload;
  player_.velocity = {0, 0};
  player_.secondaryHold = 0;
  if (placeFree(player_, ground(), player_.position)) return;
  constexpr f32 wholeHall = 200;
  player_.position = standNear(player_.position, wholeHall).value_or(state_.hall ? state_.hall->place : player_.position);
}

// What the player does in the mansion without any keys.
std::optional<WalkSession::ScriptedStep> WalkSession::mansionStep() {
  if (state_.hall && state_.hall->phase == HallPhase::Walk) {
    if (player_.position.y > deskLine) return ScriptedStep{{0, -2}, 0.3F};
    room_->barDoors(state_, true);
    state_.hall->phase = HallPhase::Greeting;
    talk_.sayAsBoss(player_, BossTalk::BossGreets, {texts().speeches->boss_greets, Face::Boss});
    return ScriptedStep{};
  }
  return balconyStep();
}

void WalkSession::stepHall(const WalkInput& input) {
  if (!state_.hall) return;
  auto& hall = *state_.hall;
  const auto& art = *room_->hall;
  hall.previousBoss = hall.boss;
  stepPanthers();
  stepBodyguard();
  stepThrownKnives();
  returnHallWeapons();
  if (hall.pose == BossPose::Idle) {
    // He turns his head now and then.
    if (--hall.rest == 0) hall.rest = std::uniform_int_distribution<i32>(100, 300)(state_.effects.random);
    hall.frame = hall.rest < 30 ? static_cast<f32>(art.idle.size()) * (1 - static_cast<f32>(hall.rest) / 30) : 0;
  }
  if (hall.revolver) slideRevolver(*hall.revolver);
  if (dead()) return;

  switch (hall.phase) {
    case HallPhase::Entry:
      if (player_.position.y >= entryLine) break;
      // His weapon flies back through the door, which closes behind him.
      if (player_.inventory.weapon != WeaponKind::None) {
        state_.weapons.push_back(spawnWeaponDrop(player_.inventory.weapon, player_.position + 8.0F * directionVector(player_.facing + 90), randomBetween(state_.random, 250, 290), 3,
                                                 player_.inventory.ammo, state_.random));
        state_.weapons.back().used = true;
        player_.inventory.weapon = WeaponKind::None;
      }
      letGoForScene();
      hall.phase = HallPhase::Walk;
      break;
    case HallPhase::Walk: break;
    case HallPhase::Greeting:
      if (talking()) break;
      returnFromScene();
      hall.phase = HallPhase::Panthers;
      hall.wait = 60;
      break;
    case HallPhase::Panthers: {
      const auto alive = [](const Panther& panther) { return panther.pose != PantherPose::Dead; };
      const auto next = std::ranges::find_if(hall.panthers, alive);
      if (next != hall.panthers.end()) {
        // The second one attacks when the first one is dead.
        if (hall.wait > 0) {
          --hall.wait;
        } else {
          next->awake = true;
          hall.wait = 100;
        }
        break;
      }
      if (hall.guard.wait-- > 0) break;
      player_.velocity = {0, 0};
      player_.attacking = false;
      player_.secondaryHold = 0;
      hall.phase = HallPhase::Challenge;
      talk_.sayAsBoss(player_, BossTalk::BodyguardStepsIn, {texts().speeches->bodyguard_steps_in, Face::Bodyguard});
      break;
    }
    case HallPhase::Challenge:
      if (talking()) break;
      returnFromScene();
      hall.phase = HallPhase::Bodyguard;
      hall.guard.wait = 20;
      break;
    case HallPhase::Bodyguard:
    case HallPhase::Choke:
    case HallPhase::Crawl: break;
    case HallPhase::Bash: beatBodyguard(input.attackPressed || input.executePressed); break;
    case HallPhase::Impressed:
      if (talking()) break;
      returnFromScene();
      hall.phase = HallPhase::Boss;
      hall.pose = BossPose::Draw;
      hall.frame = 0;
      hall.push = 1.5F;
      hall.ammo = 60;
      break;
    case HallPhase::Boss: stepLastBoss(); break;
    case HallPhase::Despair:
      if (talking()) break;
      hall.phase = HallPhase::Suicide;
      hall.pose = BossPose::Die;
      hall.frame = 0;
      break;
    case HallPhase::Suicide: endLastBoss(); break;
    case HallPhase::Silence:
      if (hall.wait-- > 0) break;
      hall.phase = HallPhase::Ringing;
      hall.wait = 150;
      player_.velocity = {0, 0};
      player_.attacking = false;
      player_.secondaryHold = 0;
      break;
    case HallPhase::Ringing:
      if (hall.wait > 0) --hall.wait;
      if (++hall.ringSteps >= firstRing && (hall.ringSteps - firstRing) % ringInterval == 0) state_.sounds.push_back(Sound::PhoneRing);
      if (hall.wait > 0 || !(input.attackPressed || input.secondaryPressed || input.executePressed) || !overlaps(reach(player_, *room_), art.phoneBounds)) break;
      letGoForScene();
      state_.sounds.push_back(Sound::Phone);
      hall.phase = HallPhase::Call;
      talk_.say(player_, {texts().speeches->phone_sleepless, Face::Phone});
      break;
    case HallPhase::Call:
      ++hall.callSteps;
      if (talking()) break;
      returnFromScene();
      hall.phase = HallPhase::GunLeft;
      break;
    case HallPhase::GunLeft:
    case HallPhase::Armed: break;
  }
}

void WalkSession::slideRevolver(Revolver& gun) const {
  gun.previous = gun.position;
  if (gun.speed <= 0) return;
  const auto next = gun.position + gun.speed * directionVector(gun.direction);
  const auto shape = collisionShape(room_->lastGun->mask, next, gun.angle);
  if (std::ranges::any_of(room_->geometry(state_).obstacles, [&](const CollisionBox& box) { return overlaps(shape, box); })) {
    gun.speed = 0;
    return;
  }
  gun.position = next;
  gun.angle += gun.spin * gun.speed * 3;
  gun.speed = std::max(0.0F, gun.speed - 0.1F);
}

void WalkSession::stepPanthers() {
  auto& hall = *state_.hall;
  auto& effects = state_.effects;
  const auto& art = *room_->hall;
  const auto& mask = room_->playerMask;
  const auto advance = [](Panther& panther, const std::vector<SpriteDraw>& frames, f32 amount) {
    panther.frame = std::fmod(panther.frame + amount, static_cast<f32>(frames.size()));
  };
  for (auto& panther : hall.panthers) {
    panther.previous = panther.position;
    if (panther.pose == PantherPose::Dead) continue;
    if (dead()) {
      panther.speed = 0;
      if (panther.pose == PantherPose::Bite) {
        // It follows the body until it lies still, and then it eats.
        panther.angle = player_.death->direction;
        panther.position = player_.position + 2.0F * directionVector(panther.angle);
        if (player_.death->speed > 0) continue;
        if (panther.frame == 0) state_.sounds.insert(state_.sounds.end(), {Sound::Bones, Sound::DogTear, Sound::Hit});
        panther.frame += 0.15F;
        if (panther.frame < static_cast<f32>(art.bite.size())) continue;
        panther.pose = PantherPose::Sit;
        panther.awake = false;
        panther.frame = 0;
        // This picture looks down instead of to the right. The source forgets that.
        panther.angle = std::round(panther.angle * 0.1F) * 10 + 90;
        continue;
      }
      // It sits down and only looks around now and then.
      if (panther.pose != PantherPose::StrikeBack && std::exchange(panther.awake, false)) {
        panther.pose = PantherPose::Sit;
        panther.frame = 0;
      }
    }
    if (!panther.awake) {
      if (--panther.rest <= 0) {
        panther.rest = std::uniform_int_distribution<i32>(30, 130)(effects.random);
        panther.restless = true;
      }
      if (!panther.restless) continue;
      panther.frame += 0.125F;
      if (panther.frame < static_cast<f32>(art.sit.size())) continue;
      panther.frame = 0;
      panther.restless = false;
      continue;
    }
    if (dead()) continue;

    if (panther.pose == PantherPose::StrikeBack) {
      if (panther.wait > 0) {
        --panther.wait;
        continue;
      }
      const auto before = panther.frame;
      panther.frame += 0.5F;
      if (passes(before, panther.frame, 7.5F)) state_.sounds.push_back(Sound::Swing);
      if (panther.frame >= 14) {
        panther.pose = PantherPose::Walk;
        panther.frame = 0;
      } else if (panther.frame > 8 && !player_.invulnerable &&
                 overlaps(collisionShape(mask, panther.position + 8.0F * directionVector(panther.direction)), collisionShape(mask, player_.position))) {
        die(player_, world(), {WeaponKind::Knife, panther.position});
      }
      continue;
    }

    const bool runs = panther.wait == 0;
    if (!runs) --panther.wait;
    if (clearInHall(panther.position, player_.position)) {
      panther.direction = directionOf(player_.position - panther.position);
      panther.angle = panther.direction + 90;
      panther.speed = runs ? 5 : std::min(1.0F, panther.speed + 0.2F);
      if (panther.pose == PantherPose::Sit) panther.frame = 0;
      panther.pose = runs ? PantherPose::Run : PantherPose::Walk;
      advance(panther, runs ? art.run : art.walk, panther.speed * 0.1F);
      const auto distance = glm::distance(panther.position, player_.position);
      if (distance < biteDistance && !player_.invulnerable) {
        dieOfPanther(panther);
        continue;
      }
      panther.position += std::min(panther.speed, distance) * directionVector(panther.direction);
    } else {
      panther.speed = 0;
      panther.pose = PantherPose::Sit;
      advance(panther, art.sit, 0.1F);
    }

    // Only a blow with the trophy hurts it. The first one makes it angry.
    const auto body = collisionShape(mask, panther.position);
    const auto hits = [&](f32 ahead) { return overlaps(body, collisionShape(mask, player_.position + ahead * directionVector(player_.facing))); };
    if (!player_.attacking || player_.inventory.weapon != WeaponKind::Trophy || (!hits(8) && !hits(16))) continue;
    spillBlood(effects, panther.position, directionOf(panther.position - player_.position));
    panther.speed = 0;
    if (!std::exchange(panther.wounded, true)) {
      panther.pose = PantherPose::StrikeBack;
      panther.frame = 0;
      state_.sounds.insert(state_.sounds.end(), {Sound::Hit, Sound::WallHit});
      continue;
    }
    panther.pose = PantherPose::Dead;
    panther.frame = static_cast<f32>(std::uniform_int_distribution<usize>(0, art.dead.size() - 1)(state_.random));
    shakeCamera(effects, 10);
    state_.sounds.insert(state_.sounds.end(), {Sound::DoorHit, Sound::Hit});
  }
}

void WalkSession::dieOfPanther(Panther& panther) {
  const auto direction = directionOf(player_.position - panther.position);
  const auto between = [&](f32 minimum, f32 maximum) { return randomBetween(state_.random, minimum, maximum); };
  fall(player_, *room_, state_, 5, 0, direction, between(2.5F, 3.5F), 1);
  if (player_.inventory.weapon != WeaponKind::None) {
    state_.weapons.push_back(spawnWeaponDrop(player_.inventory.weapon, player_.position, direction + between(-25, 25), between(2, 3), player_.inventory.ammo, state_.random));
  }
  player_.inventory = {};
  spillBlood(state_.effects, player_.position, direction);
  if (player_.masked) dropMask(state_.effects, player_.position, direction, player_.mask);
  state_.sounds.push_back(Sound::DogBite);
  panther.pose = PantherPose::Bite;
  panther.frame = 0;
  panther.speed = 0;
  panther.angle = direction;
}

void WalkSession::throwGuardKnife() {
  auto& guard = state_.hall->guard;
  // Nobody runs away from her knife.
  if (!player_.invulnerable) player_.velocity = {0, 0};
  if (guard.pose != GuardPose::Stand) return;
  guard.direction = directionOf(player_.position - guard.position);
  guard.pose = GuardPose::Throw;
  guard.frame = 0;
  state_.hall->knives.push_back({guard.position, guard.position, guard.direction});
}

void WalkSession::stepThrownKnives() {
  for (auto& knife : state_.hall->knives) {
    knife.previous = knife.position;
    if (!knife.flies) continue;
    constexpr i32 parts = 4;
    for (i32 part = 0; part < parts && knife.flies; ++part) {
      const auto next = knife.position + knifeSpeed / parts * directionVector(knife.direction);
      const auto shape = collisionShape(room_->hall->knifeMask, next, knife.direction);
      const auto area = room_->area();
      if (next.x < area.left || next.x > area.right || next.y < area.top || next.y > area.bottom ||
          std::ranges::any_of(room_->hall->walls, [&](const CollisionBox& wall) { return overlaps(shape, wall); })) {
        knife.flies = false;
        break;
      }
      knife.position = next;
      if (dead() || player_.invulnerable || safeInMansion() || !overlaps(shape, collisionShape(room_->playerMask, player_.position))) continue;
      fall(player_, *room_, state_, 8, 0, knife.direction, 1, 1);
      player_.inventory = {};
      if (player_.masked) dropMask(state_.effects, player_.position, knife.direction, player_.mask);
      state_.sounds.push_back(Sound::Cut);
      // It stays in his back.
      knife.position = {-100, -100};
      knife.flies = false;
    }
  }
  std::erase_if(state_.hall->knives, [](const ThrownKnife& knife) { return knife.position.x < 0; });
}

void WalkSession::stepBodyguard() {
  auto& hall = *state_.hall;
  auto& guard = hall.guard;
  auto& effects = state_.effects;
  const auto& art = *room_->hall;
  guard.previous = guard.position;
  if (guard.pose == GuardPose::Throw && (guard.frame += 0.5F) >= static_cast<f32>(art.guardThrow.size())) {
    guard.pose = GuardPose::Stand;
    guard.frame = 0;
  }
  if (guard.pose == GuardPose::Strike) guard.frame = std::min(static_cast<f32>(art.guard.size() - 1), guard.frame + 0.25F);
  if (hall.phase == HallPhase::Panthers && !dead() && player_.position.y < guard.position.y + 12) {
    // She lets nobody come near the boss.
    throwGuardKnife();
    return;
  }
  if (hall.phase == HallPhase::Choke) {
    chokeBodyguard();
    return;
  }
  if (hall.phase == HallPhase::Crawl) {
    crawlBodyguard();
    return;
  }
  if (hall.phase != HallPhase::Bodyguard) return;

  if (guard.pose == GuardPose::Down) {
    if (guard.speed > 0) {
      const auto next = guard.position + guard.speed * directionVector(guard.direction);
      guard.speed = std::max(0.0F, guard.speed - 0.1F);
      // In the source she slides into walls, where the player cannot get to her any more.
      if (placeFree(player_, ground(), next)) guard.position = next;
      else guard.speed = 0;
      if (guard.speed == 0 && !dead() && !standNear(guard.position, touchDistance - 2)) guard.position = standNear(guard.position, 200).value_or(guard.position);
    }
    if (dead() || glm::distance(guard.position, player_.position) >= touchDistance) return;
    letGoForScene();
    dropSword(effects, guard.position, guard.direction);
    hall.place = player_.position;
    player_.position = guard.position;
    player_.facing = guard.direction;
    guard.speed = 0;
    guard.frame = 0;
    hall.phase = HallPhase::Choke;
    return;
  }
  if (dead() || guard.pose == GuardPose::Strike) {
    guard.speed = 0;
    return;
  }
  if (guard.wait > 0) {
    --guard.wait;
    return;
  }

  // Nothing but a thrown weapon stops her.
  const auto body = collisionShape(art.guardMask, guard.position, guard.direction);
  const auto hit = std::ranges::find_if(state_.weapons, [&](const WeaponDrop& weapon) {
    return weapon.speed > 0 && weapon.used && weapon.kind != WeaponKind::ThrowingKnife &&
           overlaps(body, collisionShape(room_->enemyAssets.weaponMask, weapon.position, weapon.angle));
  });
  if (hit != state_.weapons.end()) {
    guard.pose = GuardPose::Down;
    guard.direction = hit->direction;
    guard.speed = 1.5F;
    hit->direction += 180;
    shakeCamera(effects, 10);
    state_.sounds.insert(state_.sounds.end(), {Sound::Hit, Sound::WallHit});
    splashBlood(effects, guard.position, 6);
    return;
  }
  if (!clearInHall(guard.position, player_.position)) {
    guard.speed = 0;
    guard.stride = 0;
    throwGuardKnife();
    return;
  }
  guard.direction = directionOf(player_.position - guard.position);
  const auto distance = glm::distance(guard.position, player_.position);
  if (guard.pose == GuardPose::Stand) guard.frame = std::min(2.0F, guard.frame + 0.25F);
  if (distance < bladeDistance && !player_.invulnerable) {
    guard.pose = GuardPose::Strike;
    guard.frame = 0.25F;
    guard.speed = 0;
    die(player_, world(), {WeaponKind::Knife, guard.position});
    return;
  }
  guard.speed = std::min(4.0F, distance);
  guard.stride += 1;
  guard.position += guard.speed * directionVector(guard.direction);
}

void WalkSession::chokeBodyguard() {
  auto& hall = *state_.hall;
  auto& guard = hall.guard;
  const auto before = guard.frame;
  guard.frame += 0.2F;
  for (const auto blow : {5.0F, 8.0F, 21.0F, 25.0F}) {
    if (!passes(before, guard.frame, blow)) continue;
    state_.sounds.push_back(Sound::WeaponHit);
    shakeCamera(state_.effects, 5);
  }
  if (passes(before, guard.frame, offFrame)) {
    player_.wounds = 0;
    player_.facing = guard.direction + 180;
    returnFromScene(30);
    player_.velocity = 3.0F * directionVector(player_.facing);
  }
  if (guard.frame < chokeEnd) return;
  hall.phase = HallPhase::Crawl;
  guard.frame = 0;
  guard.wait = 60;
}

void WalkSession::crawlBodyguard() {
  auto& hall = *state_.hall;
  auto& guard = hall.guard;
  const auto& art = *room_->hall;
  if (!guard.crawls) {
    guard.frame += 0.15F;
    if (guard.frame < static_cast<f32>(turnEnd) + 0.25F) return;
    guard.crawls = true;
    guard.frame = 0;
  }
  guard.frame = std::fmod(guard.frame + 0.15F, static_cast<f32>(art.guardCrawl.size()));
  const bool pulls = (guard.frame > 0 && guard.frame < 3) || (guard.frame > 5 && guard.frame < 9) || guard.frame > 12;
  if (pulls) {
    const auto along = directionVector(guard.direction);
    if (!placeFree(player_, ground(), guard.position + 16.0F * along)) guard.direction += 4;
    if (placeFree(player_, ground(), guard.position + 0.5F * along)) guard.position += 0.5F * along;
  }
  if (guard.wait > 0) {
    --guard.wait;
    return;
  }
  if (dead() || glm::distance(guard.position, player_.position) >= touchDistance) return;
  letGoForScene();
  // Her knives fall out of her clothes.
  for (i32 knife = 0; knife < 3; ++knife) {
    const glm::vec2 offset{randomBetween(state_.random, -32, 32), randomBetween(state_.random, -32, 32)};
    const auto place = standNear(guard.position + offset, 60).value_or(guard.position);
    state_.weapons.push_back({WeaponKind::ThrowingKnife, place, 0, 0, randomBetween(state_.random, 0, 360), 1, 1, 0, false, -1});
  }
  hall.energy = randomInt(state_.random, 1, 4);
  hall.place = player_.position;
  player_.position = guard.position;
  player_.facing = guard.direction;
  guard.frame = 3;
  hall.phase = HallPhase::Bash;
}

// The same as with a man on the floor: each click is a blow.
void WalkSession::beatBodyguard(bool pressed) {
  auto& hall = *state_.hall;
  auto& guard = hall.guard;
  if (guard.frame < 3) {
    guard.frame = std::min(3.0F, guard.frame + 0.25F);
    return;
  }
  if (!pressed) return;
  state_.sounds.push_back(Sound::WeaponHit);
  shakeCamera(state_.effects, 3);
  if (hall.energy > 0) {
    --hall.energy;
    guard.frame = 0;
    return;
  }
  state_.sounds.insert(state_.sounds.end(), {Sound::Hit, Sound::Punch});
  shakeCamera(state_.effects, 5);
  addBloodPool(state_.effects, guard.position + glm::vec2(20, 24) * directionVector(guard.direction));
  player_.wounds = 0;
  player_.facing = guard.direction + 180;
  returnFromScene(30);
  hall.phase = HallPhase::Impressed;
  talk_.sayAsBoss(player_, BossTalk::BossIsImpressed, {texts().speeches->boss_is_impressed, Face::Boss});
}

void WalkSession::stepLastBoss() {
  auto& hall = *state_.hall;
  auto& effects = state_.effects;
  const auto& art = *room_->hall;
  const auto pose = [&](BossPose next) {
    hall.pose = next;
    hall.frame = 0;
  };
  if (hall.push > 0) {
    hall.boss.y -= hall.push;
    hall.chairShift -= hall.push;
    hall.push = hall.push > 0.15F ? hall.push - 0.1F : 0;
    if (hall.push == 0) {
      room_->updateGeometry(state_);
      // Nobody may stay inside the chair.
      if (!placeFree(player_, ground(), player_.position)) player_.position = standNear(player_.position, 100).value_or(player_.position);
    }
  }

  // Only her knives reach his hands.
  const bool twoGuns = hall.pose == BossPose::Shoot || hall.pose == BossPose::Reload;
  const bool oneGun = hall.pose == BossPose::ShootOne || hall.pose == BossPose::ReloadOne;
  if (twoGuns || oneGun) {
    const auto body = collisionShape(twoGuns ? art.bothGunsMask : art.oneGunMask, hall.boss, hall.angle);
    const auto knife = std::ranges::find_if(state_.weapons, [&](const WeaponDrop& weapon) {
      return weapon.speed > 0 && weapon.kind == WeaponKind::ThrowingKnife && overlaps(body, collisionShape(room_->enemyAssets.weaponMask, weapon.position, weapon.angle));
    });
    if (knife != state_.weapons.end()) {
      const auto side = twoGuns ? -12.0F : 12.0F;
      const auto hand = hall.boss + glm::vec2(side, 0);
      squirtBlood(effects, hand, knife->direction, 20, 5);
      state_.weapons.erase(knife);
      state_.weapons.push_back(spawnWeaponDrop(WeaponKind::SubmachineGun, hand, twoGuns ? randomBetween(state_.random, 160, 200) : randomBetween(state_.random, -20, 20), 1.5F, 0, state_.random));
      state_.sounds.push_back(Sound::Cut);
      hall.angle = 0;
      pose(twoGuns ? BossPose::Hit : BossPose::HitAgain);
    }
  }

  const auto shoot = [&](f32 side, f32 shellSide) {
    if (hall.ammo <= 0) return false;
    --hall.ammo;
    const auto muzzle = hall.boss + 32.0F * directionVector(hall.angle - 90 - 10 * side);
    const auto direction = hall.angle - 90;
    state_.bullets.push_back({muzzle, muzzle, muzzle, direction, 12, true});
    state_.sounds.push_back(Sound::SubmachineGun);
    hall.angle += randomBetween(state_.random, -3, 3);
    ejectShell(effects, EffectSprite::PistolShell, hall.boss + 24.0F * directionVector(hall.angle - 90 + 5 * shellSide), hall.angle - 70 - 70 * shellSide);
    return true;
  };
  const auto dropMagazine = [&](f32 turn, f32 direction) {
    ejectShell(effects, EffectSprite::Magazine, hall.boss + 24.0F * directionVector(hall.angle + turn), hall.angle + direction);
  };
  const auto aim = [&] { hall.angle = turnToward(hall.angle, directionOf(player_.position - hall.boss) + 90, 4); };
  const auto before = hall.frame;
  switch (hall.pose) {
    case BossPose::Draw:
      hall.frame += 0.2F;
      if (hall.frame >= static_cast<f32>(art.draw.size() - 1)) pose(BossPose::Shoot);
      break;
    case BossPose::Shoot:
    case BossPose::ShootOne: {
      const bool both = hall.pose == BossPose::Shoot;
      const auto length = static_cast<f32>(both ? art.shoot.size() : art.shootOne.size());
      hall.frame += 0.5F;
      if (hall.frame >= length) hall.frame = 0;
      aim();
      // One gun after the other. The last one throws its shells to the other side.
      if ((hall.frame == 1 && !shoot(both ? 1 : -1, 1)) || (hall.frame == 3 && !shoot(-1, -1))) pose(both ? BossPose::Reload : BossPose::ReloadOne);
      break;
    }
    case BossPose::Reload:
    case BossPose::ReloadOne: {
      const bool both = hall.pose == BossPose::Reload;
      hall.frame += 0.15F;
      if (passes(before, hall.frame, 1)) {
        if (both) dropMagazine(75, 0);
        else dropMagazine(-75, 0);
      }
      if (!both && passes(before, hall.frame, 2)) dropMagazine(105, -140);
      if (hall.frame < static_cast<f32>(art.reload.size() - 1)) break;
      hall.ammo = both ? 40 : 20;
      pose(both ? BossPose::Shoot : BossPose::ShootOne);
      break;
    }
    case BossPose::Hit:
      hall.frame += 0.2F;
      if (hall.frame >= static_cast<f32>(art.hit.size() - 1)) pose(BossPose::ShootOne);
      break;
    case BossPose::HitAgain:
      hall.frame = std::min(static_cast<f32>(art.hitAgain.size() - 1), hall.frame + 0.2F);
      if (hall.frame < static_cast<f32>(art.hitAgain.size() - 1)) break;
      letGoForScene();
      hall.phase = HallPhase::Despair;
      talk_.sayAsBoss(player_, BossTalk::BossGivesUp, {texts().speeches->boss_gives_up, Face::BossMad});
      break;
    case BossPose::Idle:
    case BossPose::Die: break;
  }
}

void WalkSession::endLastBoss() {
  auto& hall = *state_.hall;
  auto& effects = state_.effects;
  const auto last = static_cast<f32>(room_->hall->die.size() - 1);
  hall.frame = std::min(last, hall.frame + 0.2F);
  if (hall.frame > 12 && !hall.shotHimself) {
    hall.shotHimself = true;
    spillBlood(effects, hall.boss, 0, {.sprays = 8, .drops = 4, .clouds = 4});
    shakeCamera(effects, 10);
    // The bullet leaves his head on the other side. It cannot hit the player.
    const auto wound = hall.boss + glm::vec2(12, 0);
    state_.bullets.push_back({wound, wound, wound, 0, 12});
    state_.sounds.insert(state_.sounds.end(), {Sound::Magnum, Sound::MissionClear});
    hud_.showChapterClear();
  }
  if (hall.frame < last) return;
  const auto hand = hall.boss - glm::vec2(12, 0);
  hall.revolver = Revolver{.position = hand, .previous = hand, .direction = 170, .angle = randomBetween(state_.random, 0, 360), .spin = randomInt(state_.random, 0, 1) == 0 ? -1.0F : 1.0F};
  returnFromScene();
  hall.phase = HallPhase::Silence;
  hall.wait = 180;
}

bool WalkSession::reachesLastGun() const {
  constexpr f32 distance = 20;
  return state_.hall && state_.hall->phase == HallPhase::GunLeft && glm::distance(state_.hall->revolver->position, player_.position) < distance;
}

bool WalkSession::takeLastGun(const WalkInput& input) {
  if (!reachesLastGun() || !(input.attackPressed || input.secondaryPressed || input.executePressed)) return false;
  letGoForScene();
  player_.inventory.lastGun = true;
  state_.hall->revolver.reset();
  state_.hall->phase = HallPhase::Armed;
  state_.sounds.push_back(Sound::PickUp);
  return true;
}

void WalkSession::appendHallDraws(std::vector<SpriteDraw>& draws) const {
  if (!state_.hall) return;
  const auto& hall = *state_.hall;
  const auto& art = *room_->hall;
  const auto ticks = static_cast<f32>(state_.effects.ticks);
  const auto at = [](const std::vector<SpriteDraw>& frames, f32 frame) -> const SpriteDraw& {
    return frames[std::min(static_cast<usize>(std::max(frame, 0.0F)), frames.size() - 1)];
  };
  const auto placed = [](SpriteDraw pose, glm::vec2 position, f32 rotation) {
    pose.position = position;
    pose.rotation = rotation;
    return pose;
  };
  const auto shaded = [&](const SpriteDraw& pose, glm::vec2 position, f32 rotation) {
    auto shade = placed(pose, position + glm::vec2(1, 1), rotation);
    shade.color = 0x80000000;
    draws.push_back(std::move(shade));
    draws.push_back(placed(pose, position, rotation));
  };
  const auto point = [&](glm::vec2 place, f32 angle = 0) {
    auto arrow = art.arrow;
    arrow.position = place;
    arrow.rotation = angle;
    draws.push_back(std::move(arrow));
  };

  const auto corner = view_.camera.center.x + view_.camera.center.y;
  for (const auto& glimmer : art.glimmers) {
    const auto frame = std::fmod(glimmer.frame + ticks * 0.05F + corner * 0.1F, static_cast<f32>(art.glimmer.size()));
    draws.push_back(placed(at(art.glimmer, frame), glimmer.position, glimmer.angle + corner * 0.02F));
  }

  draws.push_back(art.chair);
  draws.back().position.y += hall.boss.y - art.boss.y;
  const bool alone = dead() && hall.phase == HallPhase::Boss;
  const auto& boss = alone ? art.idle.front() :
                     hall.pose == BossPose::Idle ? at(art.idle, hall.frame) : hall.pose == BossPose::Draw ? at(art.draw, hall.frame) :
                     hall.pose == BossPose::Shoot ? at(art.shoot, hall.frame) : hall.pose == BossPose::Reload ? at(art.reload, hall.frame) :
                     hall.pose == BossPose::Hit ? at(art.hit, hall.frame) : hall.pose == BossPose::ShootOne ? at(art.shootOne, hall.frame) :
                     hall.pose == BossPose::ReloadOne ? at(art.reloadOne, hall.frame) : hall.pose == BossPose::HitAgain ? at(art.hitAgain, hall.frame) : at(art.die, hall.frame);
  draws.push_back(placed(boss, hall.boss, alone ? 0 : hall.angle));

  for (const auto& panther : hall.panthers) {
    const auto& frames = panther.pose == PantherPose::Sit ? art.sit : panther.pose == PantherPose::Walk ? art.walk : panther.pose == PantherPose::Run ? art.run :
                         panther.pose == PantherPose::StrikeBack ? art.strikeBack : panther.pose == PantherPose::Bite ? art.bite : art.dead;
    shaded(at(frames, panther.frame), panther.position, panther.angle);
  }

  const auto& guard = hall.guard;
  if (hall.phase < HallPhase::Choke) {
    if (guard.pose == GuardPose::Down) {
      shaded(art.guardDown, guard.position, guard.direction);
    } else {
      if (guard.speed > 0) draws.push_back(placed(art.guardLegs[static_cast<usize>(guard.stride) % art.guardLegs.size()], guard.position, guard.direction));
      shaded(guard.pose == GuardPose::Throw ? at(art.guardThrow, guard.frame) : at(art.guard, guard.frame), guard.position, guard.direction);
    }
  } else if (hall.phase == HallPhase::Choke && !hall.chokes()) {
    shaded(at(art.choke, guard.frame), guard.position, guard.direction);
  } else if (hall.phase == HallPhase::Crawl) {
    shaded(at(guard.crawls ? art.guardCrawl : art.guardTurn, guard.frame), guard.position, guard.direction);
  } else if (hall.phase > HallPhase::Bash) {
    shaded(art.guardDead, guard.position, guard.direction);
  }
  for (const auto& knife : hall.knives) draws.push_back(placed(art.knife, knife.position, knife.direction));

  auto phone = art.phone[hall.phase == HallPhase::Call ? 1 : 0];
  auto shade = phone;
  shade.color = 0x80000000;
  draws.push_back(std::move(shade));
  phone.position -= glm::vec2(1, 1);
  draws.push_back(std::move(phone));
  const auto wave = 3 * gm::cosine(ticks * 8);
  if (hall.phase == HallPhase::Ringing && hall.ringSteps >= firstRing) point(art.phone.front().position + glm::vec2(0, 12 + wave), 180);
  if (hall.revolver) {
    const auto& revolver = *hall.revolver;
    auto gun = placed(room_->lastGun->gun, revolver.position, revolver.angle);
    appendTreasure(draws, std::move(gun), ticks * 8);
    if (hall.phase == HallPhase::GunLeft) point(revolver.position + glm::vec2(0, wave - 16));
  }

  // The player needs these weapons, wherever they lie.
  if (dead()) return;
  const bool trophy = hall.phase < HallPhase::Choke;
  const bool knives = hall.phase == HallPhase::Impressed || hall.phase == HallPhase::Boss;
  for (const auto& weapon : state_.weapons) {
    if (weapon.speed > 0 || !(weapon.kind == WeaponKind::Trophy ? trophy : weapon.kind == WeaponKind::ThrowingKnife && knives)) continue;
    point(weapon.position + glm::vec2(0, 3 * gm::cosine(ticks * 6) - 16));
  }
}

}
