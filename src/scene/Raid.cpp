#include "Raid.hpp"

#include "Angles.hpp"
#include "Blend.hpp"
#include "EnemyRules.hpp"
#include "Gunfire.hpp"
#include "Hud.hpp"
#include "Mission.hpp"
#include "Palette.hpp"
#include "Player.hpp"
#include "PlayerCombat.hpp"
#include "PlayerMovement.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>

#include <algorithm>
#include <cmath>
#include <limits>

// objSwat and everything that brings it: objSwatOpenDoor, objSwatSpawn, objSwatVan and objLaser.
namespace oh {
namespace {

// The source compares with exactly ten and exactly three. A shot that killed two at once could skip the number,
// and then the police never came and the mission never ended.
constexpr usize sirenCrowd = 10;
constexpr usize raidCrowd = 3;

constexpr f32 signPlace = 72;
constexpr f32 signFrame = 20;
constexpr f32 kickFrame = 4;
constexpr f32 kickLength = 9;
constexpr f32 entryPlace = 96;
constexpr i32 pairInterval = 180;

constexpr f32 marchSpeed = 2;
constexpr i32 firstShot = 13;
constexpr f32 stumbleSpeed = 0.2F;
constexpr f32 outlawRange = 120;

constexpr f32 beamWidth = 4;
// Long enough that the foot of the beam below the house is never in the picture, also in a very tall window.
constexpr f32 beamLength = 4'096;

Officer makeOfficer(glm::vec2 position, f32 direction, f32 side, std::mt19937& random) {
  EnemyState body{EnemyKind::Officer, position, position, direction, direction};
  body.speed = marchSpeed;
  body.weapon = WeaponKind::Rifle;
  body.ammo = magazine(body.weapon);
  body.attackReload = firstShot;
  body.checkDelay = randomInt(random, 0, 29);
  body.frame = randomBetween(random, 0, 8);
  body.mode = EnemyMode::Patrol;
  return {std::move(body), side};
}

bool straight(f32 direction) {
  return std::abs(std::remainder(direction, 90.0F)) < 0.01F;
}

// Goes on straight until there is a wall to follow.
void seekWall(Officer& officer) {
  officer.body.seeksWall = true;
  officer.body.rounding = false;
  officer.circled = 0;
}

// scrSwatFollowWall keeps the wall on one side and goes around its ends.
void followWall(const EnemyEnvironment& world, Officer& officer) {
  auto& body = officer.body;
  const auto blocked = [&](f32 direction) {
    return !freePosition(world, enemyShape(world.room, body, body.position + 8.0F * directionVector(direction)));
  };
  if (body.speed == 0) {
    body.speed = 1;
    seekWall(officer);
  }
  body.direction = std::round(body.direction * 0.1F) * 10;
  const auto turn = officer.side * 10;
  if (body.seeksWall) {
    body.speed = 1;
    if (!straight(body.direction)) body.direction += turn;
    if (blocked(body.direction)) body.seeksWall = false;
  } else if (blocked(body.direction)) {
    if (blocked(body.direction + 9 * turn) && !blocked(body.direction - 9 * turn)) officer.side = -officer.side;
    body.direction += officer.side * 10;
    officer.circled = 0;
  } else {
    const bool ended = !blocked(body.direction - 9 * turn);
    if (ended) {
      body.rounding = true;
      body.turned += 10;
    }
    if (ended || !straight(body.direction)) {
      body.direction += body.rounding ? -turn : turn;
      if (body.rounding) officer.circled += 10;
    } else {
      body.rounding = false;
    }
    // After the first corner he leaves the wall now and then at the end of another one.
    // In the source two officers walk around a table for ever. Here they leave it after one round.
    if (straight(body.direction) && ((ended && body.turned > 90) || officer.circled >= 360)) seekWall(officer);
  }
  moveEnemy(world, body, body.speed * directionVector(body.direction));
}

// Officers shoot everybody near them who is not on their side, whether he has given up or not.
void shootOutlaws(const EnemyEnvironment& world, Officer& officer, WalkRoomState& state) {
  auto& body = officer.body;
  const EnemyState* nearest = nullptr;
  f32 best = outlawRange;
  for (const auto& enemy : state.enemies) {
    if (!combatTarget(enemy) || enemy.executing) continue;
    const auto distance = glm::distance(enemy.position, body.position);
    if (distance >= best) continue;
    nearest = &enemy;
    best = distance;
  }
  if (!nearest || look(world, body, nearest->position) != Sight::Clear) return;
  if (body.attackReload > 0) {
    --body.attackReload;
    return;
  }
  const auto first = state.bullets.size();
  fireEnemyGun(world.room, body, directionOf(nearest->position - body.position), state);
  for (auto index = first; index < state.bullets.size(); ++index) {
    state.bullets[index].hostile = false;
    state.bullets[index].police = true;
  }
}

void stepStumble(const EnemyEnvironment& world, Officer& officer, f32 stumbleLength) {
  auto& body = officer.body;
  const auto free = [&](glm::vec2 move) { return freePosition(world, enemyShape(world.room, body, body.position + move)); };
  if (!free({officer.push.x * 2, 0})) officer.push.x = 0;
  if (!free({0, officer.push.y * 2})) officer.push.y = 0;
  moveEnemy(world, body, officer.push);
  body.light = std::max(0.0F, body.light - 1);
  *officer.stumble += stumbleSpeed;
  if (*officer.stumble < stumbleLength) return;
  officer.stumble.reset();
  body.speed = marchSpeed;
}

// objSwatKnockedOut lies for two to four seconds, and then he comes after the player with a full magazine.
void stepKnockedOut(const EnemyEnvironment& world, Officer& officer, std::mt19937& random) {
  auto& body = officer.body;
  if (body.speed > 0) {
    const auto along = directionVector(body.direction);
    const bool free = freePosition(world, enemyShape(world.room, body, body.position + along * body.speed));
    if (free) body.position += along * body.speed;
    body.speed = free ? std::max(0.0F, body.speed - 0.1F) : 0;
    return;
  }
  if (body.recovery > 0) {
    body.recovery -= 1;
    return;
  }
  body.frame += 0.35F;
  if (body.frame < static_cast<f32>(world.room.enemyAssets.art(EnemySprite::OfficerDown).frames.size())) return;
  const auto place = body.position;
  const auto fallen = body.spawn;
  officer = makeOfficer(place, std::round((body.direction - 180) / 90) * 90, officer.side, random);
  // His body needs less room than he did on the floor, and he stood at the other place before.
  if (!freePosition(world, enemyShape(world.room, officer.body, place))) officer.body.position = fallen;
  startCharge(officer.body);
}

void stepOfficer(const EnemyEnvironment& world, Officer& officer, std::optional<glm::vec2> player, WalkRoomState& state, f32 stumbleLength) {
  auto& body = officer.body;
  if (body.knockedOut) {
    stepKnockedOut(world, officer, state.random);
    return;
  }
  if (officer.stumble) {
    stepStumble(world, officer, stumbleLength);
  } else {
    shootOutlaws(world, officer, state);
    const bool patrols = body.mode == EnemyMode::Patrol;
    stepGunman(world, body, player, state);
    // He does not stop to look around.
    if (body.mode == EnemyMode::Search) resumePost(world, body);
    if (!patrols && body.mode == EnemyMode::Patrol) seekWall(officer);
    if (body.mode == EnemyMode::Patrol) followWall(world, officer);
  }

  const auto shape = enemyShape(world.room, body, body.position);
  for (usize index = 0; index < state.doors.size(); ++index) {
    auto& door = state.doors[index];
    const auto& definition = world.room.doors[index];
    const bool quiet = std::abs(door.swingSpeed) < DoorState::quietSpeed;
    const auto contact = door.contactEnemy(definition, body.position, shape);
    if (contact == DoorState::EnemyContact::Opened && quiet) state.sounds.push_back(Sound::DoorOpen);
    if (contact != DoorState::EnemyContact::KnockedOut || officer.stumble) continue;
    // A slammed door only pushes him back.
    const auto hinge = definition.draw.position;
    officer.push = definition.horizontal ? glm::vec2(0, body.position.y < hinge.y ? -1 : 1) : glm::vec2(body.position.x < hinge.x ? -1 : 1, 0);
    officer.stumble = 0.0F;
    body.direction = directionOf(-officer.push);
    state.sounds.push_back(Sound::DoorHit);
  }
}

}

bool RaidScene::stopBullet(const Bullet& bullet, const CollisionShape& shape, const WalkRoom& room, WalkRoomState& state) {
  for (auto& officer : raid.officers) {
    const auto& body = officer.body;
    if (body.knockedOut || !overlaps(shape, collisionShape(room.enemyAssets.art(body.sprite()).mask, body.position, 0, glm::vec2(1.5F)))) continue;
    addSmoke(state.effects, bullet.position, bullet.direction - 180);
    if (officer.stumble) return true;
    officer.stumble = 0.0F;
    officer.push = directionVector(bullet.direction);
    return true;
  }
  return false;
}

xyz::polymorphic<Scene> RaidArt::start(WalkRoomState&) const {
  auto scene = makeScene<RaidScene>(*this);
  auto& raid = dynamic_cast<RaidScene&>(*scene).raid;
  raid.leader = leader;
  raid.beam = sniper;
  raid.brokenWindows.resize(windows.size());
  return scene;
}

void RaidArt::depths(std::vector<i32>& depths) const {
  for (const auto& vehicle : vehicles) depths.push_back(vehicle.draw.depth);
  for (const auto& window : windows) depths.push_back(window.whole.depth);
  if (!sign.empty()) depths.push_back(sign.front().depth);
}

void RaidScene::report(Progress& progress, const WalkRoomState&) const {
  progress.siren = raid.siren;
  // The police drive the player out of the den, whoever is left there. In the source the stairs also open when everybody
  // is dead before the police come. Then the player stood in front of a closed car and did not know why.
  if (!art_->windows.empty()) progress.stairsOpen = !raid.officers.empty();
}

void RaidScene::reshape(RoomShape& shape) const {
  if (raid.phase != RaidPhase::Waiting) std::ranges::transform(art_->vehicles, std::back_inserter(shape.closed), &RaidArt::Vehicle::bounds);
}

std::optional<Music> RaidScene::music(const WalkRoomState& state) const { return missionDone(state) ? std::optional(Music::Release) : std::nullopt; }

void RaidScene::blend(const Scene& previous, f32 amount) {
  const auto& before = dynamic_cast<const RaidScene&>(previous).raid;
  raid.leader = blendPosition(before.leader, raid.leader, amount);
  raid.beam = blendPosition(before.beam, raid.beam, amount);
  const auto officers = std::min(raid.officers.size(), before.officers.size());
  for (usize index = 0; index < officers; ++index) {
    auto& body = raid.officers[index].body;
    const auto& past = before.officers[index].body;
    body.position = blendPosition(past.position, body.position, amount);
    if (body.knockedOut == past.knockedOut) body.direction = blendDirection(past.direction, body.direction, amount);
  }
}

void surrenderOutlaws(WalkRoomState& state) {
  for (auto& enemy : state.enemies) {
    if (!combatTarget(enemy) || enemy.executing || enemy.kind == EnemyKind::Dog || enemy.mode == EnemyMode::Surrender) continue;
    dropEnemyWeapon(enemy, state.weapons, state.random, 0, 0);
    stopPath(enemy);
    enemy.kind = EnemyKind::Unarmed;
    enemy.mode = EnemyMode::Surrender;
    enemy.alertDelay = -1;
    enemy.attacking = false;
    enemy.speed = 0;
    enemy.frame = 0;
    enemy.light = 0;
    enemy.recoil = 0;
    enemy.scaleY = 1;
    // One bullet is enough for him.
    enemy.wounded = true;
  }
}

void RaidScene::kickDoorIn(const SceneWorld& world) const {
  for (usize index = 0; index < world.state.doors.size(); ++index) {
    const auto& door = world.room.doors[index];
    if (!door.solid || !door.horizontal) continue;
    world.state.doors[index].unlocked = true;
    world.state.doors[index].swingSpeed = -12;
    world.state.doors[index].swinger = DoorState::Swinger::Enemy;
  }
  world.room.updateGeometry(world.state);
  // Nobody fights on when the door flies open.
  surrenderOutlaws(world.state);
  world.state.sounds.insert(world.state.sounds.end(), {Sound::DoorHit, Sound::Punch});
  // The music changes instead of the usual sound.
  world.state.missionDone = true;
  world.hud.showChapterClear();
}

void RaidScene::surround(const SceneWorld& world) {
  raid.phase = RaidPhase::Inside;
  raid.siren = true;
  raid.pairs = 0;
  raid.officers.push_back(makeOfficer({248, 120}, 180, 1, world.state.random));
  raid.officers.push_back(makeOfficer({352, 120}, 0, -1, world.state.random));
  raid.officers.push_back(makeOfficer({280, 528}, 90, -1, world.state.random));
  raid.officers.push_back(makeOfficer({336, 528}, 90, 1, world.state.random));
  world.room.updateGeometry(world.state);
}

void RaidScene::assault(const SceneWorld& world) {
  const auto enter = [&](RaidPhase phase) {
    raid.phase = phase;
    raid.frame = 0;
  };
  if (remainingEnemies(world.state) <= sirenCrowd) raid.siren = true;
  // In the source the door also flies open for a dead player, and his screen says that the chapter is clear.
  if (world.player.death && raid.phase < RaidPhase::Entry) return;
  switch (raid.phase) {
    case RaidPhase::Waiting:
      if (remainingEnemies(world.state) <= raidCrowd) enter(RaidPhase::Approach);
      break;
    case RaidPhase::Approach:
      raid.leader.y += 1;
      raid.frame += 0.2F;
      if (raid.leader.y >= signPlace) enter(RaidPhase::Sign);
      break;
    case RaidPhase::Sign:
      raid.frame += 0.15F;
      if (raid.frame >= signFrame) enter(RaidPhase::Kick);
      break;
    case RaidPhase::Kick: {
      const auto before = raid.frame;
      raid.frame += 0.25F;
      if (before <= kickFrame && raid.frame > kickFrame) kickDoorIn(world);
      if (raid.frame >= kickLength) enter(RaidPhase::Entry);
      break;
    }
    case RaidPhase::Entry:
      raid.leader.y += marchSpeed;
      raid.frame += 0.2F;
      if (raid.leader.y < entryPlace) break;
      raid.officers.push_back(makeOfficer(raid.leader, 270, 1, world.state.random));
      enter(RaidPhase::Inside);
      break;
    case RaidPhase::Inside: break;
  }
  if (raid.phase < RaidPhase::Entry || raid.pairs == 0 || --raid.pairDelay > 0) return;
  raid.pairDelay = pairInterval;
  --raid.pairs;
  const EnemyEnvironment around{world.room, world.room.geometry(world.state), world.state.doors};
  for (const f32 side : {1.0F, -1.0F}) {
    // Each of them starts beside the wall that he will follow.
    auto officer = makeOfficer(art_->crew, 270, side, world.state.random);
    auto& place = officer.body.position;
    while (freePosition(around, enemyShape(world.room, officer.body, place - glm::vec2(side, 0)))) place.x -= side;
    place.x += 8 * side;
    raid.officers.push_back(std::move(officer));
  }
}

void RaidScene::aimSniper(const SceneWorld& world) {
  if (!raid.sniperAims()) return;
  ++raid.beamSteps;
  if (!raid.fired) raid.beam.x += 3 * gm::cosine(raid.beamSway);
  raid.beamSway += 2;
  // The beam goes through the windows up to the next wall. Between them it ends outside, and nobody is in danger.
  raid.beam.y = art_->sniper.y;
  const auto& windows = art_->windows;
  const auto blocked = [&](f32 y) {
    const CollisionBox tip{raid.beam.x, y, raid.beam.x + 1, y + 4};
    return y < 0 || std::ranges::any_of(world.room.geometry(world.state).obstacles, [&](const CollisionBox& box) {
      return tip.left < box.right && tip.right > box.left && tip.top < box.bottom && tip.bottom > box.top &&
             !std::ranges::contains(windows, box, &RaidArt::Window::bounds);
    });
  };
  while (!blocked(raid.beam.y - 1)) raid.beam.y -= 4;
  // Bullets pass a player who holds somebody by the throat.
  const bool ambush = world.player.ambushes();
  if (world.player.death || world.player.invulnerable || ambush || world.player.position.y <= raid.beam.y || std::abs(world.player.position.x - raid.beam.x) >= beamWidth) return;
  raid.fired = true;
  for (usize index = 0; index < windows.size(); ++index) {
    if (raid.brokenWindows[index] || raid.beam.x < windows[index].bounds.left || raid.beam.x >= windows[index].bounds.right) continue;
    raid.brokenWindows[index] = true;
    shatterGlass(world.state.effects, windows[index].bounds, {0, -1});
    world.state.sounds.push_back(Sound::Glass);
  }
  world.state.sounds.push_back(Sound::WallHit);
  constexpr f32 upwards = 90;
  addBloodCloud(world.state.effects, world.player.position, upwards - 170, 1, upwards - 170, 0.9F);
  if (world.player.shield) {
    takeBulletsWithShield(world.player, world.players(), {1, upwards});
    return;
  }
  // No mask and no luck help against him.
  world.player.wounds = Player::maxWounds;
  takeBullets(world.player, world.players(), {1, upwards});
}

void RaidScene::takeStrikes(const SceneWorld& world) {
  if (!world.player.attacking || playerGun(world.player.inventory.weapon) || world.player.death) return;
  const auto player = collisionShape(world.room.playerMask, world.player.position);
  const auto ahead = directionVector(world.player.facing);
  for (auto& officer : raid.officers) {
    auto& body = officer.body;
    if (body.knockedOut || officer.stumble) continue;
    if (!overlaps(player, enemyShape(world.room, body, body.position)) &&
        !overlaps(player, enemyShape(world.room, body, body.position - 24.0F * ahead))) continue;
    if (!combatLineClear(world.room, world.state, body.position, world.player.position)) continue;
    body.spawn = body.position;
    body.knockedOut = true;
    body.mode = EnemyMode::Idle;
    stopPath(body);
    body.direction = directionOf(body.position - world.player.position);
    body.speed = 1.5F;
    body.frame = 1;
    body.recovery = randomBetween(world.state.random, 100, 220);
    body.light = 0;
    world.state.sounds.insert(world.state.sounds.end(), {Sound::DoorHit, Sound::Punch});
  }
}

Turn RaidScene::step(SceneStage stage, const SceneWorld& world) {
  const bool upstairs = world.room.id == RoomId::DenFloor;
  if (stage == SceneStage::Arrival && !upstairs && world.state.missionDone && raid.phase == RaidPhase::Waiting) surround(world);
  if (stage != SceneStage::Finale) return Turn::Open;
  if (upstairs) assault(world);
  if (raid.phase == RaidPhase::Waiting) return Turn::Open;
  if (upstairs) aimSniper(world);
  if (!raid.officers.empty()) surrenderOutlaws(world.state);
  takeStrikes(world);
  const EnemyEnvironment around{world.room, world.room.geometry(world.state), world.state.doors};
  const auto player = world.player.death ? std::nullopt : std::optional(world.player.position);
  for (auto& officer : raid.officers) stepOfficer(around, officer, player, world.state, static_cast<f32>(art_->stumble.size()));
  return Turn::Open;
}

void RaidScene::draw(std::vector<SpriteDraw>& draws, const SceneFacts& facts) const {
  const auto& art = *art_;
  const auto shaded = [&](SpriteDraw pose, glm::vec2 offset) {
    auto shade = pose;
    shade.position += offset;
    shade.color = 0x80000000;
    draws.push_back(std::move(shade));
    draws.push_back(std::move(pose));
  };
  for (usize index = 0; index < art.windows.size(); ++index) {
    if (raid.brokenWindows[index]) draws.push_back(art.windows[index].broken);
    else shaded(art.windows[index].whole, {0, 3});
  }
  if (raid.phase == RaidPhase::Waiting) return;
  for (const auto& vehicle : art.vehicles) {
    if (vehicle.shadow) shaded(vehicle.draw, {2, 3});
    else draws.push_back(vehicle.draw);
  }

  const auto& walk = facts.room.enemyAssets.art(EnemySprite::Officer).frames;
  const auto figure = [&](const std::vector<SpriteDraw>& frames, f32 frame, glm::vec2 position, f32 direction, i32 depth) {
    auto pose = frames[static_cast<usize>(frame) % frames.size()];
    pose.position = position;
    pose.rotation = direction;
    pose.depth = depth;
    shaded(std::move(pose), {1, 1});
  };
  if (facts.room.id == RoomId::DenFloor && raid.phase < RaidPhase::Inside) {
    const auto depth = art.sign.front().depth;
    const bool walks = raid.phase == RaidPhase::Approach || raid.phase == RaidPhase::Entry;
    if (walks) figure(art.legs, raid.frame * 2, raid.leader, 270, depth);
    figure(walks ? walk : raid.phase == RaidPhase::Sign ? art.sign : art.kick, raid.frame, raid.leader, 270, depth);
  }
  for (const auto& officer : raid.officers) {
    const auto& body = officer.body;
    if (body.knockedOut) {
      const auto& frames = facts.room.enemyAssets.art(EnemySprite::OfficerDown).frames;
      figure(frames, body.frame, body.position, body.direction, frames.front().depth);
      continue;
    }
    const auto depth = walk.front().depth;
    const auto frame = officer.stumble.value_or(body.frame);
    appendLight(draws, facts.state.effects, body.position, depth, 100 + static_cast<usize>(&officer - raid.officers.data()), body.light);
    figure(art.legs, frame * 2, body.position, body.direction, depth);
    figure(officer.stumble ? art.stumble : walk, frame, body.position, body.direction, depth);
  }

  if (facts.room.id == RoomId::DenFloor) drawBeam(draws, facts.state.effects.ticks);
}

void RaidScene::drawBeam(std::vector<SpriteDraw>& draws, i32 ticks) const {
  auto random = std::minstd_rand(static_cast<u32>(ticks) * 31U + 11);
  random.discard(2);
  const auto line = [&](f32 width, f32 share, bool glows) {
    const auto wave = gm::cosine(static_cast<f32>(raid.beamSteps) * 8);
    const auto shade = glows ? std::uniform_real_distribution<f32>(0, 0.2F)(random) : 0.0F;
    const auto color = [&](f32 sign) { return gm::pack(glm::mix(glm::mix(gm::red, gm::white, share + sign * share * wave), gm::black, shade)); };
    draws.push_back({.texture = glows ? additiveTexture : solidTexture, .source = {0, 0, 1, 1}, .position = raid.beam - glm::vec2(width * 0.5F, 0),
                     .scale = {width, beamLength}, .color = color(glows ? -1.0F : 1.0F), .depth = art_->legs.front().depth,
                     .gradient = Gradient{color(glows ? 1.0F : -1.0F), false}});
  };
  line(3, 0.2F, true);
  line(1, 0.3F, false);
}

}
