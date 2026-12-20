#include "Van.hpp"

#include "Angles.hpp"
#include "Blend.hpp"
#include "EnemyRules.hpp"
#include "Gunfire.hpp"
#include "Mask.hpp"
#include "Palette.hpp"
#include "PlayerCombat.hpp"
#include "PlayerMovement.hpp"
#include "Talk.hpp"
#include "Texts.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace oh {
namespace {

// objBoss3Spawn waits until the player walks up from the elevator.
constexpr f32 trapLine = 288;
constexpr glm::vec2 start{352, -160};
constexpr f32 pillarLine = 72;
constexpr f32 brakeLine = 216;
// The van ends up across the way to the elevator. The driver shoots at whoever is behind this
// line, as long as the first two men are alive.
constexpr f32 wayBack = 384;

// The driver leans out of his window and throws in the second half of this animation.
constexpr f32 crewFrames = 63;
constexpr f32 crewSpeed = 0.25F;
constexpr f32 throwFrame = 43;
constexpr f32 headFirst = 20;
constexpr f32 headLast = 48;
constexpr i32 landingPause = 60;
constexpr i32 firstMen = 2;

constexpr f32 burstFrames = 8;
constexpr f32 burstSpeed = 0.3F;
constexpr f32 leafLies = 9;
// Between the pictures of the last scene there is nothing but noise on the screen, and the scene stands still.
constexpr i32 noiseSteps = 10;
constexpr i32 beatingSteps = 40;
constexpr glm::vec2 besideDriver{18, -18};

glm::vec2 windowOf(const VanState& van) {
  return van.position + 30.2F * directionVector(van.angle + 325.8F);
}

// The men and the driver get out through the door in the middle of the upper side.
glm::vec2 exitOf(const VanState& van) {
  return van.position + 24.0F * directionVector(van.angle + 90);
}

f32 random(EffectState& effects, f32 minimum, f32 maximum) {
  return std::uniform_real_distribution<f32>(minimum, maximum)(effects.random);
}

bool burns(const VanArt& art, const VanState::Fire& fire, const CollisionBox& mask, glm::vec2 position) {
  const auto nearest = glm::clamp(fire.position, position + glm::vec2(mask.left, mask.top), position + glm::vec2(mask.right, mask.bottom));
  const auto frame = std::min(static_cast<usize>(fire.frame), art.reach.size() - 1);
  return glm::distance(nearest, fire.position) < art.reach[frame];
}

SpriteDraw placed(SpriteDraw pose, glm::vec2 position, f32 rotation, u32 color = 0xffffffff) {
  pose.position = position;
  pose.rotation = rotation;
  pose.color = color;
  return pose;
}

void appendShaded(std::vector<SpriteDraw>& draws, const SpriteDraw& pose, glm::vec2 position, f32 rotation) {
  draws.push_back(placed(pose, position + glm::vec2(1, 1), rotation, 0x80000000));
  draws.push_back(placed(pose, position, rotation));
}

const SpriteDraw& at(const std::vector<SpriteDraw>& frames, f32 frame) {
  return frames[std::min(static_cast<usize>(std::max(frame, 0.0F)), frames.size() - 1)];
}

const SpriteDraw& looped(const std::vector<SpriteDraw>& frames, f32 frame) {
  return frames[static_cast<usize>(std::max(frame, 0.0F)) % frames.size()];
}

}

CollisionBox VanArt::parkedBounds(const VanState& van) const {
  return enclosingBox(collisionShape(body, van.position, std::round(van.angle / 90) * 90));
}

xyz::polymorphic<Scene> VanArt::start() const {
  return xyz::polymorphic<Scene>(std::in_place_type<VanScene>, std::static_pointer_cast<const VanArt>(shared_from_this()));
}

void VanArt::depths(std::vector<i32>& depths) const {
  for (const auto* draw : {&top, &floor, &bottle.front(), &burst.front(), &burningWalk.front(), &burnt.front(), &leaf.front(), &pillars.front(),
                           &walk.front(), &kneel.front(), &corpse}) depths.push_back(draw->depth);
}

bool VanScene::holdsPlayer(const Talk& talk) const {
  if (!attack || !attack->calm()) return false;
  return attack->phase != VanPhase::Kneel || talk.talking() || attack->frame < static_cast<f32>(art_->kneel.size() - 1);
}

