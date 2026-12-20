#include "Biker.hpp"

#include "Angles.hpp"
#include "Blend.hpp"
#include "EnemyRules.hpp"
#include "Hud.hpp"
#include "Mission.hpp"
#include "Palette.hpp"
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

constexpr CollisionBox body{-8, -8, 8, 8};
constexpr CollisionBox blade{-4, -4, 4, 4};
// The player stops here, and the doors close behind him.
constexpr f32 arenaLine = 320;
constexpr i32 fightClock = 700;
constexpr f32 orbit = 70;
constexpr f32 tooClose = 32;
constexpr f32 finishDistance = 14;
constexpr f32 swingSpeed = 0.35F;
constexpr f32 crawlSpeed = 0.15F;

// Walls and doors stop the cleaver and the glances of the biker. Furniture does not.
bool solid(const EnemyEnvironment& world, const CollisionShape& shape) {
  if (!clearOfWalls(world, shape)) return true;
  for (usize door = 0; door < world.doors.size(); ++door) {
    if (overlaps(shape, world.doors[door].shape(world.room.doors[door]))) return true;
  }
  return false;
}

bool sees(const EnemyEnvironment& world, glm::vec2 from, glm::vec2 to) {
  const auto delta = to - from;
  const auto samples = static_cast<i32>(std::round(glm::length(delta) / 4));
  for (i32 index = 1; index <= samples; ++index) {
    if (solid(world, collisionShape(body, from + delta * (static_cast<f32>(index) / static_cast<f32>(samples))))) return false;
  }
  return true;
}

// He stands beside the cleaver that sticks in the wall.
glm::vec2 besideCleaver(const Cleaver& cleaver) {
  return cleaver.bounced ? cleaver.position : cleaver.position + 14.0F * directionVector(cleaver.angle + 135);
}

}

xyz::polymorphic<Scene> BikerArt::start(WalkRoomState&) const {
  auto scene = makeScene<BikerScene>(*this);
  dynamic_cast<BikerScene&>(*scene).biker = {.position = position, .previous = position};
  return scene;
}

void BikerArt::depths(std::vector<i32>& depths) const {
  for (const auto* picture : {&walk.front(), &pry.front(), &rise.front(), &crawl.front(), &finish.front(), &cleaver, &arrow, &bag.frames.front(), &bag.arrow}) depths.push_back(picture->depth);
}

void BikerScene::hold(SceneHold& hold, const SceneFacts& facts) const {
  if (biker.holdsPlayer()) hold.locked = hold.turned = hold.keepsFacing = true;
  if (biker.phase == BikerPhase::Finish) hold.pinned = true;
  if (biker.phase == BikerPhase::Computer) hold.musicVolume = biker.volume;
  if (offersClub(facts.player) && overlaps(collisionShape(facts.room.playerMask, facts.player.position), art_->bag.bounds)) hold.cursor = CursorAction::PickUp;
}

// He does not let the player leave before his fight is over.
void BikerScene::report(Progress& progress, const WalkRoomState&) const { progress.shutsElevators = biker.phase != BikerPhase::Dead; }

std::optional<Music> BikerScene::music(const WalkRoomState&) const {
  return biker.phase != BikerPhase::Computer && biker.phase != BikerPhase::Dead ? std::optional(Music::Release) : std::nullopt;
}

void BikerScene::blend(const Scene&, f32 amount) {
  biker.position = blendPosition(biker.previous, biker.position, amount);
  if (biker.cleaver) biker.cleaver->position = blendPosition(biker.cleaver->previous, biker.cleaver->position, amount);
}

std::optional<PlayerPose> BikerScene::playerPose(const SceneFacts& facts) const {
  if (biker.phase != BikerPhase::Finish) return std::nullopt;
  PlayerPose pose;
  play(pose, facts.room, facts.player, art_->finish, biker.frame, MaskPose::BikerFinish);
  return pose;
}

Turn BikerScene::step(SceneStage stage, const SceneWorld& world) {
  if (stage == SceneStage::Use && world.input.secondaryReleased && world.player.secondaryHold < Player::dropHoldSteps && takeClub(world)) {
    world.player.secondaryHold = 0;
    return Turn::Taken;
  }
  if (stage != SceneStage::Opponents) return Turn::Open;
  if (const auto blow = act(world); !world.blow) world.blow = blow;
  return Turn::Open;
}

