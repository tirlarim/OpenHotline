#include "Mansion.hpp"

#include "Angles.hpp"
#include "Blend.hpp"
#include "EnemyRules.hpp"
#include "Hud.hpp"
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

xyz::polymorphic<Scene> HallArt::start(WalkRoomState& state) const {
  auto scene = makeScene<HallScene>(*this);
  auto& hall = dynamic_cast<HallScene&>(*scene).hall;
  hall = {.boss = boss, .previousBoss = boss, .panthers = {}, .guard = {.position = bodyguard, .previous = bodyguard}, .knives = {}};
  for (const auto place : panthers) {
    hall.panthers.push_back({.position = place, .previous = place, .rest = std::uniform_int_distribution<i32>(30, 130)(state.effects.random)});
  }
  return scene;
}

void HallArt::depths(std::vector<i32>& depths) const {
  for (const auto* picture : {&idle.front(), &chair, &sit.front(), &walk.front(), &bite.front(), &dead.front(), &guard.front(), &guardCrawl.front(),
                              &choke.front(), &bash.front(), &knife, &phone.front(), &arrow, &glimmer.front()}) depths.push_back(picture->depth);
}

std::vector<std::optional<glm::vec2>> HallScene::targets() const {
  std::vector<std::optional<glm::vec2>> targets;
  for (const auto& panther : hall.panthers) targets.push_back(panther.pose == PantherPose::Dead ? std::nullopt : std::optional(panther.position));
  targets.push_back(hall.phase < HallPhase::Choke ? std::optional(hall.guard.position) : std::nullopt);
  targets.push_back(hall.phase < HallPhase::Silence ? std::optional(hall.boss) : std::nullopt);
  return targets;
}

void HallScene::hold(SceneHold& hold, const SceneFacts& facts) const {
  hold.storyHud = hold.lit = true;
  if (hall.phase != HallPhase::Call) {
    hold.speaker = hall.looksAtPhone() ? art_->phone.front().position : hall.phase == HallPhase::Challenge ? hall.guard.position : hall.boss;
  }
  if (hall.holdsPlayer()) {
    hold.locked = hold.looks = true;
    hold.cursor = CursorAction::None;
  }
  if (reachesGun(facts.player)) hold.cursor = CursorAction::PickUp;
  // Nothing hurts a player who watches a scene, and neither does the bullet that the boss keeps for himself.
  if (hall.holdsPlayer() || hall.shotHimself) hold.safe = true;
  if (hall.calm()) hold.noCombat = hold.centered = true;
  if (hall.hidesPlayer()) hold.turned = hold.keepsFacing = true;
  if (hall.looksAtPhone()) hold.showsSpeaker = true;
}

void HallScene::report(Progress& progress, const WalkRoomState&) const {
  // The end of the last fight has a banner of its own.
  progress.stageClear = false;
  progress.shutsElevators = hall.phase != HallPhase::Armed;
}

void HallScene::reshape(RoomShape& shape) const {
  if (hall.chairShift == 0) return;
  auto chair = art_->chairBounds;
  shape.opened.push_back(chair);
  chair.top += hall.chairShift;
  chair.bottom += hall.chairShift;
  shape.closed.push_back(chair);
}

void HallScene::blend(const Scene&, f32 amount) {
  hall.boss = glm::mix(hall.previousBoss, hall.boss, amount);
  hall.guard.position = blendPosition(hall.guard.previous, hall.guard.position, amount);
  for (auto& panther : hall.panthers) panther.position = blendPosition(panther.previous, panther.position, amount);
  for (auto& knife : hall.knives) knife.position = glm::mix(knife.previous, knife.position, amount);
  if (hall.revolver) hall.revolver->position = glm::mix(hall.revolver->previous, hall.revolver->position, amount);
}

std::optional<Music> HallScene::music(const WalkRoomState&) const { return hall.shotHimself ? std::optional(Music::Static) : std::nullopt; }

std::optional<PlayerPose> HallScene::playerPose(const SceneFacts& facts) const {
  PlayerPose pose;
  if (hall.hidesPlayer()) {
    const bool chokes = hall.phase == HallPhase::Choke;
    pose.light = 0.0F;
    play(pose, facts.room, facts.player, chokes ? art_->choke : art_->bash, hall.guard.frame, chokes ? MaskPose::Choke : MaskPose::FistExecution);
    return pose;
  }
  if (hall.phase != HallPhase::Call) return std::nullopt;
  call(pose, facts.room, facts.player, art_->call, hall.callSteps);
  return pose;
}