void VanScene::hold(SceneHold& hold, const SceneFacts& facts) const {
  if (!attack) return;
  hold.storyHud = hold.lit = hold.keepsBars = true;
  hold.speaker = attack->driver;
  if (attack->calm()) hold.noCombat = hold.centered = true;
  if (holdsPlayer(facts.talk)) hold.locked = hold.looks = true;
  if (attack->hidesPlayer()) hold.keepsFacing = true;
}

void VanScene::report(Progress& progress, const WalkRoomState&) const {
  if (!attack) return;
  // Nobody runs away from the van, and the player has already cleared all floors once.
  progress.shutsElevators = true;
  progress.stageClear = false;
}

void VanScene::reshape(RoomShape& shape) const {
  if (attack && attack->parked()) shape.closed.push_back(art_->parkedBounds(*attack));
}

std::optional<PlayerPose> VanScene::playerPose(const SceneFacts&) const {
  return attack && attack->hidesPlayer() ? std::optional(PlayerPose{}) : std::nullopt;
}

void VanScene::blend(const Scene&, f32 amount) {
  if (!attack) return;
  attack->position = glm::mix(attack->previous, attack->position, amount);
  attack->angle = glm::mix(attack->previousAngle, attack->angle, amount);
  attack->driver = blendPosition(attack->previousDriver, attack->driver, amount);
  const auto blend = [&](auto& things) {
    for (auto& thing : things) thing.position = glm::mix(thing.previous, thing.position, amount);
  };
  blend(attack->bottles);
  blend(attack->burning);
  blend(attack->leaves);
}

std::optional<Music> VanScene::music() const {
  if (!attack) return std::nullopt;
  return attack->fights() ? Music::Release : Music::Static;
}

Turn VanScene::step(SceneStage stage, const SceneWorld& world) {
  if (stage != SceneStage::Fixtures) return Turn::Open;
  auto& state = world.state;
  if (!attack) {
    if (!state.missionDone || world.player.death || world.player.position.y >= trapLine) return Turn::Open;
    // The mission goes on, so the car is shut, and the barrier keeps the player in the building.
    state.missionDone = false;
    attack = VanState{.position = start, .previous = start};
    // A retry repeats only this fight.
    state.checkpoint = true;
    for (usize index = 0; index < state.doors.size(); ++index) {
      if (world.room.doors[index].horizontal) state.doors[index] = {};
    }
    // In the source the elevator takes the player away from the fight. The van ends up in front of its door, so he
    // comes back to a place that he cannot leave. Here the door is shut behind him.
    for (auto& elevator : state.elevators) elevator = {};
    world.room.updateGeometry(state);
    state.sounds.push_back(Sound::CarThrottle);
    return Turn::Open;
  }
  auto& van = *attack;
  van.previous = van.position;
  van.previousAngle = van.angle;
  van.previousDriver = van.driver;
  stepLeaves(world);
  stepBottles(world);
  stepFires(world);
  stepBurningMen(world);
  if (van.phase >= VanPhase::FirstMen) van.doorAngle = std::min(90.0F, van.doorAngle + 3);
  switch (van.phase) {
    case VanPhase::Drive: drive(world); break;
    case VanPhase::Open:
      van.frame += 0.5F;
      if (van.frame >= static_cast<f32>(art_->open.size() - 1)) van.phase = VanPhase::FirstMen;
      break;
    case VanPhase::FirstMen:
    case VanPhase::OtherMen: defend(world); break;
    case VanPhase::Empty:
      if (!world.player.death && !world.player.execution && !world.player.shield && remainingEnemies(world.state) == 0 &&
          std::ranges::none_of(van.burning, [](const auto& man) { return man.life > 0; })) surrender(world);
      break;
    default: finishDriver(world); break;
  }
  return Turn::Open;
}

