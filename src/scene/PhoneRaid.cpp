#include "PhoneRaid.hpp"

#include "Angles.hpp"
#include "Blend.hpp"
#include "Effects.hpp"
#include "EnemyRules.hpp"
#include "Hud.hpp"
#include "Mission.hpp"
#include "Player.hpp"
#include "PlayerMovement.hpp"
#include "PlayerView.hpp"
#include "Rider.hpp"
#include "Talk.hpp"
#include "Texts.hpp"
#include "WalkRoom.hpp"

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

xyz::polymorphic<Scene> PhoneRaidArt::start(WalkRoomState& state) const {
  auto scene = makeScene<PhoneRaidScene>(*this);
  auto& raid = dynamic_cast<PhoneRaidScene&>(*scene).raid;
  for (const auto& [role, place] : people) {
    if (role == OfficeRole::Executive) raid.phase = PhoneRaidPhase::Executive;
    raid.people.push_back({.role = role, .position = place, .previous = place, .direction = std::uniform_real_distribution<f32>(0, 360)(state.random),
                           .speed = static_cast<f32>(std::uniform_int_distribution<i32>(0, 1)(state.random)),
                           .wait = std::uniform_int_distribution<i32>(60, 119)(state.random), .check = std::uniform_int_distribution<i32>(0, 7)(state.random)});
  }
  return scene;
}

void PhoneRaidArt::depths(std::vector<i32>& depths) const {
  for (const auto* draw : {&looks.front().walk.front(), &stabbed.front()}) depths.push_back(draw->depth);
  if (!office) return;
  for (const auto* draw : {&office->bag.front(), &office->arrow, &office->computer.front(), &office->kick.front(), &office->walk.front(), &office->stomped.front()}) depths.push_back(draw->depth);
}

void PhoneRaidScene::hold(SceneHold& hold, const SceneFacts&) const {
  if (art_->office) hold.storyHud = hold.showsArms = true;
  if (raid.handsFree) hold.armed = false;
  const bool sits = raid.sits();
  if (sits || raid.phase == PhoneRaidPhase::Warning || (raid.phase == PhoneRaidPhase::Beaten && raid.frame < kneelEnd) || raid.kicks()) {
    hold.locked = hold.looks = hold.viewStands = true;
  }
  // Here he stays, and the view comes back to him.
  if (raid.phase == PhoneRaidPhase::Plea || raid.phase == PhoneRaidPhase::Warning) hold.viewReturns = true;
  if (sits || raid.kicks()) hold.turned = hold.keepsFacing = true;
}

void PhoneRaidScene::report(Progress& progress, const WalkRoomState&) const { progress.shutsElevators = raid.phase != PhoneRaidPhase::Open; }

std::optional<Music> PhoneRaidScene::music(const WalkRoomState& state) const {
  return raid.arrived() && !missionDone(state) ? std::optional(Music::Release) : std::nullopt;
}

void PhoneRaidScene::blend(const Scene&, f32 amount) {
  for (auto& person : raid.people) person.position = blendPosition(person.previous, person.position, amount);
  if (raid.intruder) raid.intruder->position = blendPosition(raid.intruder->previous, raid.intruder->position, amount);
}

// The biker at the computer and during his kicks.
std::optional<PlayerPose> PhoneRaidScene::playerPose(const SceneFacts& facts) const {
  if (!raid.sits() && !raid.kicks()) return std::nullopt;
  const auto& art = *art_->office;
  const auto looped = [](const std::vector<SpriteDraw>& frames, f32 frame) { return &frames[static_cast<usize>(std::max(0.0F, frame)) % frames.size()]; };
  PlayerPose pose;
  if (raid.sits()) {
    pose.parts.push_back({.sprite = looped(art.computer, raid.frame)});
    return pose;
  }
  const bool walks = raid.phase == PhoneRaidPhase::Approach || raid.phase == PhoneRaidPhase::Mockery;
  pose.light = 0.0F;
  pose.lightDepth = art.kick.front().depth;
  // The source forgets his legs while he walks here.
  pose.parts.push_back({.sprite = looped(facts.room.legs, walks ? raid.frame * 1.7F : 0), .direction = facts.player.facing});
  const auto last = static_cast<f32>(art.kick.size() - 1);
  pose.parts.push_back({.sprite = walks ? looped(facts.room.rider->unarmed, raid.frame) : looped(art.kick, std::min(last, raid.frame)), .direction = facts.player.facing});
  return pose;
}

