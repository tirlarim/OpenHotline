#include "Raid.hpp"

#include "Angles.hpp"
#include "EnemyRules.hpp"
#include "Gunfire.hpp"
#include "Palette.hpp"
#include "PlayerCombat.hpp"
#include "PlayerMovement.hpp"
#include "WalkSession.hpp"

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

void stepStumble(const EnemyEnvironment& world, Officer& officer) {
  auto& body = officer.body;
  const auto free = [&](glm::vec2 move) { return freePosition(world, enemyShape(world.room, body, body.position + move)); };
  if (!free({officer.push.x * 2, 0})) officer.push.x = 0;
  if (!free({0, officer.push.y * 2})) officer.push.y = 0;
  moveEnemy(world, body, officer.push);
  body.light = std::max(0.0F, body.light - 1);
  *officer.stumble += stumbleSpeed;
  if (*officer.stumble < static_cast<f32>(world.room.raid->stumble.size())) return;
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

void stepOfficer(const EnemyEnvironment& world, Officer& officer, std::optional<glm::vec2> player, WalkRoomState& state) {
  auto& body = officer.body;
  if (body.knockedOut) {
    stepKnockedOut(world, officer, state.random);
    return;
  }
  if (officer.stumble) {
    stepStumble(world, officer);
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

bool hitOfficer(const WalkRoom& room, WalkRoomState& state, const CollisionShape& shape, const Bullet& bullet) {
  if (!state.raid) return false;
  for (auto& officer : state.raid->officers) {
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

void WalkSession::kickDoorIn() {
  for (usize index = 0; index < state_.doors.size(); ++index) {
    const auto& door = room_->doors[index];
    if (!door.solid || !door.horizontal) continue;
    state_.doors[index].unlocked = true;
    state_.doors[index].swingSpeed = -12;
    state_.doors[index].swinger = DoorState::Swinger::Enemy;
  }
  room_->updateGeometry(state_);
  // Nobody fights on when the door flies open.
  surrenderOutlaws(state_);
  state_.sounds.insert(state_.sounds.end(), {Sound::DoorHit, Sound::Punch});
  // The music changes instead of the usual sound.
  finishMission();
  hud_.showChapterClear();
}

void WalkSession::surroundDen() {
  if (!state_.raid || state_.raid->phase != RaidPhase::Waiting) return;
  auto& raid = *state_.raid;
  raid.phase = RaidPhase::Inside;
  raid.siren = true;
  raid.pairs = 0;
  raid.officers.push_back(makeOfficer({248, 120}, 180, 1, state_.random));
  raid.officers.push_back(makeOfficer({352, 120}, 0, -1, state_.random));
  raid.officers.push_back(makeOfficer({280, 528}, 90, -1, state_.random));
  raid.officers.push_back(makeOfficer({336, 528}, 90, 1, state_.random));
  room_->updateGeometry(state_);
}

void WalkSession::stepAssault() {
  auto& raid = *state_.raid;
  const auto enter = [&](RaidPhase phase) {
    raid.phase = phase;
    raid.frame = 0;
  };
  if (remainingEnemies() <= sirenCrowd) raid.siren = true;
  // In the source the door also flies open for a dead player, and his screen says that the chapter is clear.
  if (dead() && raid.phase < RaidPhase::Entry) return;
  switch (raid.phase) {
    case RaidPhase::Waiting:
      if (remainingEnemies() <= raidCrowd) enter(RaidPhase::Approach);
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
      if (before <= kickFrame && raid.frame > kickFrame) kickDoorIn();
      if (raid.frame >= kickLength) enter(RaidPhase::Entry);
      break;
    }
    case RaidPhase::Entry:
      raid.leader.y += marchSpeed;
      raid.frame += 0.2F;
      if (raid.leader.y < entryPlace) break;
      raid.officers.push_back(makeOfficer(raid.leader, 270, 1, state_.random));
      enter(RaidPhase::Inside);
      break;
    case RaidPhase::Inside: break;
  }
  if (raid.phase < RaidPhase::Entry || raid.pairs == 0 || --raid.pairDelay > 0) return;
  raid.pairDelay = pairInterval;
  --raid.pairs;
  const EnemyEnvironment world{*room_, room_->geometry(state_), state_.doors};
  for (const f32 side : {1.0F, -1.0F}) {
    // Each of them starts beside the wall that he will follow.
    auto officer = makeOfficer(room_->raid->crew, 270, side, state_.random);
    auto& place = officer.body.position;
    while (freePosition(world, enemyShape(*room_, officer.body, place - glm::vec2(side, 0)))) place.x -= side;
    place.x += 8 * side;
    raid.officers.push_back(std::move(officer));
  }
}

void WalkSession::stepSniper() {
  auto& raid = *state_.raid;
  if (!raid.sniperAims()) return;
  ++raid.beamSteps;
  if (!raid.fired) raid.beam.x += 3 * gm::cosine(raid.beamSway);
  raid.beamSway += 2;
  // The beam goes through the windows up to the next wall. Between them it ends outside, and nobody is in danger.
  raid.beam.y = room_->raid->sniper.y;
  const auto& windows = room_->raid->windows;
  const auto blocked = [&](f32 y) {
    const CollisionBox tip{raid.beam.x, y, raid.beam.x + 1, y + 4};
    return y < 0 || std::ranges::any_of(room_->geometry(state_).obstacles, [&](const CollisionBox& box) {
      return tip.left < box.right && tip.right > box.left && tip.top < box.bottom && tip.bottom > box.top &&
             !std::ranges::contains(windows, box, &RaidArt::Window::bounds);
    });
  };
  while (!blocked(raid.beam.y - 1)) raid.beam.y -= 4;
  // Bullets pass a player who holds somebody by the throat.
  const bool ambush = player_.ambushes();
  if (dead() || player_.invulnerable || ambush || player_.position.y <= raid.beam.y || std::abs(player_.position.x - raid.beam.x) >= beamWidth) return;
  raid.fired = true;
  for (usize index = 0; index < windows.size(); ++index) {
    if (raid.brokenWindows[index] || raid.beam.x < windows[index].bounds.left || raid.beam.x >= windows[index].bounds.right) continue;
    raid.brokenWindows[index] = true;
    shatterGlass(state_.effects, windows[index].bounds, {0, -1});
    state_.sounds.push_back(Sound::Glass);
  }
  state_.sounds.push_back(Sound::WallHit);
  constexpr f32 upwards = 90;
  addBloodCloud(state_.effects, player_.position, upwards - 170, 1, upwards - 170, 0.9F);
  if (player_.shield) {
    takeBulletsWithShield(player_, world(), {1, upwards});
    return;
  }
  // No mask and no luck help against him.
  player_.wounds = Player::maxWounds;
  takeBullets(player_, world(), {1, upwards});
}

void WalkSession::strikeOfficers() {
  if (!player_.attacking || playerGun(player_.inventory.weapon) || dead()) return;
  const auto player = collisionShape(room_->playerMask, player_.position);
  const auto ahead = directionVector(player_.facing);
  for (auto& officer : state_.raid->officers) {
    auto& body = officer.body;
    if (body.knockedOut || officer.stumble) continue;
    if (!overlaps(player, enemyShape(*room_, body, body.position)) &&
        !overlaps(player, enemyShape(*room_, body, body.position - 24.0F * ahead))) continue;
    if (!combatLineClear(*room_, state_, body.position, player_.position)) continue;
    body.spawn = body.position;
    body.knockedOut = true;
    body.mode = EnemyMode::Idle;
    stopPath(body);
    body.direction = directionOf(body.position - player_.position);
    body.speed = 1.5F;
    body.frame = 1;
    body.recovery = randomBetween(state_.random, 100, 220);
    body.light = 0;
    state_.sounds.insert(state_.sounds.end(), {Sound::DoorHit, Sound::Punch});
  }
}

void WalkSession::stepRaid() {
  if (!state_.raid) return;
  auto& raid = *state_.raid;
  if (room_->id == RoomId::DenFloor) stepAssault();
  if (raid.phase == RaidPhase::Waiting) return;
  if (room_->id == RoomId::DenFloor) stepSniper();
  if (!raid.officers.empty()) surrenderOutlaws(state_);
  strikeOfficers();
  const EnemyEnvironment world{*room_, room_->geometry(state_), state_.doors};
  const auto player = dead() ? std::nullopt : std::optional(player_.position);
  for (auto& officer : raid.officers) stepOfficer(world, officer, player, state_);
}

void WalkSession::appendRaidDraws(std::vector<SpriteDraw>& draws) const {
  if (!state_.raid) return;
  const auto& raid = *state_.raid;
  const auto& art = *room_->raid;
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

  const auto& walk = room_->enemyAssets.art(EnemySprite::Officer).frames;
  const auto figure = [&](const std::vector<SpriteDraw>& frames, f32 frame, glm::vec2 position, f32 direction, i32 depth) {
    auto pose = frames[static_cast<usize>(frame) % frames.size()];
    pose.position = position;
    pose.rotation = direction;
    pose.depth = depth;
    shaded(std::move(pose), {1, 1});
  };
  if (room_->id == RoomId::DenFloor && raid.phase < RaidPhase::Inside) {
    const auto depth = art.sign.front().depth;
    const bool walks = raid.phase == RaidPhase::Approach || raid.phase == RaidPhase::Entry;
    if (walks) figure(art.legs, raid.frame * 2, raid.leader, 270, depth);
    figure(walks ? walk : raid.phase == RaidPhase::Sign ? art.sign : art.kick, raid.frame, raid.leader, 270, depth);
  }
  for (const auto& officer : raid.officers) {
    const auto& body = officer.body;
    if (body.knockedOut) {
      const auto& frames = room_->enemyAssets.art(EnemySprite::OfficerDown).frames;
      figure(frames, body.frame, body.position, body.direction, frames.front().depth);
      continue;
    }
    const auto depth = walk.front().depth;
    const auto frame = officer.stumble.value_or(body.frame);
    appendLight(draws, state_.effects, body.position, depth, 100 + static_cast<usize>(&officer - raid.officers.data()), body.light);
    figure(art.legs, frame * 2, body.position, body.direction, depth);
    figure(officer.stumble ? art.stumble : walk, frame, body.position, body.direction, depth);
  }

  if (room_->id != RoomId::DenFloor) return;
  auto random = std::minstd_rand(static_cast<u32>(state_.effects.ticks) * 31U + 11);
  random.discard(2);
  const auto line = [&](f32 width, f32 share, bool glows) {
    const auto wave = gm::cosine(static_cast<f32>(raid.beamSteps) * 8);
    const auto shade = glows ? std::uniform_real_distribution<f32>(0, 0.2F)(random) : 0.0F;
    const auto color = [&](f32 sign) { return gm::pack(glm::mix(glm::mix(gm::red, gm::white, share + sign * share * wave), gm::black, shade)); };
    draws.push_back({.texture = glows ? additiveTexture : solidTexture, .source = {0, 0, 1, 1}, .position = raid.beam - glm::vec2(width * 0.5F, 0),
                     .scale = {width, beamLength}, .color = color(glows ? -1.0F : 1.0F), .depth = art.legs.front().depth,
                     .gradient = Gradient{color(glows ? 1.0F : -1.0F), false}});
  };
  line(3, 0.2F, true);
  line(1, 0.3F, false);
}

}