void VanScene::drive(const SceneWorld& world) {
  auto& van = *attack;
  auto& effects = world.state.effects;
  const auto& art = *art_;
  van.pastPillars |= van.position.y > pillarLine;
  if (van.position.y > brakeLine) {
    if (!van.braked) world.state.sounds.push_back(Sound::CarSkid);
    van.braked = true;
    van.direction += van.speed * 0.4F;
    van.angle += van.speed * 0.45F;
    van.speed = std::max(0.0F, van.speed - 0.38F);
  }
  van.position += van.speed * directionVector(van.direction);

  // It is twice as wide for doors and windows, so nothing is left at the sides of the corridor. The source hits the
  // player with this width as well, also when the van passes far beside him. Here only the van itself hits him.
  const auto wide = collisionShape(art.body, van.position, van.angle, {1, van.braked ? 1 : 2});
  bool changed = false;
  for (usize index = 0; index < world.state.doors.size(); ++index) {
    const auto& door = world.room.doors[index];
    if (!door.horizontal || world.state.doors[index].destroyed || !overlaps(wide, world.state.doors[index].shape(door))) continue;
    world.state.doors[index].destroyed = true;
    const auto hinge = door.draw.position;
    const auto side = door.mirrored ? -1.0F : 1.0F;
    const auto corner = door.mirrored ? hinge - glm::vec2(32, 0) : hinge;
    van.leaves.push_back({.position = corner, .previous = corner, .direction = directionOf(hinge + glm::vec2(16 * side, 0) - van.position),
                          .angle = -35 * side});
    if (!van.dented) world.state.sounds.push_back(Sound::BreakDoor);
    van.dented = changed = true;
    shakeCamera(effects, 16);
  }
  for (usize index = 0; index < world.room.glass.size(); ++index) {
    const auto& bounds = world.room.glass[index].bounds;
    if (world.state.crushedGlass[index] || !overlaps(wide, bounds)) continue;
    const bool whole = !world.state.brokenGlass[index];
    if (whole) world.state.sounds.push_back(Sound::Glass);
    crushGlass(effects, bounds, whole, van.position);
    world.state.crushedGlass[index] = world.state.brokenGlass[index] = changed = true;
    shakeCamera(effects, std::max(effects.shake, 8.0F));
  }
  if (van.speed == 0) {
    van.phase = VanPhase::Open;
    van.frame = van.dented ? 1 : 0;
    changed = true;
  }
  if (changed) world.room.updateGeometry(world.state);
  if (world.player.death) return;
  if (!world.player.invulnerable && overlaps(collisionShape(art.body, van.position, van.angle), collisionShape(world.room.playerMask, world.player.position))) runOver(world);
  else if (van.parked()) stepAside(world);
}

void VanScene::stepAside(const SceneWorld& world) const {
  constexpr i32 furthest = 80;
  for (i32 pixel = 0; pixel < furthest && !placeFree(world.player, world.players().ground(), world.player.position); ++pixel) {
    for (f32 direction = 0; direction < 360; direction += 45) {
      const auto place = world.player.position + static_cast<f32>(pixel) * directionVector(direction);
      if (!placeFree(world.player, world.players().ground(), place)) continue;
      world.player.position = place;
      return;
    }
  }
}

void VanScene::runOver(const SceneWorld& world) const {
  const auto direction = directionOf(world.player.position - attack->position);
  if (world.player.shield) dropShield(world.player, world.players(), EnemySprite::BackBlunt, 4, direction, 3);
  const auto side = std::uniform_int_distribution<i32>(0, 1)(world.state.random) == 0 ? -1.0F : 1.0F;
  fall(world.player, world.room, world.state, 7, 0, direction, 3, side);
  world.player.death->shot = true;
  world.player.inventory = {};
}

