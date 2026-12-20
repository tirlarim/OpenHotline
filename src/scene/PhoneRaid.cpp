#include "PhoneRaid.hpp"

#include "Angles.hpp"
#include "EnemyRules.hpp"
#include "PlayerMovement.hpp"
#include "Texts.hpp"
#include "WalkSession.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>

namespace oh {
namespace {

// Closer than this they back away, and the executive begs for his life.
constexpr f32 personalSpace = 64;
constexpr f32 strideSpeed = 0.1F;
constexpr f32 cleaverReach = 16;
// The hands of the biker need a moment after a scene.
constexpr i32 sceneReload = 20;

// The place behind the desk, in front of the computer.
constexpr glm::vec2 seat{12, -26};
constexpr f32 seatWidth = 6;
constexpr i32 typingSteps = 120;

constexpr glm::vec2 intruderStart{320, 40};
constexpr f32 talkingDistance = 80;
constexpr f32 bagDistance = 12;
constexpr f32 clubDistance = 12;
constexpr f32 intruderSpeed = 3;
constexpr f32 kneelEnd = 4;
constexpr f32 kickHit = 5;
constexpr f32 kickEnd = 9;

void appendWithShadow(std::vector<SpriteDraw>& draws, SpriteDraw pose) {
  auto shade = pose;
  shade.position += glm::vec2(1, 1);
  shade.color = 0x80000000;
  draws.push_back(std::move(shade));
  draws.push_back(std::move(pose));
}

SpriteDraw placed(const std::vector<SpriteDraw>& frames, f32 frame, glm::vec2 position, f32 direction, f32 scaleY = 1) {
  auto pose = frames[static_cast<usize>(std::max(0.0F, frame)) % frames.size()];
  pose.position = position;
  pose.rotation = direction;
  pose.scale.y = scaleY;
  return pose;
}

// Nobody from the company opens a door. In the source two of them walk through closed ones.
bool roomFor(const EnemyEnvironment& world, const CollisionShape& shape) {
  if (!freePosition(world, shape)) return false;
  for (usize door = 0; door < world.doors.size(); ++door) {
    if (overlaps(shape, world.doors[door].shape(world.room.doors[door]))) return false;
  }
  return true;
}

// Slides in one direction and loses speed. A wall ends it.
void slide(const EnemyEnvironment& world, CollisionBox mask, glm::vec2& position, glm::vec2& velocity, f32 friction) {
  const auto speed = glm::length(velocity);
  if (speed == 0) return;
  velocity *= std::max(0.0F, speed - friction) / speed;
  if (freePosition(world, collisionShape(mask, position + velocity))) position += velocity;
  else velocity = {0, 0};
}

}

void WalkSession::phoneRaidHolds(SceneHold& hold) const {
  if (room_->id == RoomId::PhoneRaidOffice) hold.storyHud = hold.showsArms = true;
  if (!state_.phoneRaid) return;
  const auto& raid = *state_.phoneRaid;
  if (raid.sits() || raid.phase == PhoneRaidPhase::Warning || (raid.phase == PhoneRaidPhase::Beaten && raid.frame < kneelEnd) || raid.kicks()) {
    hold.locked = hold.looks = hold.viewStands = true;
  }
  // Here he stays, and the view comes back to him.
  if (raid.phase == PhoneRaidPhase::Plea || raid.phase == PhoneRaidPhase::Warning) hold.viewReturns = true;
  if (raidTurnsPlayer()) hold.turned = hold.keepsFacing = true;
}

bool WalkSession::raidTurnsPlayer() const {
  return state_.phoneRaid && (state_.phoneRaid->sits() || state_.phoneRaid->kicks());
}

bool WalkSession::followIntruder() {
  if (!state_.phoneRaid || state_.phoneRaid->phase != PhoneRaidPhase::Arrival) return false;
  const auto place = state_.phoneRaid->intruder->position;
  const auto offset = place - glm::vec2(room_->scenery.camera.width, room_->scenery.camera.height) * 0.5F;
  view_.camera.center = glm::mix(view_.camera.center, place, 0.1F);
  view_.camera.angle = glm::length(offset) * std::sin(2 * std::atan2(offset.y, offset.x)) / 160;
  return true;
}

void WalkSession::putCleaverAway() {
  state_.phoneRaid->handsFree = true;
  player_.attacking = false;
  player_.reload = sceneReload;
}

void WalkSession::killOfficeWorker(OfficeWorker& person, f32 direction, bool stabbed) {
  auto& raid = *state_.phoneRaid;
  const bool employee = person.role == OfficeRole::Employee;
  // The source lets the knives fly through everybody but the employees.
  const bool knife = stabbed && employee;
  const auto& frames = knife ? room_->phoneRaid->stabbed : room_->phoneRaid->looks[static_cast<usize>(person.role)].dead;
  auto& random = state_.random;
  person.body = OfficeWorker::Body{.frame = randomInt(random, 0, static_cast<i32>(frames.size()) - 1), .stabbed = knife,
                                   .scaleY = randomInt(random, 0, 1) == 0 ? -1.0F : 1.0F};
  person.direction = direction;
  person.speed = employee ? 1.5F : 2.0F;
  if (stabbed) {
    spillBlood(state_.effects, person.position, direction, {.sprays = 2, .drops = 1, .clouds = 1});
    state_.sounds.push_back(Sound::Cut);
  } else {
    spillBlood(state_.effects, person.position, direction);
    if (employee) cutOffEmployee(state_.effects, person.body->frame, person.position, direction, person.body->scaleY < 0);
    state_.sounds.insert(state_.sounds.end(), {Sound::Cut, Sound::Hit});
  }
  if (person.role != OfficeRole::Executive) return;
  // A knife in the air can still hit him while he begs.
  if (raid.phase == PhoneRaidPhase::Plea) conversation_.reset();
  raid.phase = PhoneRaidPhase::Desk;
  putCleaverAway();
}

void WalkSession::stepOfficeWorkers() {
  if (!state_.phoneRaid) return;
  auto& raid = *state_.phoneRaid;
  const auto mask = room_->phoneRaid->mask;
  const EnemyEnvironment world{*room_, room_->geometry(state_), state_.doors, true, state_.shutExits};
  const auto ahead = directionVector(player_.facing);
  const bool cuts = player_.attacking && !player_.throwsKnife && !dead() && !executing();
  for (auto& person : raid.people) {
    person.previous = person.position;
    const auto fits = [&](glm::vec2 place) { return roomFor(world, collisionShape(mask, place)); };
    if (person.body) {
      auto velocity = person.speed * directionVector(person.direction);
      slide(world, mask, person.position, velocity, 0.1F);
      person.speed = glm::length(velocity);
      continue;
    }
    if (dead()) continue;
    if (person.check > 0) {
      --person.check;
    } else {
      person.check = 5;
      if (noticedFrom(person.position, mask, 1'000)) person.alert = true;
    }
    const auto away = person.position - player_.position;
    const auto distance = glm::length(away);
    if (person.alert) {
      const bool executive = person.role == OfficeRole::Executive;
      if (executive && raid.phase == PhoneRaidPhase::Executive && distance < personalSpace) {
        raid.phase = PhoneRaidPhase::Plea;
        putCleaverAway();
        say({texts().speeches->executive_pleads, Face::Executive});
      }
      if (distance > 0 && distance < personalSpace && !(executive && raid.phase == PhoneRaidPhase::Plea)) {
        person.direction = directionOf(-away);
        const auto step = away / distance;
        for (const auto part : {glm::vec2(step.x, 0), glm::vec2(0, step.y)}) {
          if (fits(person.position + part)) person.position += part;
        }
        person.frame += strideSpeed;
      }
      if (distance > 0) person.direction = turnToward(person.direction, directionOf(-away), 6);
    } else {
      if (--person.wait <= 0) {
        person.wait = randomInt(state_.random, 60, 119);
        person.direction = randomBetween(state_.random, 0, 360);
        person.speed = static_cast<f32>(randomInt(state_.random, 0, 1));
        if (person.speed == 0) person.frame = 0;
      }
      if (person.speed > 0) {
        person.frame += strideSpeed;
        auto velocity = directionVector(person.direction);
        const auto blocked = [&](glm::vec2 move) { return !fits(person.position + move * 4.0F); };
        if (blocked(velocity)) velocity = turnBack(velocity, blocked);
        if (velocity == glm::vec2(0)) {
          person.speed = person.frame = 0;
        } else {
          person.direction = directionOf(velocity);
          if (fits(person.position + velocity)) person.position += velocity;
        }
      }
    }
    if (!cuts || raid.phase == PhoneRaidPhase::Plea) continue;
    const auto body = collisionShape(mask, person.position);
    const bool reached = overlaps(collisionShape(room_->playerMask, player_.position + cleaverReach * ahead), body) || overlaps(collisionShape(room_->playerMask, player_.position), body);
    if (reached && combatLineClear(*room_, state_, player_.position, person.position)) killOfficeWorker(person, directionOf(person.position - player_.position), false);
  }
}

bool WalkSession::knifeHitsOffice(const RiderKnife& knife) {
  if (!state_.phoneRaid) return false;
  auto& raid = *state_.phoneRaid;
  const auto mask = room_->phoneRaid->mask;
  const auto blade = collisionShape(room_->rider->knifeMask, knife.position, knife.angle);
  const bool fights = raid.phase == PhoneRaidPhase::Arming || raid.phase == PhoneRaidPhase::Fight;
  if (fights && overlaps(blade, collisionShape(mask, raid.intruder->position))) {
    beatIntruder(knife.direction);
    return true;
  }
  for (auto& person : raid.people) {
    if (person.body || !overlaps(blade, collisionShape(mask, person.position))) continue;
    killOfficeWorker(person, knife.direction, true);
    return true;
  }
  return false;
}

// objCeoTable, objPlayerBikerHack and objPlayerBikerKick.
void WalkSession::stepPhoneRaid(const WalkInput& input) {
  if (!state_.phoneRaid) return;
  auto& raid = *state_.phoneRaid;
  using Phase = PhoneRaidPhase;
  switch (raid.phase) {
    case Phase::Plea:
      if (talking()) break;
      raid.phase = Phase::Doomed;
      raid.handsFree = false;
      break;
    case Phase::Desk: {
      if (talking() || executing() || !(input.attackPressed || input.secondaryPressed || input.executePressed)) break;
      const auto& office = *room_->phoneRaid->office;
      auto behind = office.deskBounds;
      behind.top -= 8;
      behind.bottom -= 8;
      if (std::abs(player_.position.x - office.desk.x - seat.x) >= seatWidth || !overlaps(collisionShape(room_->playerMask, player_.position), behind)) break;
      raid.phase = Phase::Computer;
      raid.wait = typingSteps;
      raid.frame = 0;
      putCleaverAway();
      player_.position = office.desk + seat;
      player_.velocity = {0, 0};
      player_.facing = player_.strideDirection = 270;
      break;
    }
    case Phase::Computer:
    case Phase::Address:
      raid.frame += 0.25F;
      if (raid.phase == Phase::Computer) {
        if (--raid.wait > 0) break;
        say({texts().speeches->biker_finds_address, Face::Biker});
        raid.phase = Phase::Address;
      } else if (!talking()) {
        raid.phase = Phase::Arrival;
        raid.intruder = Intruder{.position = intruderStart, .previous = intruderStart};
      }
      break;
    case Phase::Arrival:
      raid.frame += 0.25F;
      if (raid.intruder->position.y < player_.position.y - talkingDistance) break;
      raid.phase = Phase::Warning;
      barDoors(true);
      sayAsBoss(BossTalk::BikerWarns, {texts().speeches->biker_warns, Face::Biker});
      break;
    case Phase::Warning:
      if (talking()) break;
      raid.phase = Phase::Arming;
      raid.handsFree = false;
      player_.reload = sceneReload;
      break;
    case Phase::Beaten: {
      const auto& intruder = *raid.intruder;
      if (intruder.velocity != glm::vec2(0)) break;
      raid.frame = std::min(kneelEnd, raid.frame + 0.15F);
      if (raid.frame < kneelEnd || !overlaps(collisionShape(room_->playerMask, player_.position), collisionShape(room_->phoneRaid->mask, intruder.position))) break;
      raid.phase = Phase::Kick;
      raid.frame = 0;
      raid.kickPlace = player_.position;
      putCleaverAway();
      player_.velocity = {0, 0};
      if (intruder.position != player_.position) player_.facing = directionOf(intruder.position - player_.position);
      break;
    }
    case Phase::Kick:
      raid.frame += 0.2F;
      if (raid.frame >= kickHit && !raid.struck) {
        raid.struck = true;
        raid.intruder->direction = player_.facing;
        raid.intruder->velocity = intruderSpeed * directionVector(player_.facing);
        raid.intruder->frame = 0;
        state_.sounds.push_back(Sound::DoorHit);
      }
      if (raid.frame < kickEnd) break;
      raid.phase = Phase::Approach;
      raid.frame = 0;
      break;
    case Phase::Approach: {
      const auto way = raid.intruder->position - player_.position;
      const auto distance = glm::length(way);
      raid.frame += 0.15F;
      if (distance >= 2) {
        player_.facing = player_.strideDirection = directionOf(way);
        player_.position += way / distance;
        break;
      }
      raid.phase = Phase::Mockery;
      raid.frame = 0;
      sayAsBoss(BossTalk::BikerMocks, {texts().speeches->biker_mocks, Face::Biker});
      break;
    }
    case Phase::Mockery:
      if (!talking()) raid.phase = Phase::LastKick;
      break;
    case Phase::LastKick: {
      auto& intruder = *raid.intruder;
      raid.frame += 0.25F;
      if (raid.frame >= kickHit && intruder.frame == 0) {
        intruder.frame = 1;
        state_.sounds.insert(state_.sounds.end(), {Sound::Punch, Sound::Hit});
        shakeCamera(state_.effects, 8);
        pierceBody(state_.effects, intruder.position + 21.0F * directionVector(intruder.direction), 3);
      }
      if (intruder.frame > 0) intruder.frame = std::min(3.0F, intruder.frame + 0.25F);
      if (raid.frame < kickEnd) break;
      raid.phase = Phase::Open;
      raid.handsFree = false;
      player_.reload = sceneReload;
      if (!placeFree(player_, ground(), player_.position)) player_.position = raid.kickPlace;
      barDoors(false);
      completeMission();
      break;
    }
    case Phase::Open:
    case Phase::Executive:
    case Phase::Doomed:
    case Phase::Arming:
    case Phase::Fight:
    case Phase::Revenge: break;
  }
}

void WalkSession::beatIntruder(f32 away) {
  auto& raid = *state_.phoneRaid;
  auto& intruder = *raid.intruder;
  spillBlood(state_.effects, intruder.position, away);
  dropMask(state_.effects, intruder.position, away, richardMask);
  state_.sounds.insert(state_.sounds.end(), {Sound::Cut, Sound::DoorHit, Sound::Hit});
  intruder.velocity = intruderSpeed * directionVector(away);
  intruder.direction = away + 180;
  intruder.swing.reset();
  raid.phase = PhoneRaidPhase::Beaten;
  raid.frame = 0;
  putCleaverAway();
}

// objPlayerBoss. In the source he runs straight through the desk. Here he goes around it.
void WalkSession::chaseBiker(Intruder& intruder) {
  const EnemyEnvironment world{*room_, room_->geometry(state_), state_.doors};
  const auto mask = room_->phoneRaid->mask;
  const auto fits = [&](glm::vec2 place) { return freePosition(world, collisionShape(mask, place)); };
  const auto way = player_.position - intruder.position;
  const auto distance = glm::length(way);
  bool clear = true;
  for (f32 passed = 4; clear && passed < distance; passed += 4) clear = fits(intruder.position + way / distance * passed);
  const auto path = clear ? std::vector<glm::vec2>{} : world.geometry.navigation.path(intruder.position, player_.position);
  if (!path.empty() && path.front() != intruder.position) {
    intruder.velocity = intruderSpeed * glm::normalize(path.front() - intruder.position);
  } else if (distance > 0) {
    intruder.velocity += 0.5F * way / distance;
    if (const auto speed = glm::length(intruder.velocity); speed > intruderSpeed) intruder.velocity *= intruderSpeed / speed;
  }
  for (const auto part : {glm::vec2(intruder.velocity.x, 0), glm::vec2(0, intruder.velocity.y)}) {
    if (fits(intruder.position + part)) intruder.position += part;
  }
  if (intruder.velocity != glm::vec2(0)) intruder.direction = directionOf(intruder.velocity);
}

std::optional<EnemyHit> WalkSession::stepIntruder() {
  if (!state_.phoneRaid || !state_.phoneRaid->intruder) return std::nullopt;
  auto& raid = *state_.phoneRaid;
  auto& intruder = *raid.intruder;
  const auto& art = *room_->phoneRaid->office;
  const auto mask = room_->phoneRaid->mask;
  using Phase = PhoneRaidPhase;
  const EnemyEnvironment world{*room_, room_->geometry(state_), state_.doors};
  intruder.previous = intruder.position;
  if (intruder.swing && (*intruder.swing += 0.5F) >= static_cast<f32>(art.swing.size())) {
    intruder.swing.reset();
    intruder.scaleY = -intruder.scaleY;
  }
  const auto walk = [&] {
    const auto speed = glm::length(intruder.velocity);
    intruder.stride = speed > 0 ? intruder.stride + speed * 0.25F : 0;
    intruder.frame += speed * 0.1F;
  };
  if (raid.phase == Phase::Arrival) {
    intruder.velocity = {0, 1};
    intruder.position += intruder.velocity;
    walk();
    intruder.frame += 0.05F;
    // He pushes the doors open. In the source he walks through them.
    for (usize index = 0; index < state_.doors.size(); ++index) {
      state_.doors[index].contactEnemy(room_->doors[index], intruder.position, collisionShape(mask, intruder.position), true);
    }
    return std::nullopt;
  }
  if (raid.phase == Phase::Warning) {
    intruder.velocity = {0, 0};
    intruder.stride = 0;
    return std::nullopt;
  }
  if (raid.phase != Phase::Arming && raid.phase != Phase::Fight) {
    slide(world, mask, intruder.position, intruder.velocity, raid.phase == Phase::Revenge ? 0.35F : 0.25F);
    if (raid.phase == Phase::Revenge) walk();
    return std::nullopt;
  }

  if (raid.phase == Phase::Arming) {
    const auto way = art.bagPosition - intruder.position;
    const auto distance = glm::length(way);
    if (distance > bagDistance) {
      intruder.velocity = way / distance * std::min(intruderSpeed, glm::length(intruder.velocity) + 0.5F);
      intruder.position += intruder.velocity;
      intruder.direction = directionOf(way);
    } else {
      raid.phase = Phase::Fight;
      raid.bagOpen = true;
      state_.sounds.push_back(Sound::PickUp);
    }
  } else {
    chaseBiker(intruder);
    if (glm::distance(intruder.position, player_.position) < clubDistance) {
      if (!intruder.swing) {
        intruder.swing = 0.0F;
        state_.sounds.push_back(Sound::Swing);
      }
      if (!player_.invulnerable) {
        raid.phase = Phase::Revenge;
        return EnemyHit{WeaponKind::Club, intruder.position};
      }
    }
  }
  walk();
  const auto blow = collisionShape(room_->playerMask, player_.position + cleaverReach * directionVector(player_.facing));
  if (player_.attacking && !player_.throwsKnife && overlaps(blow, collisionShape(mask, intruder.position))) beatIntruder(directionOf(intruder.position - player_.position));
  return std::nullopt;
}

void WalkSession::appendIntruderDraws(std::vector<SpriteDraw>& draws) const {
  const auto& raid = *state_.phoneRaid;
  const auto& intruder = *raid.intruder;
  const auto& art = *room_->phoneRaid->office;
  appendLight(draws, intruder.position, (raid.struck ? art.stomped : art.walk).front().depth, 1'000);
  if (raid.struck) {
    appendWithShadow(draws, placed(art.stomped, intruder.frame, intruder.position, intruder.direction));
    return;
  }
  if (raid.phase == PhoneRaidPhase::Beaten || raid.phase == PhoneRaidPhase::Kick) {
    const auto frame = raid.phase == PhoneRaidPhase::Kick ? kneelEnd : raid.frame;
    appendWithShadow(draws, placed(art.kneel, frame, intruder.position, intruder.direction));
    return;
  }
  appendWithShadow(draws, placed(art.legs, intruder.stride, intruder.position, intruder.direction));
  const auto& frames = intruder.swing ? art.swing : raid.bagOpen ? art.walkClub : art.walk;
  const auto frame = intruder.swing.value_or(intruder.frame);
  appendWithShadow(draws, placed(frames, frame, intruder.position, intruder.direction, intruder.scaleY));
  auto mask = art.head;
  mask.origin -= maskOffset(intruder.swing ? MaskPose::Swing : MaskPose::Walk, static_cast<usize>(frame) % frames.size());
  mask.position = intruder.position;
  mask.rotation = intruder.direction;
  mask.scale.y = intruder.scaleY;
  auto shade = mask;
  shade.position += glm::vec2(1, 1);
  shade.color = 0x40000000;
  draws.push_back(std::move(shade));
  draws.push_back(std::move(mask));
}

void WalkSession::appendPhoneRaidDraws(std::vector<SpriteDraw>& draws) const {
  if (!state_.phoneRaid) return;
  const auto& raid = *state_.phoneRaid;
  const auto& art = *room_->phoneRaid;
  if (const auto& office = art.office) {
    appendWithShadow(draws, office->bag[raid.bagOpen ? 1 : 0]);
    if (raid.phase == PhoneRaidPhase::Desk) {
      auto arrow = office->arrow;
      arrow.position.y += 3 * directionVector(static_cast<f32>(state_.effects.ticks) * 3).x;
      draws.push_back(std::move(arrow));
    }
  }
  for (usize index = 0; index < raid.people.size(); ++index) {
    const auto& person = raid.people[index];
    const auto& look = art.looks[static_cast<usize>(person.role)];
    if (person.body) {
      const auto& frames = person.body->stabbed ? art.stabbed : look.dead;
      appendWithShadow(draws, placed(frames, static_cast<f32>(person.body->frame), person.position, person.direction, person.body->scaleY));
      continue;
    }
    appendLight(draws, person.position, look.walk.front().depth, index + 1);
    appendWithShadow(draws, placed(look.legs, person.frame * 2, person.position, person.direction));
    appendWithShadow(draws, placed(look.walk, person.frame, person.position, person.direction));
  }
  if (raid.intruder) appendIntruderDraws(draws);
}

// The biker at the computer and during his kicks.
void WalkSession::appendRaidRider(std::vector<SpriteDraw>& draws) const {
  const auto& raid = *state_.phoneRaid;
  const auto& art = *room_->phoneRaid->office;
  const bool walks = raid.phase == PhoneRaidPhase::Approach || raid.phase == PhoneRaidPhase::Mockery;
  if (raid.sits()) {
    appendWithShadow(draws, placed(art.computer, raid.frame, player_.position, 0));
    return;
  }
  appendLight(draws, player_.position, art.kick.front().depth, 0);
  // The source forgets his legs while he walks here.
  appendWithShadow(draws, placed(room_->legs, walks ? raid.frame * 1.7F : 0, player_.position, player_.facing));
  const auto last = static_cast<f32>(art.kick.size() - 1);
  appendWithShadow(draws, walks ? placed(room_->rider->unarmed, raid.frame, player_.position, player_.facing) : placed(art.kick, std::min(last, raid.frame), player_.position, player_.facing));
}

}