Turn HallScene::step(SceneStage stage, const SceneWorld& world) {
  if (stage == SceneStage::Walk && hall.phase == HallPhase::Walk) walkIn(world);
  if (stage == SceneStage::Finale) act(world);
  return stage == SceneStage::Press && takeGun(world) ? Turn::Taken : Turn::Open;
}

void HallScene::walkIn(const SceneWorld& world) {
  world.script.emplace();
  if (world.player.position.y > deskLine) {
    *world.script = {{0, -2}, 0.3F};
    return;
  }
  world.room.barDoors(world.state, true);
  hall.phase = HallPhase::Greeting;
  world.talk.sayAsBoss(world.player, BossTalk::BossGreets, {texts().speeches->boss_greets, Face::Boss});
}

void HallScene::goOn(const SceneWorld& world) const { returnFromScene(world.player, world.players().ground(), 20, hall.place); }

void slideRevolver(Revolver& gun, const WalkRoom& room, const WalkRoomState& state) {
  gun.previous = gun.position;
  if (gun.speed <= 0) return;
  const auto next = gun.position + gun.speed * directionVector(gun.direction);
  const auto shape = collisionShape(room.lastGun->mask, next, gun.angle);
  if (std::ranges::any_of(room.geometry(state).obstacles, [&](const CollisionBox& box) { return overlaps(shape, box); })) {
    gun.speed = 0;
    return;
  }
  gun.position = next;
  gun.angle += gun.spin * gun.speed * 3;
  gun.speed = std::max(0.0F, gun.speed - 0.1F);
}

// The walls, the doors and the furniture are in the way of a glance. The pool is not.
bool HallScene::clear(const SceneWorld& world, glm::vec2 from, glm::vec2 to) const {
  const auto delta = to - from;
  const auto samples = static_cast<i32>(std::round(glm::length(delta) / 4));
  const auto& obstacles = world.room.geometry(world.state).obstacles;
  for (i32 index = 1; index <= samples; ++index) {
    const auto shape = collisionShape(world.room.enemyAssets.weaponMask, from + delta * (static_cast<f32>(index) / static_cast<f32>(samples)));
    if (std::ranges::any_of(obstacles, [&](const CollisionBox& box) { return overlaps(shape, box) && box != art_->pool; })) return false;
  }
  return true;
}

// The trophy and the knives are the only weapons of this fight. In the source one that fell into the middle of the pool
// was lost, and then nothing could end the fight. Here it drifts to the edge.
void HallScene::returnWeapons(const SceneWorld& world) {
  constexpr i32 interval = 20;
  constexpr f32 reach = 26;
  constexpr f32 wholeRoom = 400;
  if (++hall.clock % interval != 0 || world.player.death) return;
  for (auto& weapon : world.state.weapons) {
    if (weapon.speed > 0 || (weapon.kind != WeaponKind::Trophy && weapon.kind != WeaponKind::ThrowingKnife) || standNear(world.player, world.players().ground(), weapon.position, reach)) continue;
    const auto target = standNear(world.player, world.players().ground(), weapon.position, wholeRoom);
    if (!target) continue;
    if (!combatLineClear(world.room, world.state, weapon.position, *target)) {
      weapon.position = *target;
      continue;
    }
    weapon.direction = directionOf(*target - weapon.position);
    // With a friction of 0.1 it comes to rest there.
    weapon.speed = std::sqrt(0.2F * glm::distance(*target, weapon.position));
  }
}