void VanScene::defend(const SceneWorld& world) {
  auto& van = *attack;
  // The source goes on for a moment without a player, but nobody is there to see it.
  if (world.player.death) return;
  const auto window = windowOf(van);
  const bool first = van.phase == VanPhase::FirstMen;
  if (first && world.player.position.y > wayBack) {
    if (van.wait-- > 0) return;
    van.wait = 2;
    // The bullet starts below the van and on the straight way to the player, so no corner is safe.
    constexpr f32 gap = 5;
    const auto way = world.player.position - window;
    const auto muzzle = window + way * ((art_->parkedBounds(van).bottom + gap - window.y) / way.y);
    world.state.bullets.push_back({muzzle, muzzle, muzzle, directionOf(way), 12, true});
    world.state.sounds.push_back(Sound::Rifle);
    return;
  }

  if (!van.manned) van.frame = static_cast<f32>(art_->open.size() - 1);
  van.manned = true;
  if (van.frame > headFirst && van.frame < headLast) {
    van.headAngle = turnToward(van.headAngle, directionOf(world.player.position - van.position), 6);
  }
  van.frame += crewSpeed;
  if (van.frame > crewFrames) {
    van.frame = 0;
    van.thrown = false;
    if (remainingEnemies(world.state) == 0) {
      van.phase = first ? VanPhase::OtherMen : VanPhase::Empty;
      return;
    }
  }
  if (van.frame > throwFrame && !van.thrown) {
    van.thrown = true;
    const auto way = world.player.position - window;
    const auto hand = window + 10.0F * directionVector(directionOf(way));
    van.bottles.push_back({.position = hand, .previous = hand, .direction = directionOf(way), .angle = randomBetween(world.state.random, 0, 360),
                           .limit = glm::length(way) + (first ? 0.0F : 8.0F)});
  }
  if (van.wait > 0) {
    --van.wait;
  } else if (van.crew > (first ? 5 - firstMen : 0)) {
    --van.crew;
    ++van.landed;
    van.wait = landingPause;
    // A brute comes as the second one and as the third one. The others have shotguns.
    const auto kind = van.crew == 3 || van.crew == 2 ? EnemyKind::Brute : EnemyKind::Guard;
    const auto bounds = art_->parkedBounds(van);
    world.state.enemies.push_back(spawnEnemy({kind, {exitOf(van).x, bounds.top - 10}, 90, WeaponKind::Shotgun}, world.state.random));
  }
}

void VanScene::stepLeaves(const SceneWorld& world) {
  for (auto& leaf : attack->leaves) {
    leaf.previous = leaf.position;
    leaf.speed = std::max(0.0F, leaf.speed - 0.15F);
    leaf.position += leaf.speed * directionVector(leaf.direction);
    // What it breaks depends on its frame, so this chance belongs to the rules.
    if (leaf.frame < leafLies) leaf.frame = std::min(leafLies, leaf.frame + randomBetween(world.state.random, 0.3F, 0.5F));
    breakGlass(world.room, world.state, collisionShape(art_->leafMasks[static_cast<usize>(leaf.frame)], leaf.position, leaf.angle), directionVector(leaf.direction));
  }
}

void VanScene::stepBottles(const SceneWorld& world) {
  auto& van = *attack;
  auto& effects = world.state.effects;
  const auto& art = *art_;
  const auto& obstacles = world.room.geometry(world.state).obstacles;
  const auto parked = van.parked() ? art.parkedBounds(van) : CollisionBox{};
  std::erase_if(van.bottles, [&](VanState::Bottle& bottle) {
    bottle.previous = bottle.position;
    bottle.speed -= 0.1F;
    const auto step = bottle.speed * directionVector(bottle.direction);
    bottle.position += step;
    bottle.flown += bottle.speed;
    const auto shape = collisionShape(art.bottleMask, bottle.position, bottle.angle);
    // It flies over its own van and over the windows, whole or broken.
    const bool hits = std::ranges::any_of(obstacles, [&](const CollisionBox& box) {
      return overlaps(shape, box) && !(box == parked) && !std::ranges::contains(world.room.glass, box, &GlassPanel::bounds);
    });
    if ((!hits && bottle.speed > 3 && bottle.flown <= bottle.limit) || overlaps(shape, parked)) return false;
    const auto place = bottle.position - step;
    van.fires.push_back({place, random(effects, 0, 360)});
    addFlames(effects, place);
    world.state.sounds.insert(world.state.sounds.end(), {Sound::Glass, Sound::Molotov});
    return true;
  });
}