Turn PhoneRaidScene::step(SceneStage stage, const SceneWorld& world) {
  const auto& input = world.input;
  if (stage == SceneStage::Talks) direct(world);
  // The next click takes the cleaver out again.
  if (stage == SceneStage::Press && !world.player.execution && (input.attackPressed || input.secondaryPressed) && world.player.reload == 0) raid.handsFree = false;
  if (stage == SceneStage::Opponents) {
    stepWorkers(world);
    if (const auto blow = stepIntruder(world); !world.blow) world.blow = blow;
  }
  if (stage != SceneStage::Camera || raid.phase != PhoneRaidPhase::Arrival) return Turn::Open;
  follow(world.view, world.room, raid.intruder->position, 0.1F);
  return Turn::Taken;
}

void PhoneRaidScene::putCleaverAway(const SceneWorld& world) {
  raid.handsFree = true;
  world.player.attacking = false;
  world.player.reload = sceneReload;
}

void PhoneRaidScene::kill(const SceneWorld& world, OfficeWorker& person, f32 direction, bool stabbed) {
  const bool employee = person.role == OfficeRole::Employee;
  // The source lets the knives fly through everybody but the employees.
  const bool knife = stabbed && employee;
  const auto& frames = knife ? art_->stabbed : art_->looks[static_cast<usize>(person.role)].dead;
  auto& random = world.state.random;
  person.body = OfficeWorker::Body{.frame = randomInt(random, 0, static_cast<i32>(frames.size()) - 1), .stabbed = knife,
                                   .scaleY = randomInt(random, 0, 1) == 0 ? -1.0F : 1.0F};
  person.direction = direction;
  person.speed = employee ? 1.5F : 2.0F;
  if (stabbed) {
    spillBlood(world.state.effects, person.position, direction, {.sprays = 2, .drops = 1, .clouds = 1});
    world.state.sounds.push_back(Sound::Cut);
  } else {
    spillBlood(world.state.effects, person.position, direction);
    if (employee) cutOffEmployee(world.state.effects, person.body->frame, person.position, direction, person.body->scaleY < 0);
    world.state.sounds.insert(world.state.sounds.end(), {Sound::Cut, Sound::Hit});
  }
  if (person.role != OfficeRole::Executive) return;
  // A knife in the air can still hit him while he begs.
  if (raid.phase == PhoneRaidPhase::Plea) world.talk.conversation.reset();
  raid.phase = PhoneRaidPhase::Desk;
  putCleaverAway(world);
}

void PhoneRaidScene::stepWorkers(const SceneWorld& world) {
  for (auto& person : raid.people) stepWorker(world, person);
}