void HallScene::act(const SceneWorld& world) {
  const auto& art = *art_;
  hall.previousBoss = hall.boss;
  stepPanthers(world);
  stepBodyguard(world);
  stepKnives(world);
  returnWeapons(world);
  if (hall.pose == BossPose::Idle) {
    // He turns his head now and then.
    if (--hall.rest == 0) hall.rest = std::uniform_int_distribution<i32>(100, 300)(world.state.effects.random);
    hall.frame = hall.rest < 30 ? static_cast<f32>(art.idle.size()) * (1 - static_cast<f32>(hall.rest) / 30) : 0;
  }
  if (hall.revolver) slideRevolver(*hall.revolver, world.room, world.state);
  if (world.player.death) return;

  switch (hall.phase) {
    case HallPhase::Entry:
      if (world.player.position.y >= entryLine) break;
      // His weapon flies back through the door, which closes behind him.
      if (world.player.inventory.weapon != WeaponKind::None) {
        world.state.weapons.push_back(spawnWeaponDrop(world.player.inventory.weapon, world.player.position + 8.0F * directionVector(world.player.facing + 90), randomBetween(world.state.random, 250, 290), 3,
                                                 world.player.inventory.ammo, world.state.random));
        world.state.weapons.back().used = true;
        world.player.inventory.weapon = WeaponKind::None;
      }
      letGoForScene(world.player, world.state);
      hall.phase = HallPhase::Walk;
      break;
    case HallPhase::Walk: break;
    case HallPhase::Greeting:
      if (world.talk.talking()) break;
      goOn(world);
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
      world.player.velocity = {0, 0};
      world.player.attacking = false;
      world.player.secondaryHold = 0;
      hall.phase = HallPhase::Challenge;
      world.talk.sayAsBoss(world.player, BossTalk::BodyguardStepsIn, {texts().speeches->bodyguard_steps_in, Face::Bodyguard});
      break;
    }
    case HallPhase::Challenge:
      if (world.talk.talking()) break;
      goOn(world);
      hall.phase = HallPhase::Bodyguard;
      hall.guard.wait = 20;
      break;
    case HallPhase::Bodyguard:
    case HallPhase::Choke:
    case HallPhase::Crawl: break;
    case HallPhase::Bash: beatBodyguard(world, world.input.attackPressed || world.input.executePressed); break;
    case HallPhase::Impressed:
      if (world.talk.talking()) break;
      goOn(world);
      hall.phase = HallPhase::Boss;
      hall.pose = BossPose::Draw;
      hall.frame = 0;
      hall.push = 1.5F;
      hall.ammo = 60;
      break;
    case HallPhase::Boss: stepBoss(world); break;
    case HallPhase::Despair:
      if (world.talk.talking()) break;
      hall.phase = HallPhase::Suicide;
      hall.pose = BossPose::Die;
      hall.frame = 0;
      break;
    case HallPhase::Suicide: endBoss(world); break;
    case HallPhase::Silence:
      if (hall.wait-- > 0) break;
      hall.phase = HallPhase::Ringing;
      hall.wait = 150;
      world.player.velocity = {0, 0};
      world.player.attacking = false;
      world.player.secondaryHold = 0;
      break;
    case HallPhase::Ringing:
      if (hall.wait > 0) --hall.wait;
      if (++hall.ringSteps >= firstRing && (hall.ringSteps - firstRing) % ringInterval == 0) world.state.sounds.push_back(Sound::PhoneRing);
      if (hall.wait > 0 || !(world.input.attackPressed || world.input.secondaryPressed || world.input.executePressed) || !overlaps(reach(world.player, world.room), art.phoneBounds)) break;
      letGoForScene(world.player, world.state);
      world.state.sounds.push_back(Sound::Phone);
      hall.phase = HallPhase::Call;
      world.talk.say(world.player, {texts().speeches->phone_sleepless, Face::Phone});
      break;
    case HallPhase::Call:
      ++hall.callSteps;
      if (world.talk.talking()) break;
      goOn(world);
      hall.phase = HallPhase::GunLeft;
      break;
    case HallPhase::GunLeft:
    case HallPhase::Armed: break;
  }
}

void HallScene::stepPanthers(const SceneWorld& world) {
  for (auto& panther : hall.panthers) {
    panther.previous = panther.position;
    if (panther.pose == PantherPose::Dead) continue;
    if (world.player.death && eat(world, panther)) continue;
    if (!panther.awake) lookAround(world, panther);
    else if (world.player.death) continue;
    else if (panther.pose == PantherPose::StrikeBack) strikeBack(world, panther);
    else if (!hunt(world, panther)) takeStrike(world, panther);
  }
}

// What the panther does when the player is dead. Returns false if it only looks around.
bool HallScene::eat(const SceneWorld& world, Panther& panther) const {
  panther.speed = 0;
  if (panther.pose == PantherPose::Bite) {
    // It follows the body until it lies still, and then it eats.
    panther.angle = world.player.death->direction;
    panther.position = world.player.position + 2.0F * directionVector(panther.angle);
    if (world.player.death->speed > 0) return true;
    if (panther.frame == 0) world.state.sounds.insert(world.state.sounds.end(), {Sound::Bones, Sound::DogTear, Sound::Hit});
    panther.frame += 0.15F;
    if (panther.frame < static_cast<f32>(art_->bite.size())) return true;
    panther.pose = PantherPose::Sit;
    panther.awake = false;
    panther.frame = 0;
    // This picture looks down instead of to the right. The source forgets that.
    panther.angle = std::round(panther.angle * 0.1F) * 10 + 90;
    return true;
  }
  // It sits down and only looks around now and then.
  if (panther.pose != PantherPose::StrikeBack && std::exchange(panther.awake, false)) {
    panther.pose = PantherPose::Sit;
    panther.frame = 0;
  }
  return false;
}