bool BikerScene::moveCleaver(const SceneWorld& world) {
  if (!biker.cleaver) return false;
  auto& cleaver = *biker.cleaver;
  cleaver.previous = cleaver.position;
  if (cleaver.speed <= 0) return false;
  const EnemyEnvironment around{world.room, world.room.geometry(world.state), world.state.doors};
  cleaver.angle += 23;
  const auto along = directionVector(cleaver.direction);
  const auto steps = std::max(1, static_cast<i32>(std::ceil(cleaver.speed)));
  const auto part = along * cleaver.speed / static_cast<f32>(steps);
  for (i32 step = 0; step < steps; ++step) {
    const auto next = cleaver.position + part;
    if (!solid(around, collisionShape(blade, next))) {
      cleaver.position = next;
      if (!world.player.death && overlaps(collisionShape(blade, next), collisionShape(world.room.playerMask, world.player.position))) return true;
      continue;
    }
    const bool sideways = solid(around, collisionShape(blade, cleaver.position + glm::vec2(part.x, 0)));
    const auto wall = sideways ? (along.x > 0 ? 0.0F : 180.0F) : (along.y < 0 ? 90.0F : 270.0F);
    const auto pryRoom = collisionShape(art_->pryRoom, cleaver.position - 2.0F * directionVector(wall), wall);
    if (!cleaver.bounced && freePosition(around, pryRoom)) {
      cleaver.angle = wall;
      cleaver.speed = 0;
      shakeCamera(world.state.effects, 2);
      world.state.sounds.push_back(Sound::WallHit);
      return false;
    }
    if (!cleaver.bounced) world.state.sounds.push_back(Sound::Parry);
    cleaver.bounced = true;
    cleaver.direction = directionOf(sideways ? glm::vec2(-along.x, along.y) : glm::vec2(along.x, -along.y));
    cleaver.speed *= 0.5F;
    break;
  }
  if (cleaver.bounced) cleaver.speed = std::max(0.0F, cleaver.speed - 0.5F);
  return false;
}

std::optional<EnemyHit> BikerScene::fight(const SceneWorld& world) {
  const auto& art = *art_;
  if (world.player.death) return std::nullopt;
  if (biker.turnWait > 0) --biker.turnWait;
  biker.wait = biker.wait > 0 ? biker.wait - 1 : fightClock;
  const auto pose = [&](BikerPose next, f32 frame = 0) {
    biker.pose = next;
    biker.frame = frame;
  };
  const auto swing = [&] {
    pose(BikerPose::Swing);
    world.state.sounds.push_back(Sound::Swing);
  };
  if (biker.wait == 515 || biker.wait == 315) {
    pose(BikerPose::Draw);
    world.state.sounds.push_back(Sound::DrawKnife);
  }
  if (biker.wait == 500 || biker.wait == 300) swing();
  if (biker.wait == 16) pose(BikerPose::Draw);
  if (biker.wait == 1) {
    pose(BikerPose::Toss, 1);
    biker.phase = BikerPhase::Toss;
    biker.tossed = false;
    world.state.sounds.push_back(Sound::DrawKnife);
    return std::nullopt;
  }
  if (biker.pose == BikerPose::Draw) return std::nullopt;

  const EnemyEnvironment around{world.room, world.room.geometry(world.state), world.state.doors};
  const auto shape = collisionShape(body, biker.position);
  if (biker.pose == BikerPose::Walk && std::ranges::any_of(world.state.weapons, [&](const WeaponDrop& weapon) {
        return weapon.speed > 0 && overlaps(shape, collisionShape(world.room.enemyAssets.weaponMask, weapon.position, weapon.angle));
      })) pose(BikerPose::Dodge);
  if (biker.pose != BikerPose::Swing && glm::distance(biker.position, world.player.position) < tooClose) swing();
  const bool swings = biker.pose == BikerPose::Swing;
  const bool dodges = biker.pose == BikerPose::Dodge;
  const auto target = world.player.position + (swings ? 0.0F : orbit) * directionVector(biker.circle);
  const auto way = target - biker.position;
  const auto distance = glm::length(way);
  const auto speed = dodges ? 6.0F : std::min(swings ? 4.0F : 3.0F, (swings ? 3.0F : 0.0F) + distance * 0.1F);
  biker.direction = directionOf(world.player.position - biker.position);
  const auto before = biker.position;
  if (distance > 0) {
    const auto move = way / distance * speed;
    for (const auto step : {glm::vec2(move.x, 0), glm::vec2(0, move.y)}) {
      if (freePosition(around, collisionShape(body, biker.position + step))) biker.position += step;
    }
  }
  if (glm::round(before) == glm::round(biker.position) && biker.turnWait == 0) {
    biker.circleStep = -biker.circleStep;
    biker.turnWait = 20;
  }
  biker.circle += biker.circleStep * (dodges ? 3.0F : 1.0F);
  const auto length = static_cast<f32>(swings ? art.swing.size() : dodges ? art.dodge.size() : art.walk.size());
  biker.frame += swings ? swingSpeed : dodges ? 0.5F : speed * 0.1F;
  if (biker.frame >= length) {
    if (swings || dodges) pose(BikerPose::Walk);
    else biker.frame -= length;
  }
  if (!swings || !overlaps(collisionShape(body, biker.position + 6.0F * directionVector(biker.direction)), collisionShape(world.room.playerMask, world.player.position))) {
    return std::nullopt;
  }
  return EnemyHit{WeaponKind::Knife, biker.position};
}