void PhoneRaidScene::stepWorker(const SceneWorld& world, OfficeWorker& person) {
  const auto mask = art_->mask;
  const EnemyEnvironment around{world.room, world.room.geometry(world.state), world.state.doors, true, world.state.shutExits};
  const auto ahead = directionVector(world.player.facing);
  const bool cuts = world.player.attacking && !world.player.throwsKnife && !world.player.death && !world.player.execution;
  person.previous = person.position;
  const auto fits = [&](glm::vec2 place) { return roomFor(around, collisionShape(mask, place)); };
  if (person.body) {
    auto velocity = person.speed * directionVector(person.direction);
    slide(around, mask, person.position, velocity, 0.1F);
    person.speed = glm::length(velocity);
    return;
  }
  if (world.player.death) return;
  if (person.check > 0) {
    --person.check;
  } else {
    person.check = 5;
    if (noticedFrom(world.player, world.players().ground(), person.position, mask, 1'000)) person.alert = true;
  }
  const auto away = person.position - world.player.position;
  const auto distance = glm::length(away);
  if (person.alert) {
    const bool executive = person.role == OfficeRole::Executive;
    if (executive && raid.phase == PhoneRaidPhase::Executive && distance < personalSpace) {
      raid.phase = PhoneRaidPhase::Plea;
      putCleaverAway(world);
      world.talk.say(world.player, {texts().speeches->executive_pleads, Face::Executive});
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
      person.wait = randomInt(world.state.random, 60, 119);
      person.direction = randomBetween(world.state.random, 0, 360);
      person.speed = static_cast<f32>(randomInt(world.state.random, 0, 1));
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
  if (!cuts || raid.phase == PhoneRaidPhase::Plea) return;
  const auto body = collisionShape(mask, person.position);
  const bool reached = overlaps(collisionShape(world.room.playerMask, world.player.position + cleaverReach * ahead), body) || overlaps(collisionShape(world.room.playerMask, world.player.position), body);
  if (reached && combatLineClear(world.room, world.state, world.player.position, person.position)) kill(world, person, directionOf(person.position - world.player.position), false);
}

bool PhoneRaidScene::stopKnife(const RiderKnife& knife, const SceneWorld& world) {
  const auto mask = art_->mask;
  const auto blade = collisionShape(world.room.rider->knifeMask, knife.position, knife.angle);
  const bool fights = raid.phase == PhoneRaidPhase::Arming || raid.phase == PhoneRaidPhase::Fight;
  if (fights && overlaps(blade, collisionShape(mask, raid.intruder->position))) {
    beatIntruder(world, knife.direction);
    return true;
  }
  for (auto& person : raid.people) {
    if (person.body || !overlaps(blade, collisionShape(mask, person.position))) continue;
    kill(world, person, knife.direction, true);
    return true;
  }
  return false;
}

// objCeoTable, objPlayerBikerHack and objPlayerBikerKick.
void PhoneRaidScene::direct(const SceneWorld& world) {
  const auto& input = world.input;
  using Phase = PhoneRaidPhase;
  switch (raid.phase) {
    case Phase::Plea:
      if (world.talk.talking()) break;
      raid.phase = Phase::Doomed;
      raid.handsFree = false;
      break;
    case Phase::Desk:
      if (world.talk.talking() || world.player.execution || !(input.attackPressed || input.secondaryPressed || input.executePressed)) break;
      sitDown(world);
      break;
    case Phase::Computer:
    case Phase::Address:
      raid.frame += 0.25F;
      if (raid.phase == Phase::Computer) {
        if (--raid.wait > 0) break;
        world.talk.say(world.player, {texts().speeches->biker_finds_address, Face::Biker});
        raid.phase = Phase::Address;
      } else if (!world.talk.talking()) {
        raid.phase = Phase::Arrival;
        // A retry begins here.
        world.state.checkpoint = true;
        raid.intruder = Intruder{.position = intruderStart, .previous = intruderStart};
      }
      break;
    case Phase::Arrival:
      raid.frame += 0.25F;
      if (raid.intruder->position.y < world.player.position.y - talkingDistance) break;
      raid.phase = Phase::Warning;
      world.room.barDoors(world.state, true);
      world.talk.sayAsBoss(world.player, BossTalk::BikerWarns, {texts().speeches->biker_warns, Face::Biker});
      break;
    case Phase::Warning:
      if (world.talk.talking()) break;
      raid.phase = Phase::Arming;
      raid.handsFree = false;
      world.player.reload = sceneReload;
      break;
    case Phase::Beaten: {
      const auto& intruder = *raid.intruder;
      if (intruder.velocity != glm::vec2(0)) break;
      raid.frame = std::min(kneelEnd, raid.frame + 0.15F);
      if (raid.frame < kneelEnd || !overlaps(collisionShape(world.room.playerMask, world.player.position), collisionShape(art_->mask, intruder.position))) break;
      raid.phase = Phase::Kick;
      raid.frame = 0;
      raid.kickPlace = world.player.position;
      putCleaverAway(world);
      world.player.velocity = {0, 0};
      if (intruder.position != world.player.position) world.player.facing = directionOf(intruder.position - world.player.position);
      break;
    }
    case Phase::Kick:
    case Phase::Approach:
    case Phase::Mockery:
    case Phase::LastKick: kick(world); break;
    case Phase::Open:
    case Phase::Executive:
    case Phase::Doomed:
    case Phase::Arming:
    case Phase::Fight:
    case Phase::Revenge: break;
  }
}

// The biker at the computer.
void PhoneRaidScene::sitDown(const SceneWorld& world) {
  const auto& office = *art_->office;
  auto behind = office.deskBounds;
  behind.top -= 8;
  behind.bottom -= 8;
  if (std::abs(world.player.position.x - office.desk.x - seat.x) >= seatWidth || !overlaps(collisionShape(world.room.playerMask, world.player.position), behind)) return;
  raid.phase = PhoneRaidPhase::Computer;
  raid.wait = typingSteps;
  raid.frame = 0;
  putCleaverAway(world);
  world.player.position = office.desk + seat;
  world.player.velocity = {0, 0};
  world.player.facing = world.player.strideDirection = 270;
}

// What the biker does to the intruder after the fight.
void PhoneRaidScene::kick(const SceneWorld& world) {
  using Phase = PhoneRaidPhase;
  switch (raid.phase) {
    case Phase::Kick:
      raid.frame += 0.2F;
      if (raid.frame >= kickHit && !raid.struck) {
        raid.struck = true;
        raid.intruder->direction = world.player.facing;
        raid.intruder->velocity = intruderSpeed * directionVector(world.player.facing);
        raid.intruder->frame = 0;
        world.state.sounds.push_back(Sound::DoorHit);
      }
      if (raid.frame < kickEnd) break;
      raid.phase = Phase::Approach;
      raid.frame = 0;
      break;
    case Phase::Approach: {
      const auto way = raid.intruder->position - world.player.position;
      const auto distance = glm::length(way);
      raid.frame += 0.15F;
      if (distance >= 2) {
        world.player.facing = world.player.strideDirection = directionOf(way);
        world.player.position += way / distance;
        break;
      }
      raid.phase = Phase::Mockery;
      raid.frame = 0;
      world.talk.sayAsBoss(world.player, BossTalk::BikerMocks, {texts().speeches->biker_mocks, Face::Biker});
      break;
    }
    case Phase::Mockery:
      if (!world.talk.talking()) raid.phase = Phase::LastKick;
      break;
    case Phase::LastKick: {
      auto& intruder = *raid.intruder;
      raid.frame += 0.25F;
      if (raid.frame >= kickHit && intruder.frame == 0) {
        intruder.frame = 1;
        world.state.sounds.insert(world.state.sounds.end(), {Sound::Punch, Sound::Hit});
        shakeCamera(world.state.effects, 8);
        pierceBody(world.state.effects, intruder.position + 21.0F * directionVector(intruder.direction), 3);
      }
      if (intruder.frame > 0) intruder.frame = std::min(3.0F, intruder.frame + 0.25F);
      if (raid.frame < kickEnd) break;
      raid.phase = Phase::Open;
      raid.handsFree = false;
      world.player.reload = sceneReload;
      if (!placeFree(world.player, world.players().ground(), world.player.position)) world.player.position = raid.kickPlace;
      world.room.barDoors(world.state, false);
      completeMission(world.state, world.hud);
      break;
    }
    default: break;
  }
}

void PhoneRaidScene::beatIntruder(const SceneWorld& world, f32 away) {
  auto& intruder = *raid.intruder;
  spillBlood(world.state.effects, intruder.position, away);
  dropMask(world.state.effects, intruder.position, away, richardMask);
  world.state.sounds.insert(world.state.sounds.end(), {Sound::Cut, Sound::DoorHit, Sound::Hit});
  intruder.velocity = intruderSpeed * directionVector(away);
  intruder.direction = away + 180;
  intruder.swing.reset();
  raid.phase = PhoneRaidPhase::Beaten;
  raid.frame = 0;
  putCleaverAway(world);
}

// objPlayerBoss. In the source he runs straight through the desk. Here he goes around it.
void PhoneRaidScene::chase(const SceneWorld& world) {
  auto& intruder = *raid.intruder;
  const EnemyEnvironment around{world.room, world.room.geometry(world.state), world.state.doors};
  const auto mask = art_->mask;
  const auto fits = [&](glm::vec2 place) { return freePosition(around, collisionShape(mask, place)); };
  const auto way = world.player.position - intruder.position;
  const auto distance = glm::length(way);
  bool clear = true;
  for (f32 passed = 4; clear && passed < distance; passed += 4) clear = fits(intruder.position + way / distance * passed);
  const auto path = clear ? std::vector<glm::vec2>{} : around.geometry.navigation.path(intruder.position, world.player.position);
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

std::optional<EnemyHit> PhoneRaidScene::stepIntruder(const SceneWorld& world) {
  if (!raid.intruder) return std::nullopt;
  auto& intruder = *raid.intruder;
  const auto& art = *art_->office;
  const auto mask = art_->mask;
  using Phase = PhoneRaidPhase;
  const EnemyEnvironment around{world.room, world.room.geometry(world.state), world.state.doors};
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
    for (usize index = 0; index < world.state.doors.size(); ++index) {
      world.state.doors[index].contactEnemy(world.room.doors[index], intruder.position, collisionShape(mask, intruder.position), true);
    }
    return std::nullopt;
  }
  if (raid.phase == Phase::Warning) {
    intruder.velocity = {0, 0};
    intruder.stride = 0;
    return std::nullopt;
  }
  if (raid.phase != Phase::Arming && raid.phase != Phase::Fight) {
    slide(around, mask, intruder.position, intruder.velocity, raid.phase == Phase::Revenge ? 0.35F : 0.25F);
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
      world.state.sounds.push_back(Sound::PickUp);
    }
  } else {
    chase(world);
    if (glm::distance(intruder.position, world.player.position) < clubDistance) {
      if (!intruder.swing) {
        intruder.swing = 0.0F;
        world.state.sounds.push_back(Sound::Swing);
      }
      if (!world.player.invulnerable) {
        raid.phase = Phase::Revenge;
        return EnemyHit{WeaponKind::Club, intruder.position};
      }
    }
  }
  walk();
  const auto blow = collisionShape(world.room.playerMask, world.player.position + cleaverReach * directionVector(world.player.facing));
  if (world.player.attacking && !world.player.throwsKnife && overlaps(blow, collisionShape(mask, intruder.position))) beatIntruder(world, directionOf(intruder.position - world.player.position));
  return std::nullopt;
}

void PhoneRaidScene::drawIntruder(std::vector<SpriteDraw>& draws, const EffectState& effects) const {
  const auto& intruder = *raid.intruder;
  const auto& art = *art_->office;
  appendLight(draws, effects, intruder.position, (raid.struck ? art.stomped : art.walk).front().depth, 1'000);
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

void PhoneRaidScene::draw(std::vector<SpriteDraw>& draws, const SceneFacts& facts) const {
  const auto& art = *art_;
  if (const auto& office = art.office) {
    appendWithShadow(draws, office->bag[raid.bagOpen ? 1 : 0]);
    if (raid.phase == PhoneRaidPhase::Desk) {
      auto arrow = office->arrow;
      arrow.position.y += 3 * directionVector(static_cast<f32>(facts.state.effects.ticks) * 3).x;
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
    appendLight(draws, facts.state.effects, person.position, look.walk.front().depth, index + 1);
    appendWithShadow(draws, placed(look.legs, person.frame * 2, person.position, person.direction));
    appendWithShadow(draws, placed(look.walk, person.frame, person.position, person.direction));
  }
  if (raid.intruder) drawIntruder(draws, facts.state.effects);
}

}