void VanScene::stepFires(const SceneWorld& world) {
  auto& van = *attack;
  auto& effects = world.state.effects;
  for (auto& fire : van.fires) {
    fire.frame += fire.frame < burstFrames ? burstSpeed : 0.25F;
    if (chance(effects, 3)) {
      const auto direction = random(effects, 0, 360);
      const auto distance = random(effects, 0, 20);
      addFlame(effects, fire.position + distance * directionVector(direction), direction, distance * 0.025F + random(effects, 0, 1), 0);
    }
  }
  const auto ignite = [&](glm::vec2 position, f32 direction) {
    van.burning.push_back({.position = position, .previous = position, .direction = direction, .turn = random(effects, -4, 4)});
    addFlames(effects, position);
    world.state.sounds.push_back(Sound::Molotov);
  };
  const auto touches = [&](glm::vec2 position) {
    return std::ranges::any_of(van.fires, [&](const auto& fire) { return burns(*art_, fire, world.room.playerMask, position); });
  };
  for (auto& enemy : world.state.enemies) {
    if (!combatTarget(enemy) || enemy.executing || enemy.kind == EnemyKind::Brute || !touches(enemy.position)) continue;
    // The source burns his gun as well. Without it nothing might be left that stops a brute.
    dropEnemyWeapon(enemy, world.state.weapons, world.state.random, randomBetween(world.state.random, 0, 360), randomBetween(world.state.random, 3, 4));
    ignite(enemy.position, enemy.direction);
    enemy.active = false;
  }
  if (!world.player.death && !world.player.invulnerable && !world.player.execution && !world.player.shield && touches(world.player.position)) {
    ignite(world.player.position, world.player.facing);
    fall(world.player, world.room, world.state, 7, 0, world.player.facing, 0, 1);
    world.player.death->burning = true;
    world.player.inventory = {};
  }
}

void VanScene::stepBurningMen(const SceneWorld& world) {
  auto& effects = world.state.effects;
  const EnemyEnvironment around{world.room, world.room.geometry(world.state), world.state.doors};
  const auto free = [&](glm::vec2 position) { return freePosition(around, collisionShape(world.room.playerMask, position)); };
  for (auto& man : attack->burning) {
    man.previous = man.position;
    if (man.life <= 0) {
      man.frame = std::min(static_cast<f32>(art_->burnt.size() - 1), man.frame + 0.15F);
      continue;
    }
    if (chance(effects, 20)) man.turn = random(effects, -4, 4);
    auto step = 2.0F * directionVector(man.direction);
    if (!free(man.position + glm::vec2(step.x * 4, 0))) step.x = -step.x;
    if (!free(man.position + glm::vec2(0, step.y))) step.y = -step.y;
    man.direction = directionOf(step) + man.turn;
    const auto next = man.position + 2.0F * directionVector(man.direction);
    if (free(next)) man.position = next;
    man.frame = std::fmod(man.frame + 0.25F, static_cast<f32>(art_->burningWalk.size()));
    addFlame(effects, man.position, random(effects, 0, 360), random(effects, 2, 5), 0.15F);
    if (--man.life == 0) man.frame = 0;
  }
}

void VanScene::surrender(const SceneWorld& world) {
  auto& van = *attack;
  for (const auto& fire : van.fires) addScorch(world.state.effects, fire.position);
  van.fires.clear();
  van.bottles.clear();
  world.state.weapons.clear();
  world.state.bullets.clear();
  world.player.inventory = {};
  world.player.attacking = false;
  world.player.velocity = {0, 0};
  world.player.secondaryHold = 0;
  world.player.lock.reset();
  van.phase = VanPhase::Surrender;
  van.frame = 0;
  van.driver = van.previousDriver = exitOf(van);
  van.driverWait = 80;
  world.state.startNoise(noiseSteps);
}