void BikerScene::toss(const SceneWorld& world) {
  if (biker.pose == BikerPose::Toss) {
    if (!world.player.death) biker.direction = directionOf(world.player.position - biker.position);
    biker.frame += swingSpeed;
    if (biker.frame >= 2 && !biker.tossed) {
      biker.tossed = true;
      const auto hand = biker.position + 16.0F * directionVector(biker.direction);
      biker.cleaver = Cleaver{.position = hand, .previous = hand, .direction = biker.direction};
      world.state.sounds.push_back(Sound::Throw);
    }
    if (biker.frame < static_cast<f32>(art_->toss.size())) return;
    biker.pose = BikerPose::Walk;
    biker.frame = 0;
    return;
  }
  if (!biker.cleaver || biker.cleaver->speed > 0) return;
  const auto target = besideCleaver(*biker.cleaver);
  const auto way = target - biker.position;
  const auto distance = glm::length(way);
  if (distance >= 5) {
    biker.direction = directionOf(way);
    biker.position += way / distance * std::min(3.0F, distance);
    biker.frame = std::fmod(biker.frame + 0.3F, static_cast<f32>(art_->walk.size()));
    return;
  }
  if (biker.cleaver->bounced) {
    resume(world);
    return;
  }
  biker.phase = BikerPhase::Pry;
  biker.frame = 1;
}

void BikerScene::resume(const SceneWorld& world) {
  biker.cleaver.reset();
  biker.phase = BikerPhase::Fight;
  biker.pose = BikerPose::Walk;
  biker.frame = 0;
  biker.wait = fightClock;
  biker.circle = directionOf(biker.position - world.player.position);
}

void BikerScene::takeStrike(const SceneWorld& world) {
  const auto& cleaver = *biker.cleaver;
  const auto reach = collisionShape(world.room.playerMask, world.player.position + 16.0F * directionVector(world.player.facing));
  if (!world.player.attacking || world.player.inventory.weapon != WeaponKind::Club ||
      !overlaps(reach, collisionShape(art_->pryMask, cleaver.position, cleaver.angle))) return;
  world.state.sounds.insert(world.state.sounds.end(), {Sound::Hit, Sound::WallHit});
  shakeCamera(world.state.effects, 5);
  biker.position = besideCleaver(cleaver);
  const auto away = directionOf(biker.position - world.player.position);
  spillBlood(world.state.effects, biker.position, away, {.sprays = 4, .drops = 3, .clouds = 3});
  biker.frame = 0;
  if (--biker.energy > 0) {
    biker.phase = BikerPhase::Stunned;
    biker.direction = away;
    biker.wait = 100;
  } else {
    biker.phase = BikerPhase::Fall;
    biker.direction = cleaver.angle;
    biker.wait = 30;
    breakHelmet(world.state.effects, cleaver.position, cleaver.angle + (world.player.scaleY > 0 ? 90.0F : -90.0F));
  }
  biker.cleaver.reset();
}