void HallScene::lookAround(const SceneWorld& world, Panther& panther) const {
  if (--panther.rest <= 0) {
    panther.rest = std::uniform_int_distribution<i32>(30, 130)(world.state.effects.random);
    panther.restless = true;
  }
  if (!panther.restless) return;
  panther.frame += 0.125F;
  if (panther.frame < static_cast<f32>(art_->sit.size())) return;
  panther.frame = 0;
  panther.restless = false;
}

void HallScene::strikeBack(const SceneWorld& world, Panther& panther) const {
  if (panther.wait > 0) {
    --panther.wait;
    return;
  }
  const auto before = panther.frame;
  panther.frame += 0.5F;
  if (passes(before, panther.frame, 7.5F)) world.state.sounds.push_back(Sound::Swing);
  if (panther.frame >= 14) {
    panther.pose = PantherPose::Walk;
    panther.frame = 0;
  } else if (panther.frame > 8 && !world.player.invulnerable &&
             overlaps(collisionShape(world.room.playerMask, panther.position + 8.0F * directionVector(panther.direction)), collisionShape(world.room.playerMask, world.player.position))) {
    die(world.player, world.players(), {WeaponKind::Knife, panther.position});
  }
}

// Returns true when it has got the player.
bool HallScene::hunt(const SceneWorld& world, Panther& panther) const {
  const auto advance = [&](const std::vector<SpriteDraw>& frames, f32 amount) { panther.frame = std::fmod(panther.frame + amount, static_cast<f32>(frames.size())); };
  const bool runs = panther.wait == 0;
  if (!runs) --panther.wait;
  if (clear(world, panther.position, world.player.position)) {
    panther.direction = directionOf(world.player.position - panther.position);
    panther.angle = panther.direction + 90;
    panther.speed = runs ? 5 : std::min(1.0F, panther.speed + 0.2F);
    if (panther.pose == PantherPose::Sit) panther.frame = 0;
    panther.pose = runs ? PantherPose::Run : PantherPose::Walk;
    advance(runs ? art_->run : art_->walk, panther.speed * 0.1F);
    const auto distance = glm::distance(panther.position, world.player.position);
    if (distance < biteDistance && !world.player.invulnerable) {
      bite(world, panther);
      return true;
    }
    panther.position += std::min(panther.speed, distance) * directionVector(panther.direction);
  } else {
    panther.speed = 0;
    panther.pose = PantherPose::Sit;
    advance(art_->sit, 0.1F);
  }
  return false;
}

void HallScene::takeStrike(const SceneWorld& world, Panther& panther) const {
  // Only a blow with the trophy hurts it. The first one makes it angry.
  const auto body = collisionShape(world.room.playerMask, panther.position);
  const auto hits = [&](f32 ahead) { return overlaps(body, collisionShape(world.room.playerMask, world.player.position + ahead * directionVector(world.player.facing))); };
  if (!world.player.attacking || world.player.inventory.weapon != WeaponKind::Trophy || (!hits(8) && !hits(16))) return;
  spillBlood(world.state.effects, panther.position, directionOf(panther.position - world.player.position));
  panther.speed = 0;
  if (!std::exchange(panther.wounded, true)) {
    panther.pose = PantherPose::StrikeBack;
    panther.frame = 0;
    world.state.sounds.insert(world.state.sounds.end(), {Sound::Hit, Sound::WallHit});
    return;
  }
  panther.pose = PantherPose::Dead;
  panther.frame = static_cast<f32>(std::uniform_int_distribution<usize>(0, art_->dead.size() - 1)(world.state.random));
  shakeCamera(world.state.effects, 10);
  world.state.sounds.insert(world.state.sounds.end(), {Sound::DoorHit, Sound::Hit});
}