void VanScene::finishDriver(const SceneWorld& world) {
  auto& van = *attack;
  const auto& art = *art_;
  const auto next = [&](VanPhase phase) {
    van.phase = phase;
    van.frame = 0;
    world.state.startNoise(noiseSteps);
  };
  const auto passes = [&](f32 before, f32 frame) { return before < frame && van.frame >= frame; };
  switch (van.phase) {
    case VanPhase::Surrender:
      van.driver.y -= 0.25F;
      van.frame += 0.06F;
      if (--van.driverWait > 0) break;
      van.phase = VanPhase::Kneel;
      van.frame = 0;
      world.talk.sayAsBoss(world.player, BossTalk::DriverGivesUp, {texts().speeches->driver_gives_up, Face::Driver});
      break;
    case VanPhase::Kneel:
      van.frame = std::min(static_cast<f32>(art.kneel.size() - 1), van.frame + 0.2F);
      if (world.player.death || holdsPlayer(world.talk) || !overlaps(collisionShape(art.kneelMask, van.driver), collisionShape(world.room.playerMask, world.player.position))) break;
      world.player.velocity = {0, 0};
      van.driverWait = beatingSteps;
      next(VanPhase::Beating);
      break;
    case VanPhase::Beating:
      van.frame += 0.25F;
      if (van.frame >= static_cast<f32>(art.beating.size())) {
        van.frame = 0;
        if (!world.state.noisy()) world.state.sounds.push_back(Sound::WallHit);
      }
      if (!world.state.noisy() && van.driverWait-- == 0) next(VanPhase::Breaking);
      break;
    case VanPhase::Breaking: {
      if (world.state.noisy()) break;
      const auto before = std::exchange(van.frame, van.frame + 0.25F);
      if (passes(before, 8.75F)) world.state.sounds.push_back(Sound::Neck);
      if (van.frame > 11) next(VanPhase::Lighter);
      break;
    }
    case VanPhase::Lighter: {
      if (world.state.noisy()) break;
      const auto before = std::exchange(van.frame, van.frame + 0.2F);
      if (passes(before, 6) || passes(before, 10)) world.state.sounds.push_back(Sound::Lighter);
      if (van.frame < static_cast<f32>(art.lighter.size() - 1)) break;
      world.player.position = van.driver + besideDriver;
      next(VanPhase::Burning);
      break;
    }
    default: burnDriver(world); break;
  }
}

void VanScene::burnDriver(const SceneWorld& world) {
  auto& van = *attack;
  auto& effects = world.state.effects;
  van.frame = std::fmod(van.frame + 0.15F, static_cast<f32>(art_->burning.size()));
  if (world.state.noisy()) return;
  if (chance(effects, 2)) {
    const glm::vec2 offset{random(effects, -16, 16), random(effects, -16, 16)};
    addFlame(effects, van.driver + offset, directionOf(offset), random(effects, 0, 1.5F), 0);
  }
  if (van.over) return;
  van.over = true;
  world.player.reload = 20;
  // There is no second banner. The sign at the lower edge leads to the car again.
  world.state.missionDone = true;
}

void VanScene::draw(std::vector<SpriteDraw>& draws, const SceneFacts& facts) const {
  const auto& art = *art_;
  if (!attack || !attack->pastPillars) draws.insert(draws.end(), art.pillars.begin(), art.pillars.end());
  if (!attack) return;
  const auto& van = *attack;
  const auto ticks = static_cast<f32>(facts.state.effects.ticks);
  for (const auto& leaf : van.leaves) draws.push_back(placed(at(art.leaf, leaf.frame), leaf.position, leaf.angle));
  drawFires(draws, facts.state.effects.ticks);
  for (const auto& man : van.burning) {
    if (man.life > 0) {
      appendShaded(draws, looped(art.burningLegs, man.frame), man.position, man.direction);
      appendShaded(draws, looped(art.burningWalk, man.frame), man.position, man.direction);
    } else {
      appendShaded(draws, at(art.burnt, man.frame), man.position, man.direction);
    }
  }
  for (const auto& bottle : van.bottles) draws.push_back(placed(looped(art.bottle, ticks * 0.25F), bottle.position, bottle.angle));

  const bool open = van.phase >= VanPhase::FirstMen;
  if (open) draws.push_back(placed(art.floor, van.position, van.angle));
  const bool works = van.manned && van.fights() && van.phase != VanPhase::Empty;
  draws.push_back(placed(van.phase == VanPhase::Drive ? art.drive[van.dented ? 1 : 0] : van.phase == VanPhase::Open ? at(art.open, van.frame) :
                         van.manned ? at(art.crew, works ? van.frame : 0) : art.top, van.position, van.angle));
  if (open) draws.push_back(placed(art.door, van.position + 45.65F * directionVector(van.angle + 331.2F), van.angle + van.doorAngle));
  if (works && van.frame > headFirst && van.frame < headLast) draws.push_back(placed(art.head, windowOf(van), van.headAngle + van.angle));

  if (!van.fights()) drawDriver(draws, facts);
}