std::optional<EnemyHit> BikerScene::act(const SceneWorld& world) {
  const auto& art = *art_;
  biker.previous = biker.position;
  if (moveCleaver(world)) return EnemyHit{WeaponKind::Knife, biker.cleaver->position - directionVector(biker.cleaver->direction)};
  switch (biker.phase) {
    case BikerPhase::Computer: {
      biker.volume = std::max(0.0F, biker.volume - 0.0019F);
      biker.frame = std::fmod(biker.frame + 0.25F, static_cast<f32>(art.computer.size()));
      const EnemyEnvironment around{world.room, world.room.geometry(world.state), world.state.doors};
      if (world.player.death || !sees(around, biker.position, world.player.position)) break;
      biker.phase = BikerPhase::Entrance;
      // From here on the player starts again in front of him.
      world.state.checkpoint = true;
      biker.position.y -= 4;
      biker.direction = 90;
      biker.frame = 0;
      break;
    }
    case BikerPhase::Entrance:
      if (world.player.position.y < arenaLine) {
        world.player.position.y += 2;
        world.player.facing = world.player.strideDirection = 270;
        world.player.stride = std::fmod(world.player.stride + 0.25F, static_cast<f32>(world.room.legs.size()));
        break;
      }
      world.talk.sayAsBoss(world.player, BossTalk::BikerThreatens, {texts().speeches->biker_threatens, Face::Biker});
      biker.phase = BikerPhase::Threat;
      break;
    case BikerPhase::Threat:
      if (world.talk.talking()) break;
      world.room.barDoors(world.state, true);
      biker.phase = BikerPhase::Fight;
      break;
    case BikerPhase::Fight: return fight(world);
    case BikerPhase::Toss: toss(world); break;
    case BikerPhase::Pry:
      biker.frame += 0.15F;
      takeStrike(world);
      if (biker.phase != BikerPhase::Pry || biker.frame < static_cast<f32>(art.pry.size())) break;
      biker.position = besideCleaver(*biker.cleaver);
      resume(world);
      break;
    case BikerPhase::Stunned:
      if (biker.wait > 0) --biker.wait;
      else if ((biker.frame += 0.25F) >= static_cast<f32>(art.rise.size() - 1)) resume(world);
      break;
    case BikerPhase::Fall: fallDown(world); break;
    case BikerPhase::Crawl: crawl(world); break;
    case BikerPhase::Finish: finish(world); break;
    case BikerPhase::Dead: break;
  }
  return std::nullopt;
}

void BikerScene::fallDown(const SceneWorld& world) {
  const auto& art = *art_;
  if (biker.wait > 0) {
    --biker.wait;
    return;
  }
  biker.frame += crawlSpeed;
  if (biker.frame <= static_cast<f32>(art.fall.size() - 1)) return;
  // The two animations have their origins at different places.
  const auto turned = 14.0F * directionVector(biker.direction + 135);
  biker.position += turned;
  biker.phase = BikerPhase::Crawl;
  biker.frame = 0;
  biker.wait = 70;
  world.talk.sayAsBoss(world.player, BossTalk::BikerDespairs, {texts().speeches->biker_despairs, Face::BikerHurt});
}

void BikerScene::finish(const SceneWorld& world) {
  const auto& art = *art_;
  const auto before = biker.frame;
  const auto face = world.player.position + 18.0F * directionVector(world.player.facing);
  biker.frame += 0.2F;
  if (before < 11 && biker.frame >= 11) {
    world.state.sounds.insert(world.state.sounds.end(), {Sound::Punch, Sound::DoorHit, Sound::Neck, Sound::Hit});
    shakeCamera(world.state.effects, 5);
    pierceBody(world.state.effects, face, 4);
    splashBlood(world.state.effects, face, 16);
    biker.hurt = 1;
  }
  if (biker.hurt > 0) biker.hurt = std::min(3.0F, biker.hurt + 0.25F);
  if (biker.frame < static_cast<f32>(art.finish.size() - 1)) return;
  addBloodPool(world.state.effects, face);
  biker.phase = BikerPhase::Dead;
  biker.direction = world.player.facing;
  world.player.reload = 20;
  for (i32 pixel = 0; pixel < 16 && !placeFree(world.player, world.players().ground(), world.player.position); ++pixel) world.player.position -= directionVector(world.player.facing);
  world.room.barDoors(world.state, false);
  completeMission(world.state, world.hud);
}

void BikerScene::crawl(const SceneWorld& world) {
  const auto& art = *art_;
  if (world.talk.talking() || world.player.death) return;
  const EnemyEnvironment around{world.room, world.room.geometry(world.state), world.state.doors};
  biker.frame = std::fmod(biker.frame + crawlSpeed, static_cast<f32>(art.crawl.size()));
  const auto along = directionVector(biker.direction + 90);
  const bool pulls = (biker.frame > 0 && biker.frame < 3) || (biker.frame > 5 && biker.frame < 9) || biker.frame > 12;
  if (pulls) {
    if (!freePosition(around, collisionShape(body, biker.position + 16.0F * along))) biker.direction += 10;
    if (freePosition(around, collisionShape(body, biker.position + 0.5F * along))) biker.position += 0.5F * along;
  }
  if (biker.wait > 0) --biker.wait;
  if (biker.wait > 0 || world.player.inventory.weapon != WeaponKind::Club || glm::distance(biker.position, world.player.position) >= finishDistance) return;
  biker.phase = BikerPhase::Finish;
  biker.frame = 0;
  world.player.position = biker.position;
  world.player.facing = biker.direction + 90;
  world.player.velocity = {0, 0};
  world.player.attacking = false;
  world.player.secondaryHold = 0;
}