void HallScene::bite(const SceneWorld& world, Panther& panther) const {
  const auto direction = directionOf(world.player.position - panther.position);
  const auto between = [&](f32 minimum, f32 maximum) { return randomBetween(world.state.random, minimum, maximum); };
  fall(world.player, world.room, world.state, 5, 0, direction, between(2.5F, 3.5F), 1);
  if (world.player.inventory.weapon != WeaponKind::None) {
    world.state.weapons.push_back(spawnWeaponDrop(world.player.inventory.weapon, world.player.position, direction + between(-25, 25), between(2, 3), world.player.inventory.ammo, world.state.random));
  }
  world.player.inventory = {};
  spillBlood(world.state.effects, world.player.position, direction);
  if (world.player.masked) dropMask(world.state.effects, world.player.position, direction, world.player.mask);
  world.state.sounds.push_back(Sound::DogBite);
  panther.pose = PantherPose::Bite;
  panther.frame = 0;
  panther.speed = 0;
  panther.angle = direction;
}

void HallScene::throwKnife(const SceneWorld& world) {
  auto& guard = hall.guard;
  // Nobody runs away from her knife.
  if (!world.player.invulnerable) world.player.velocity = {0, 0};
  if (guard.pose != GuardPose::Stand) return;
  guard.direction = directionOf(world.player.position - guard.position);
  guard.pose = GuardPose::Throw;
  guard.frame = 0;
  hall.knives.push_back({guard.position, guard.position, guard.direction});
}

void HallScene::stepKnives(const SceneWorld& world) {
  for (auto& knife : hall.knives) {
    knife.previous = knife.position;
    if (!knife.flies) continue;
    constexpr i32 parts = 4;
    for (i32 part = 0; part < parts && knife.flies; ++part) {
      const auto next = knife.position + knifeSpeed / parts * directionVector(knife.direction);
      const auto shape = collisionShape(art_->knifeMask, next, knife.direction);
      const auto area = world.room.area();
      if (next.x < area.left || next.x > area.right || next.y < area.top || next.y > area.bottom ||
          std::ranges::any_of(art_->walls, [&](const CollisionBox& wall) { return overlaps(shape, wall); })) {
        knife.flies = false;
        break;
      }
      knife.position = next;
      if (world.player.death || world.player.invulnerable || (hall.holdsPlayer() || hall.shotHimself) || !overlaps(shape, collisionShape(world.room.playerMask, world.player.position))) continue;
      fall(world.player, world.room, world.state, 8, 0, knife.direction, 1, 1);
      world.player.inventory = {};
      if (world.player.masked) dropMask(world.state.effects, world.player.position, knife.direction, world.player.mask);
      world.state.sounds.push_back(Sound::Cut);
      // It stays in his back.
      knife.position = {-100, -100};
      knife.flies = false;
    }
  }
  std::erase_if(hall.knives, [](const ThrownKnife& knife) { return knife.position.x < 0; });
}

void HallScene::stepBodyguard(const SceneWorld& world) {
  auto& guard = hall.guard;
  const auto& art = *art_;
  guard.previous = guard.position;
  if (guard.pose == GuardPose::Throw && (guard.frame += 0.5F) >= static_cast<f32>(art.guardThrow.size())) {
    guard.pose = GuardPose::Stand;
    guard.frame = 0;
  }
  if (guard.pose == GuardPose::Strike) guard.frame = std::min(static_cast<f32>(art.guard.size() - 1), guard.frame + 0.25F);
  if (hall.phase == HallPhase::Panthers && !world.player.death && world.player.position.y < guard.position.y + 12) {
    // She lets nobody come near the boss.
    throwKnife(world);
    return;
  }
  if (hall.phase == HallPhase::Choke) {
    chokeBodyguard(world);
    return;
  }
  if (hall.phase == HallPhase::Crawl) {
    crawlBodyguard(world);
    return;
  }
  if (hall.phase != HallPhase::Bodyguard) return;

  if (guard.pose == GuardPose::Down) stepFallenGuard(world);
  else attack(world);
}

// The player throws himself at her when she lies on the floor.
void HallScene::stepFallenGuard(const SceneWorld& world) {
  auto& guard = hall.guard;
  if (guard.speed > 0) {
    const auto next = guard.position + guard.speed * directionVector(guard.direction);
    guard.speed = std::max(0.0F, guard.speed - 0.1F);
    // In the source she slides into walls, where the player cannot get to her any more.
    if (placeFree(world.player, world.players().ground(), next)) guard.position = next;
    else guard.speed = 0;
    if (guard.speed == 0 && !world.player.death && !standNear(world.player, world.players().ground(), guard.position, touchDistance - 2)) guard.position = standNear(world.player, world.players().ground(), guard.position, 200).value_or(guard.position);
  }
  if (world.player.death || glm::distance(guard.position, world.player.position) >= touchDistance) return;
  letGoForScene(world.player, world.state);
  dropSword(world.state.effects, guard.position, guard.direction);
  hall.place = world.player.position;
  world.player.position = guard.position;
  world.player.facing = guard.direction;
  guard.speed = 0;
  guard.frame = 0;
  hall.phase = HallPhase::Choke;
}