void VanScene::drawDriver(std::vector<SpriteDraw>& draws, const SceneFacts& facts) const {
  const auto& art = *art_;
  const auto& van = *attack;
  // The player wears his mask in all of these pictures.
  const auto mask = [&](glm::vec2 offset, f32 rotation) {
    auto pose = placed(facts.room.masks.at(static_cast<usize>(facts.player.mask)), van.driver + offset, rotation);
    pose.depth = art.corpse.depth;
    draws.push_back(std::move(pose));
  };
  switch (van.phase) {
    case VanPhase::Surrender:
      appendShaded(draws, looped(art.legs, van.frame * 2), van.driver, 90);
      appendShaded(draws, looped(art.walk, van.frame), van.driver, 90);
      break;
    case VanPhase::Kneel: appendShaded(draws, at(art.kneel, van.frame), van.driver, 0); break;
    case VanPhase::Beating: {
      constexpr std::array lean{8.0F, 7.0F, 6.0F, 6.0F, 6.0F};
      appendShaded(draws, at(art.beating, van.frame), van.driver, 90);
      mask({0, -lean[std::min(static_cast<usize>(std::round(van.frame)), lean.size() - 1)]}, 90);
      break;
    }
    case VanPhase::Breaking:
      appendShaded(draws, at(art.breaking, van.frame), van.driver, 90);
      mask({van.frame < 9 ? 16 : 17, -9}, 90);
      break;
    case VanPhase::Lighter:
      appendShaded(draws, art.corpse, van.driver, 90);
      draws.push_back(placed(at(art.lighter, van.frame), van.driver + besideDriver, 325));
      mask(besideDriver, 235);
      break;
    default:
      draws.push_back(placed(art.ash, van.driver, 90));
      appendShaded(draws, at(art.burning, van.frame), van.driver, 90);
      break;
  }
}

void VanScene::drawFires(std::vector<SpriteDraw>& draws, i32 ticks) const {
  const auto& art = *art_;
  for (usize number = 0; number < attack->fires.size(); ++number) {
    const auto& fire = attack->fires[number];
    auto flicker = std::minstd_rand(static_cast<u32>(ticks) * 31U + static_cast<u32>(number) * 1'009U + 1);
    flicker.discard(2);
    const auto below = [&](f32 limit) { return std::uniform_real_distribution<f32>(0, limit)(flicker); };
    const auto add = [&](const std::vector<SpriteDraw>& frames, f32 frame, glm::vec3 color, f32 alpha = 1, f32 scale = 1, f32 turn = 0) {
      if (frame < 0) return;
      auto pose = frames[static_cast<usize>(frame) % frames.size()];
      pose.position = fire.position;
      pose.rotation = fire.angle + turn;
      pose.scale = glm::vec2(scale);
      pose.color = gm::pack(color, alpha);
      draws.push_back(std::move(pose));
    };
    if (fire.frame < burstFrames) {
      add(art.burst, fire.frame, glm::mix(gm::white, gm::yellow, fire.frame * 0.1F * (0.8F + below(0.2F))));
      add(art.spray, fire.frame - 2, gm::orange);
      add(art.spray, fire.frame - 1, gm::yellow);
      add(art.spray, fire.frame, gm::white);
      continue;
    }
    // The floor around it glows, and three pictures of the flames blend into each other.
    add(art.burst, burstFrames, glm::mix(gm::darkGray, gm::black, 0.5F + below(0.5F)), 1, 1.15F);
    add(art.burst, burstFrames, glm::mix(gm::red, gm::orange, below(1)), 0.5F + below(0.5F), 1.05F + below(0.05F));
    add(art.burst, burstFrames, glm::mix(gm::yellow, gm::orange, below(0.35F)), 1 - below(0.2F));
    const auto index = fire.frame - burstFrames;
    add(art.flames, index + 4, gm::white, 0.6F + 0.4F * gm::cosine(index * 10), 1, -5);
    add(art.flames, index + 2, gm::white, 0.6F + 0.4F * gm::cosine(index * 10 + 90), 1, 5);
    add(art.flames, index, gm::white, 0.6F + 0.4F * gm::cosine(index * 10 + 180));
  }
}

}