// The source has only one club. Thrown under the big table it is out of reach, and then nothing can end the fight.
bool BikerScene::offersClub(const Player& player) const { return !clubTaken || player.inventory.unarmed(); }

bool BikerScene::takeClub(const SceneWorld& world) {
  if (!offersClub(world.player) || !overlaps(collisionShape(world.room.playerMask, world.player.position), art_->bag.bounds)) return false;
  if (world.player.inventory.weapon != WeaponKind::None) letGoOfWeapon(world.player, world.state, 1);
  clubTaken = true;
  world.player.inventory = {WeaponKind::Club, 0};
  world.player.reload = 10;
  world.player.attacking = false;
  world.state.sounds.push_back(Sound::PickUp);
  return true;
}

void BikerScene::drawBag(std::vector<SpriteDraw>& draws, const SceneFacts& facts) const {
  const auto ticks = static_cast<f32>(facts.state.effects.ticks);
  const auto& picture = art_->bag.frames[clubTaken ? 1 : 0];
  if (!offersClub(facts.player) || facts.player.death) {
    draws.push_back(picture);
    return;
  }
  appendTreasure(draws, picture, ticks * 4);
  auto arrow = art_->bag.arrow;
  arrow.position += glm::vec2(0, 4 * gm::cosine(ticks * 8) - 12);
  draws.push_back(std::move(arrow));
}

void BikerScene::draw(std::vector<SpriteDraw>& draws, const SceneFacts& facts) const {
  drawBag(draws, facts);
  const auto ticks = static_cast<f32>(facts.state.effects.ticks);
  const auto& art = *art_;
  const auto shaded = [&](SpriteDraw pose, glm::vec2 position, f32 rotation) {
    pose.position = position;
    pose.rotation = rotation;
    auto shade = pose;
    shade.position += glm::vec2(1, 1);
    shade.color = 0x80000000;
    draws.push_back(std::move(shade));
    draws.push_back(std::move(pose));
  };
  const auto at = [](const std::vector<SpriteDraw>& frames, f32 frame) -> const SpriteDraw& {
    return frames[std::min(static_cast<usize>(frame), frames.size() - 1)];
  };
  // The player must not lose his only weapon in this fight.
  if (biker.phase != BikerPhase::Computer && biker.phase != BikerPhase::Dead) {
    for (const auto& weapon : facts.state.weapons) {
      if (weapon.speed > 0) continue;
      auto arrow = art.arrow;
      arrow.position = weapon.position + glm::vec2(0, 4 * gm::cosine(ticks * 8) - 8);
      draws.push_back(std::move(arrow));
    }
  }
  if (biker.cleaver && biker.phase != BikerPhase::Pry) shaded(art.cleaver, biker.cleaver->position, biker.cleaver->angle);
  switch (biker.phase) {
    case BikerPhase::Computer: shaded(at(art.computer, biker.frame), biker.position, 0); return;
    case BikerPhase::Pry: shaded(at(art.pry, biker.frame), biker.cleaver->position, biker.cleaver->angle); return;
    case BikerPhase::Stunned: shaded(at(art.rise, biker.frame), biker.position, biker.direction); return;
    case BikerPhase::Fall: shaded(at(art.fall, biker.frame), biker.position, biker.direction); return;
    case BikerPhase::Crawl: shaded(at(art.crawl, biker.frame), biker.position, biker.direction); return;
    case BikerPhase::Finish: shaded(at(art.clubbed, biker.hurt), facts.player.position, facts.player.facing); return;
    case BikerPhase::Dead: shaded(art.clubbed.back(), biker.position, biker.direction); return;
    default: break;
  }
  appendLight(draws, facts.state.effects, biker.position, art.walk.front().depth, 1'000);
  shaded(at(art.legs, std::fmod(biker.frame * 2, static_cast<f32>(art.legs.size()))), biker.position, biker.direction);
  const auto& frames = biker.pose == BikerPose::Draw ? art.draw : biker.pose == BikerPose::Swing ? art.swing :
                       biker.pose == BikerPose::Toss ? art.toss : biker.pose == BikerPose::Dodge ? art.dodge : art.walk;
  shaded(at(frames, biker.frame), biker.position, biker.direction);
}

}