void HallScene::attack(const SceneWorld& world) {
  auto& guard = hall.guard;
  auto& effects = world.state.effects;
  if (world.player.death || guard.pose == GuardPose::Strike) {
    guard.speed = 0;
    return;
  }
  if (guard.wait > 0) {
    --guard.wait;
    return;
  }

  // Nothing but a thrown weapon stops her.
  const auto body = collisionShape(art_->guardMask, guard.position, guard.direction);
  const auto hit = std::ranges::find_if(world.state.weapons, [&](const WeaponDrop& weapon) {
    return weapon.speed > 0 && weapon.used && weapon.kind != WeaponKind::ThrowingKnife &&
           overlaps(body, collisionShape(world.room.enemyAssets.weaponMask, weapon.position, weapon.angle));
  });
  if (hit != world.state.weapons.end()) {
    guard.pose = GuardPose::Down;
    guard.direction = hit->direction;
    guard.speed = 1.5F;
    hit->direction += 180;
    shakeCamera(effects, 10);
    world.state.sounds.insert(world.state.sounds.end(), {Sound::Hit, Sound::WallHit});
    splashBlood(effects, guard.position, 6);
    return;
  }
  if (!clear(world, guard.position, world.player.position)) {
    guard.speed = 0;
    guard.stride = 0;
    throwKnife(world);
    return;
  }
  guard.direction = directionOf(world.player.position - guard.position);
  const auto distance = glm::distance(guard.position, world.player.position);
  if (guard.pose == GuardPose::Stand) guard.frame = std::min(2.0F, guard.frame + 0.25F);
  if (distance < bladeDistance && !world.player.invulnerable) {
    guard.pose = GuardPose::Strike;
    guard.frame = 0.25F;
    guard.speed = 0;
    die(world.player, world.players(), {WeaponKind::Knife, guard.position});
    return;
  }
  guard.speed = std::min(4.0F, distance);
  guard.stride += 1;
  guard.position += guard.speed * directionVector(guard.direction);
}

void HallScene::chokeBodyguard(const SceneWorld& world) {
  auto& guard = hall.guard;
  const auto before = guard.frame;
  guard.frame += 0.2F;
  for (const auto blow : {5.0F, 8.0F, 21.0F, 25.0F}) {
    if (!passes(before, guard.frame, blow)) continue;
    world.state.sounds.push_back(Sound::WeaponHit);
    shakeCamera(world.state.effects, 5);
  }
  if (passes(before, guard.frame, offFrame)) {
    world.player.wounds = 0;
    world.player.facing = guard.direction + 180;
    returnFromScene(world.player, world.players().ground(), 30, hall.place);
    world.player.velocity = 3.0F * directionVector(world.player.facing);
  }
  if (guard.frame < chokeEnd) return;
  hall.phase = HallPhase::Crawl;
  guard.frame = 0;
  guard.wait = 60;
}

void HallScene::crawlBodyguard(const SceneWorld& world) {
  auto& guard = hall.guard;
  const auto& art = *art_;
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
    if (!placeFree(world.player, world.players().ground(), guard.position + 16.0F * along)) guard.direction += 4;
    if (placeFree(world.player, world.players().ground(), guard.position + 0.5F * along)) guard.position += 0.5F * along;
  }
  if (guard.wait > 0) {
    --guard.wait;
    return;
  }
  if (world.player.death || glm::distance(guard.position, world.player.position) >= touchDistance) return;
  letGoForScene(world.player, world.state);
  // Her knives fall out of her clothes.
  for (i32 knife = 0; knife < 3; ++knife) {
    const glm::vec2 offset{randomBetween(world.state.random, -32, 32), randomBetween(world.state.random, -32, 32)};
    const auto place = standNear(world.player, world.players().ground(), guard.position + offset, 60).value_or(guard.position);
    world.state.weapons.push_back({WeaponKind::ThrowingKnife, place, 0, 0, randomBetween(world.state.random, 0, 360), 1, 1, 0, false, -1});
  }
  hall.energy = randomInt(world.state.random, 1, 4);
  hall.place = world.player.position;
  world.player.position = guard.position;
  world.player.facing = guard.direction;
  guard.frame = 3;
  hall.phase = HallPhase::Bash;
}

// The same as with a man on the floor: each click is a blow.
void HallScene::beatBodyguard(const SceneWorld& world, bool pressed) {
  auto& guard = hall.guard;
  if (guard.frame < 3) {
    guard.frame = std::min(3.0F, guard.frame + 0.25F);
    return;
  }
  if (!pressed) return;
  world.state.sounds.push_back(Sound::WeaponHit);
  shakeCamera(world.state.effects, 3);
  if (hall.energy > 0) {
    --hall.energy;
    guard.frame = 0;
    return;
  }
  world.state.sounds.insert(world.state.sounds.end(), {Sound::Hit, Sound::Punch});
  shakeCamera(world.state.effects, 5);
  addBloodPool(world.state.effects, guard.position + glm::vec2(20, 24) * directionVector(guard.direction));
  world.player.wounds = 0;
  world.player.facing = guard.direction + 180;
  returnFromScene(world.player, world.players().ground(), 30, hall.place);
  hall.phase = HallPhase::Impressed;
  world.talk.sayAsBoss(world.player, BossTalk::BossIsImpressed, {texts().speeches->boss_is_impressed, Face::Boss});
}

void HallScene::stepBoss(const SceneWorld& world) {
  auto& effects = world.state.effects;
  const auto& art = *art_;
  const auto pose = [&](BossPose next) {
    hall.pose = next;
    hall.frame = 0;
  };
  if (hall.push > 0) pushBack(world);
  dropGun(world);

  const auto shoot = [&](f32 side, f32 shellSide) {
    if (hall.ammo <= 0) return false;
    --hall.ammo;
    const auto muzzle = hall.boss + 32.0F * directionVector(hall.angle - 90 - 10 * side);
    const auto direction = hall.angle - 90;
    world.state.bullets.push_back({muzzle, muzzle, muzzle, direction, 12, true});
    world.state.sounds.push_back(Sound::SubmachineGun);
    hall.angle += randomBetween(world.state.random, -3, 3);
    ejectShell(effects, EffectSprite::PistolShell, hall.boss + 24.0F * directionVector(hall.angle - 90 + 5 * shellSide), hall.angle - 70 - 70 * shellSide);
    return true;
  };
  const auto dropMagazine = [&](f32 turn, f32 direction) {
    ejectShell(effects, EffectSprite::Magazine, hall.boss + 24.0F * directionVector(hall.angle + turn), hall.angle + direction);
  };
  const auto aim = [&] { hall.angle = turnToward(hall.angle, directionOf(world.player.position - hall.boss) + 90, 4); };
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
      letGoForScene(world.player, world.state);
      hall.phase = HallPhase::Despair;
      world.talk.sayAsBoss(world.player, BossTalk::BossGivesUp, {texts().speeches->boss_gives_up, Face::BossMad});
      break;
    case BossPose::Idle:
    case BossPose::Die: break;
  }
}

// He pushes himself and his chair back from the desk.
void HallScene::pushBack(const SceneWorld& world) {
  hall.boss.y -= hall.push;
  hall.chairShift -= hall.push;
  hall.push = hall.push > 0.15F ? hall.push - 0.1F : 0;
  if (hall.push == 0) {
    world.room.updateGeometry(world.state);
    // Nobody may stay inside the chair.
    if (!placeFree(world.player, world.players().ground(), world.player.position)) world.player.position = standNear(world.player, world.players().ground(), world.player.position, 100).value_or(world.player.position);
  }
}

void HallScene::dropGun(const SceneWorld& world) {
  // Only her knives reach his hands.
  const bool twoGuns = hall.pose == BossPose::Shoot || hall.pose == BossPose::Reload;
  const bool oneGun = hall.pose == BossPose::ShootOne || hall.pose == BossPose::ReloadOne;
  if (twoGuns || oneGun) {
    const auto body = collisionShape(twoGuns ? art_->bothGunsMask : art_->oneGunMask, hall.boss, hall.angle);
    const auto knife = std::ranges::find_if(world.state.weapons, [&](const WeaponDrop& weapon) {
      return weapon.speed > 0 && weapon.kind == WeaponKind::ThrowingKnife && overlaps(body, collisionShape(world.room.enemyAssets.weaponMask, weapon.position, weapon.angle));
    });
    if (knife != world.state.weapons.end()) {
      const auto side = twoGuns ? -12.0F : 12.0F;
      const auto hand = hall.boss + glm::vec2(side, 0);
      squirtBlood(world.state.effects, hand, knife->direction, 20, 5);
      world.state.weapons.erase(knife);
      world.state.weapons.push_back(spawnWeaponDrop(WeaponKind::SubmachineGun, hand, twoGuns ? randomBetween(world.state.random, 160, 200) : randomBetween(world.state.random, -20, 20), 1.5F, 0, world.state.random));
      world.state.sounds.push_back(Sound::Cut);
      hall.angle = 0;
      hall.pose = twoGuns ? BossPose::Hit : BossPose::HitAgain;
      hall.frame = 0;
    }
  }
}

void HallScene::endBoss(const SceneWorld& world) {
  auto& effects = world.state.effects;
  const auto last = static_cast<f32>(art_->die.size() - 1);
  hall.frame = std::min(last, hall.frame + 0.2F);
  if (hall.frame > 12 && !hall.shotHimself) {
    hall.shotHimself = true;
    spillBlood(effects, hall.boss, 0, {.sprays = 8, .drops = 4, .clouds = 4});
    shakeCamera(effects, 10);
    // The bullet leaves his head on the other side. It cannot hit the player.
    const auto wound = hall.boss + glm::vec2(12, 0);
    world.state.bullets.push_back({wound, wound, wound, 0, 12});
    world.state.sounds.insert(world.state.sounds.end(), {Sound::Magnum, Sound::MissionClear});
    world.hud.showChapterClear();
  }
  if (hall.frame < last) return;
  const auto hand = hall.boss - glm::vec2(12, 0);
  hall.revolver = Revolver{.position = hand, .previous = hand, .direction = 170, .angle = randomBetween(world.state.random, 0, 360), .spin = randomInt(world.state.random, 0, 1) == 0 ? -1.0F : 1.0F};
  goOn(world);
  hall.phase = HallPhase::Silence;
  hall.wait = 180;
}

bool HallScene::reachesGun(const Player& player) const {
  constexpr f32 distance = 20;
  return hall.phase == HallPhase::GunLeft && glm::distance(hall.revolver->position, player.position) < distance;
}

bool HallScene::takeGun(const SceneWorld& world) {
  const auto& input = world.input;
  if (!reachesGun(world.player) || !(input.attackPressed || input.secondaryPressed || input.executePressed)) return false;
  letGoForScene(world.player, world.state);
  world.player.inventory.lastGun = true;
  hall.revolver.reset();
  hall.phase = HallPhase::Armed;
  world.state.sounds.push_back(Sound::PickUp);
  return true;
}

void HallScene::draw(std::vector<SpriteDraw>& draws, const SceneFacts& facts) const {
  const auto& art = *art_;
  const auto ticks = static_cast<f32>(facts.state.effects.ticks);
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

  const auto corner = facts.view.camera.center.x + facts.view.camera.center.y;
  for (const auto& glimmer : art.glimmers) {
    const auto frame = std::fmod(glimmer.frame + ticks * 0.05F + corner * 0.1F, static_cast<f32>(art.glimmer.size()));
    draws.push_back(placed(at(art.glimmer, frame), glimmer.position, glimmer.angle + corner * 0.02F));
  }

  draws.push_back(art.chair);
  draws.back().position.y += hall.boss.y - art.boss.y;
  const bool alone = facts.player.death && hall.phase == HallPhase::Boss;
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
    auto gun = placed(facts.room.lastGun->gun, revolver.position, revolver.angle);
    appendTreasure(draws, std::move(gun), ticks * 8);
    if (hall.phase == HallPhase::GunLeft) point(revolver.position + glm::vec2(0, wave - 16));
  }

  // The player needs these weapons, wherever they lie.
  if (facts.player.death) return;
  const bool trophy = hall.phase < HallPhase::Choke;
  const bool knives = hall.phase == HallPhase::Impressed || hall.phase == HallPhase::Boss;
  for (const auto& weapon : facts.state.weapons) {
    if (weapon.speed > 0 || !(weapon.kind == WeaponKind::Trophy ? trophy : weapon.kind == WeaponKind::ThrowingKnife && knives)) continue;
    point(weapon.position + glm::vec2(0, 3 * gm::cosine(ticks * 6) - 16));
  }
}

}
