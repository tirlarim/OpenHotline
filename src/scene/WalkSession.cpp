#include "WalkSession.hpp"

#include "errors/RuntimeError.hpp"

#include "Angles.hpp"
#include "EnemyRules.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/mat2x2.hpp>
#include <glm/vec3.hpp>
#include <glm/trigonometric.hpp>
#include <glm/ext/scalar_constants.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace oh {
namespace {

// scrShowDate shows the date on black, and the room fades in over the next three seconds.
constexpr i32 dateHold = 100;
constexpr i32 dateFadeSteps = 180;

// objSurveillanceCamera turns by 30 degrees to each side and waits for two seconds there.
f32 cameraTurn(i32 steps) {
  constexpr i32 way = 300;
  constexpr i32 rest = 120;
  const auto phase = steps % (2 * (way + rest));
  const auto turn = -30 + 0.2F * static_cast<f32>(std::min(phase % (way + rest), way));
  return phase < way + rest ? turn : -turn;
}

bool shown(Decoration::Scene scene, const WalkRoomState& state) {
  using Threat = StoryState::Threat;
  const auto threat = state.story ? state.story->threat : Threat::None;
  switch (scene) {
    case Decoration::Scene::Always: return true;
    case Decoration::Scene::Threat: return threat == Threat::Present;
    case Decoration::Scene::Murder: return threat == Threat::Over;
    case Decoration::Scene::ThreatOrMurder: return threat != Threat::None;
  }
  return true;
}

}

WalkSession::WalkSession(const WalkRoom& room, glm::vec2 spawn, std::optional<WalkRoomState> saved,
                         PlayerInventory inventory, f32 facing, MissionScore score, u32 seed)
    : room_(&room), player_{.position = spawn, .facing = facing, .inventory = inventory}, view_{.camera = {spawn}}, score_(std::move(score)) {
  if (saved) {
    state_ = std::move(*saved);
    // A saved floor must not repeat what was heard when the player left it.
    state_.sounds.clear();
    state_.clearedFloors.clear();
    for (auto& elevator : state_.elevators) elevator.wait = ElevatorState::arrivalWait;
    std::ranges::fill(state_.alarms, 0);
    auto enemyCount = room.enemies.size();
    if (state_.train && !room.train) throw RuntimeError("Saved train does not match the room");
    if (state_.train && state_.train->enemiesSpawned()) {
      enemyCount += static_cast<usize>(std::ranges::count(room.train->doors, true, &SubwayDoor::opens));
    }
    if (state_.alley) {
      if (!room.dumpster) throw RuntimeError("Saved alley encounter does not match the room");
      ++enemyCount;
    }
    if (state_.van) enemyCount += state_.van->landed;
    if (state_.elevators.size() != room.elevators.size() || state_.doors.size() != room.doors.size() || state_.enemies.size() != enemyCount) {
      throw RuntimeError("Saved instances do not match the room");
    }
  } else {
    state_.random.seed(seed);
    for (const auto& door : room.doors) state_.doors.push_back({door.draw.rotation});
    for (const auto& enemy : room.enemies) state_.enemies.push_back(spawnEnemy(enemy, state_.random));
    state_.weapons = room.weapons;
    for (const auto& [place, kinds, depth] : room.randomWeapons) {
      // objWeapon chooses between the weapons that need no unlocking.
      const auto choices = kinds.empty() ? usize{7} : kinds.size();
      const auto choice = std::uniform_int_distribution<usize>(0, choices - 1)(state_.random);
      const auto weapon = kinds.empty() ? static_cast<WeaponKind>(choice) : kinds[choice];
      state_.weapons.push_back({weapon, place, 0, 0, std::uniform_real_distribution<f32>(0, 360)(state_.random), 1, 1, magazine(weapon), kinds.empty(), depth});
    }
    state_.brokenGlass.resize(room.glass.size());
    state_.aquariumBursts.resize(room.aquariums.size());
    state_.elevators.resize(room.elevators.size());
    state_.alarms.resize(room.detectors.size());
    if (room.prison) state_.prison = PrisonState{.prisoner = room.prison->prisoner};
    if (room.wardrobe) {
      // He comes in from the street only when the day begins.
      state_.wardrobe = WardrobeState{.arrived = !inHomeHall(room.id) || spawn != room.spawn};
    }
    if (room.danceFloor) state_.spotlights = startSpotlights(*room.danceFloor, state_.effects.random);
    if (room.owner) state_.owner = ClubOwnerState{.position = room.owner->position, .previous = room.owner->position, .direction = room.owner->direction};
    if (room.biker) state_.biker = BikerState{.position = room.biker->position, .previous = room.biker->position};
    if (room.hall) {
      state_.hall = HallState{.boss = room.hall->boss, .previousBoss = room.hall->boss, .panthers = {}, .guard = {.position = room.hall->bodyguard, .previous = room.hall->bodyguard}, .knives = {}};
      for (const auto place : room.hall->panthers) {
        state_.hall->panthers.push_back({.position = place, .previous = place, .rest = std::uniform_int_distribution<i32>(30, 130)(state_.effects.random)});
      }
    }
    if (room.balcony) state_.balcony.emplace();
    if (room.bar) state_.bar.emplace();
    if (room.phoneRaid) {
      auto& raid = state_.phoneRaid.emplace();
      for (const auto& [role, place] : room.phoneRaid->people) {
        if (role == OfficeRole::Executive) raid.phase = PhoneRaidPhase::Executive;
        raid.people.push_back({.role = role, .position = place, .previous = place, .direction = std::uniform_real_distribution<f32>(0, 360)(state_.random),
                               .speed = static_cast<f32>(std::uniform_int_distribution<i32>(0, 1)(state_.random)),
                               .wait = std::uniform_int_distribution<i32>(60, 119)(state_.random), .check = std::uniform_int_distribution<i32>(0, 7)(state_.random)});
      }
    }
    if (room.hideout) state_.hideout = HideoutState{.position = room.hideout->position};
    if (room.cleaner) state_.cleaner = CleanerState{.position = room.cleaner->position, .previous = room.cleaner->position};
    if (room.janitors) {
      state_.janitors.emplace();
      for (const auto& [place, speaks] : room.janitors->places) state_.janitors->men.push_back({.position = place, .speaks = speaks});
    }
    if (room.ritual) state_.ritual.emplace();
    state_.banners.resize(room.banners.size(), 3);
    if (room.raid) {
      state_.raid.emplace();
      state_.raid->leader = room.raid->leader;
      state_.raid->beam = room.raid->sniper;
      state_.raid->brokenWindows.resize(room.raid->windows.size());
    }
    if (room.id == RoomId::Tutorial || peaceful(room.id)) {
      state_.story.emplace();
      if (room.id == RoomId::Tutorial) state_.story->wait = 30;
      state_.story->lights.resize(room.lights.size());
      // Nobody calls any more after the murder.
      state_.story->machineOn = !room.wardrobe && room.id != RoomId::FifteenthHome;
      if (room.shop && !room.shop->gang.empty()) {
        // objVictimWall removes itself and the others in one case of four.
        if (std::uniform_int_distribution<i32>(0, 3)(state_.random) > 0) state_.story->threat = StoryState::Threat::Present;
        else room.updateGeometry(state_);
      }
      if (room.delusion) {
        state_.delusion.emplace();
        room.updateGeometry(state_);
      }
      if (room.murderer) state_.murder.emplace();
      if (room.coma) {
        state_.coma.emplace();
        // Nobody switches the lights of the dream.
        for (auto& light : state_.story->lights) light.target = 1;
      }
      if (room.hospital) {
        state_.hospital.emplace();
        for (const auto& [place, direction, police] : room.hospital->staff) {
          state_.hospital->staff.push_back({.position = place, .direction = direction, .police = police});
        }
      }
    }
  }
  if (room.rider) {
    player_.masked = false;
    // He takes his helmet off at home.
    bareheaded_ = atHome(room.id) || inHomeHall(room.id);
  }
  hud_ = Hud(score_.points());
  wasClear_ = stageClear();
}

const Settings& WalkSession::defaultSettings() {
  static const Settings settings;
  return settings;
}

f32 WalkSession::sweep(f32 distance, bool horizontal) const {
  if (distance == 0) return 0;
  const auto& mask = room_->playerMask;
  const f32 center = horizontal ? player_.position.x : player_.position.y;
  const f32 crossCenter = horizontal ? player_.position.y : player_.position.x;
  const f32 front = center + (horizontal ? mask.right : mask.bottom);
  const f32 back = center + (horizontal ? mask.left : mask.top);
  const f32 crossMin = crossCenter + (horizontal ? mask.top : mask.left);
  const f32 crossMax = crossCenter + (horizontal ? mask.bottom : mask.right);
  const auto ground = room_->ground();
  distance = std::clamp(distance, (horizontal ? ground.left : ground.top) - back, (horizontal ? ground.right : ground.bottom) - front);

  const auto block = [&](const CollisionBox& box) {
    const f32 obstacleCrossMin = horizontal ? box.top : box.left;
    const f32 obstacleCrossMax = horizontal ? box.bottom : box.right;
    if (obstacleCrossMin >= crossMax || obstacleCrossMax <= crossMin) return;
    const f32 near = horizontal ? box.left : box.top;
    const f32 far = horizontal ? box.right : box.bottom;
    if (distance > 0 && front <= near) distance = std::min(distance, near - front);
    if (distance < 0 && back >= far) distance = std::max(distance, far - back);
  };
  const bool doorOpen = carReady();
  for (const auto& box : room_->geometry(state_).obstacles) {
    if (!doorOpen || box != room_->car->doorway) block(box);
  }
  for (const auto& stairs : blockedStairs()) block(stairs.trigger);
  // objHorBarrier lets the player enter before the objective is complete.
  if (!mayLeave()) {
    for (const auto& barrier : room_->exitBarriers) {
      if (barrier.sideways == horizontal && distance * static_cast<f32>(barrier.exit) > 0) block(barrier.bounds);
    }
  }
  return distance;
}

// In the source whoever is outside when the barrier closes can never be reached again, and the mission never ends.
// Here the player may go out to him.
void WalkSession::watchExits() {
  constexpr f32 near = 48;
  state_.shutExits.clear();
  outsiders_ = false;
  if (missionDone()) return;
  const auto& mask = room_->playerMask;
  const CollisionBox body{player_.position.x + mask.left, player_.position.y + mask.top, player_.position.x + mask.right, player_.position.y + mask.bottom};
  for (const auto& barrier : room_->exitBarriers) {
    if (!barrier.behind(body)) continue;
    state_.shutExits.push_back(barrier.bounds);
    if (!room_->street || glm::distance(barrier.bounds.center(), player_.position) > near) continue;
    outsiders_ = outsiders_ || std::ranges::any_of(state_.enemies, [&](const EnemyState& enemy) {
      return enemy.active && !enemy.corpse && room_->street->contains(enemy.position);
    });
  }
}

bool WalkSession::placeFree(glm::vec2 position) const {
  const auto& mask = room_->playerMask;
  const auto left = position.x + mask.left;
  const auto top = position.y + mask.top;
  const auto right = position.x + mask.right;
  const auto bottom = position.y + mask.bottom;
  const auto ground = room_->ground();
  if (left < ground.left || top < ground.top || right > ground.right || bottom > ground.bottom) return false;
  const auto intersects = [&](const CollisionBox& box) {
    return left < box.right && right > box.left && top < box.bottom && bottom > box.top;
  };
  if (!mayLeave() && std::ranges::any_of(room_->exitBarriers, [&](const auto& barrier) {
        const auto& box = barrier.bounds;
        const bool leaves = barrier.sideways
            ? (barrier.exit < 0 ? position.x < player_.position.x && player_.position.x + mask.left >= box.right
                                : position.x > player_.position.x && player_.position.x + mask.right <= box.left)
            : (barrier.exit < 0 ? position.y < player_.position.y && player_.position.y + mask.top >= box.bottom
                                : position.y > player_.position.y && player_.position.y + mask.bottom <= box.top);
        return leaves && intersects(box);
      })) return false;
  const bool doorOpen = carReady();
  return std::ranges::none_of(blockedStairs(), intersects, &Stairway::trigger) &&
         std::ranges::none_of(room_->geometry(state_).obstacles, [&](const CollisionBox& box) { return intersects(box) && !(doorOpen && box == room_->car->doorway); });
}

void WalkSession::moveAxis(bool horizontal, f32 walkSpeed) {
  auto& velocity = horizontal ? player_.velocity.x : player_.velocity.y;
  const auto otherVelocity = horizontal ? player_.velocity.y : player_.velocity.x;
  auto& coordinate = horizontal ? player_.position.x : player_.position.y;
  const auto movement = sweep(velocity, horizontal);
  if (movement == velocity) {
    coordinate += movement;
    return;
  }

  // scrPlayerMoveKeyboard tries an 8-pixel side offset at a wall or doorway before stopping.
  if (otherVelocity == 0) {
    for (const auto side : {-1.0F, 1.0F}) {
      auto target = player_.position;
      if (horizontal) target += glm::vec2(velocity, side * 8);
      else target += glm::vec2(side * 8, velocity);
      const auto nudge = side * walkSpeed;
      if (placeFree(target) && sweep(nudge, !horizontal) == nudge) {
        auto& crossCoordinate = horizontal ? player_.position.y : player_.position.x;
        crossCoordinate += nudge;
        return;
      }
    }
  }
  coordinate += movement;
  velocity = 0;
}

void WalkSession::step(const WalkInput& requested) {
  auto input = requested;
  if (stepProbe) stepProbe->before(*this, input);
  state_.sounds.clear();
  stepEffects(state_.effects, room_->effectArt);
  if (std::ranges::any_of(state_.effects.stains, [](const Effect& stain) { return stain.speed > 0; })) {
    stopPieces({*room_, room_->geometry(state_), state_.doors}, state_.effects);
  }
  if (room_->danceFloor) stepSpotlights(*room_->danceFloor, state_.spotlights, state_.effects.random);
  if (state_.noise > 0) --state_.noise;
  if (trainPasses(state_.effects)) state_.sounds.push_back(Sound::Train);
  stepWorld(input);
  for (const auto& [points, position] : score_.takeAwards()) hud_.addPoints(points, position - glm::vec2(0, 12));
  if (const auto combo = score_.advanceCombo(player_.masked && player_.mask == zackMask); combo > 1) {
    flashBackground(state_.effects, 10 + combo * 5, true);
    if (!dead()) hud_.addCombo(combo, MissionScore::comboPoints(combo), player_.position - glm::vec2(0, 32));
  }
  stepHud();
  if (stepProbe) stepProbe->after(*this);
}

SceneHold WalkSession::sceneHold() const {
  SceneHold hold;
  maskMenuHolds(hold);
  dateHolds(hold);
  trainHolds(hold);
  alleyHolds(hold);
  storyHolds(hold);
  homecomingHolds(hold);
  wardrobeHolds(hold);
  hospitalHolds(hold);
  producerHolds(hold);
  bikerHolds(hold);
  vanHolds(hold);
  ownerHolds(hold);
  stationHolds(hold);
  hallHolds(hold);
  balconyHolds(hold);
  riderHolds(hold);
  phoneRaidHolds(hold);
  janitorsHold(hold);
  ritualHolds(hold);
  telephoneHolds(hold);
  ledgeHolds(hold);
  hatchHolds(hold);
  carHolds(hold);
  return hold;
}

void WalkSession::stepWorld(const WalkInput& input) {
  stepGunfire();
  // The patient has rules of his own, and nobody is left in the room when the player drives away.
  if (stepHospital(input) || stepDeparture()) return;
  stepSurroundings();
  if (stepLedge(input)) {
    stepEnemies(*room_, std::nullopt, state_, score_);
    centerCamera();
    return;
  }
  stepFixtures();
  if (stepHatch()) {
    stepEnemies(*room_, std::nullopt, state_, score_);
    view_.camera.center = glm::mix(view_.camera.center, player_.position, 0.1F);
    return;
  }
  if (player_.death) {
    stepAfterDeath();
    return;
  }

  stepMask(input);
  stepSickness();
  stepHelmet();
  // The click that ends the conversation belongs to it, so the player stays locked for that step.
  const bool listening = talking();
  stepScenes(input);
  const auto control = takeControl(input, listening);
  stepLock(control.input);
  stepWalk(control);
  if (input.look) view_.crosshair = player_.position + *aimOffset(input.look);
  turnPlayer(control);
  stepActions(control);
  if (!stepOpponents()) return;
  stepRaid();
  // The click that ends the words of somebody starts nothing else.
  stepHall(listening ? WalkInput{} : input);
  stepBalcony();
  if (!dead() && stepCamera(control)) stepParkedCar();
}

void WalkSession::stepGunfire() {
  for (auto& burst : state_.aquariumBursts) {
    if (burst) ++*burst;
  }
  if (player_.muzzleLight > 3) player_.muzzleLight -= 3;
  else player_.muzzleLight = 0;
  // Bullets pass a player who holds somebody by the throat.
  const bool ambush = player_.execution && player_.execution->style != Player::ExecutionStyle::Finish;
  const auto hold = sceneHold();
  const bool exposed = !player_.death && (!player_.invulnerable || hold.mortal) && !ambush && !hold.safe;
  if (const auto hit = stepBullets(*room_, exposed ? std::optional(player_.position) : std::nullopt, state_, score_)) {
    if (player_.shield) takeBulletsWithShield(*hit);
    else takeBullets(*hit);
  }
  stepWater(*room_, state_);
  steamPots();
  for (usize index = 0; index < state_.doors.size(); ++index) {
    state_.doors[index].step(room_->doors[index], room_->furniture);
  }
}

void WalkSession::stepSurroundings() {
  stepTrain();
  stepBriefcase();
  stepDumpster();
  if (stairsOpen() || room_->dumpster) arrowPhase_ = std::fmod(arrowPhase_ + 8.0F, 360.0F);
  stepBomb();
  quietJanitor();
  watchExits();
}

void WalkSession::stepFixtures() {
  stepElevators();
  openAxeCase();
  stepTelephone();
  stepVan();
  stepStation();
  stepKnives();
  stepBanners();
}

void WalkSession::stepAfterDeath() {
  stepDead();
  feedDogs();
  stepEnemies(*room_, std::nullopt, state_, score_);
  stepProducer();
  stepBiker();
  stepOfficeWorkers();
  stepIntruder();
  stepRaid();
  stepHall({});
  stepBalcony();
  updateTrain();
}

void WalkSession::stepScenes(const WalkInput& input) {
  stepConversation(input);
  stepStory(input);
  stepBar();
  stepHideout();
  stepPhoneRaid(input);
  stepJanitors(input);
  stepRitual();
  if (dateSteps_ && ++*dateSteps_ >= dateHold + dateFadeSteps) dateSteps_.reset();
}

f32 WalkSession::viewReach() const {
  return player_.masked && player_.mask == georgeMask ? 2.0F : 1.0F;
}

WalkSession::Control WalkSession::takeControl(const WalkInput& requested, bool listening) {
  const auto hold = sceneHold();
  const bool locked = hold.locked || listening;
  // The player looks around during the menu and the conversation but does nothing else.
  const bool onlyLooks = (hold.looks || listening) && !hold.blind;
  auto input = onlyLooks ? WalkInput{.look = requested.look} : locked ? WalkInput{} : requested;
  if (reversed()) input.movement = -input.movement;
  if (locked) {
    player_.velocity = {0, 0};
    player_.attacking = false;
    player_.secondaryHold = 0;
  }
  // George looks twice as far. The source forgets to move his crosshair with the view.
  reachFurther(requested.lookFurther ? viewReach() + 0.8F : 1.0F);
  const auto direction = glm::length(input.movement) > 1 ? glm::normalize(input.movement) : input.movement;
  return {.input = input, .direction = direction, .locked = locked, .onlyLooks = onlyLooks, .listening = listening};
}

void WalkSession::stepWalk(const Control& control) {
  const auto hold = sceneHold();
  const f32 walkSpeed = hold.pace ? *hold.pace : player_.masked && player_.mask == brandonMask ? 4.0F : (player_.masked && player_.mask == grahamMask) || (room_->rider && riderArmed()) ? 3.5F : 3.0F;
  constexpr f32 acceleration = 0.5F;
  const auto previousPosition = player_.position;
  const auto scripted = mansionStep();
  if (scripted) player_.position += scripted->move;
  if (player_.shield) moveWithShield(control.input.movement);
  if (!executing() && !hold.pinned) {
    if (!player_.shield) player_.velocity += glm::clamp(control.direction * walkSpeed - player_.velocity, -acceleration, acceleration);
    if (!player_.shield) {
      moveAxis(true, walkSpeed);
      moveAxis(false, walkSpeed);
    }
    for (usize index = 0; index < state_.doors.size(); ++index) {
      auto& door = state_.doors[index];
      const bool quiet = std::abs(door.swingSpeed) < DoorState::quietSpeed;
      door.contactPlayer(room_->doors[index], player_.position, room_->playerMask);
      if (quiet && std::abs(door.swingSpeed) > DoorState::quietSpeed) state_.sounds.push_back(Sound::DoorOpen);
    }
  }
  const auto movement = player_.position - previousPosition;
  const f32 travel = glm::length(movement);
  if (travel > 0 && !player_.shield) player_.strideDirection = directionOf(movement);
  player_.stride = travel > 0 ? std::fmod(player_.stride + (scripted ? scripted->stride : travel * 0.12F), static_cast<f32>(walkingLegs().size())) : 0;
}

void WalkSession::turnPlayer(const Control& control) {
  const auto aim = aimOffset(control.input.look).value_or(control.direction);
  if (executing() || sceneHold().turned || glm::length(aim) <= 0.5F) return;
  const auto target = directionOf(aim);
  // The body slows every turn.
  player_.facing = player_.shield ? player_.facing + std::clamp(std::remainder(target - player_.facing, 360.0F), -6.0F, 6.0F) : target;
}

void WalkSession::stepActions(const Control& control) {
  const auto& input = control.input;
  if (player_.shield) {
    stepShield(input);
    return;
  }
  if (control.locked || player_.maskSlip || (peaceful(room_->id) && !riderArmed()) || sceneHold().noCombat) return;
  if (!takeGirl(input) && !answerTelephone(input) && !takeLastGun(input)) stepCombat(input);
}

bool WalkSession::stepOpponents() {
  strikeJanitors();
  auto hit = sceneHold().enemiesWait ? std::nullopt : stepEnemies(*room_, player_.position, state_, score_, !player_.invulnerable);
  if (const auto blow = stepProducer(); !hit) hit = blow;
  if (const auto blow = stepBiker(); !hit) hit = blow;
  stepOfficeWorkers();
  if (const auto blow = stepIntruder(); !hit) hit = blow;
  stepClubOwner();
  updateTrain();
  if (!hit || player_.invulnerable) return true;
  die(*hit);
  return false;
}

bool WalkSession::stepCamera(const Control& control) {
  const auto& input = control.input;
  const auto hold = sceneHold();
  // objPVomit replaces the player, so nothing moves the camera. The end of the dream holds it as well.
  if (hold.cameraStops) return false;

  view_.away = followPhoto() || followIntruder() || followCleaner();
  // Words take the biker out of the room as well.
  const bool viewStands = room_->rider && !hold.viewReturns && (hold.viewStands || control.listening);
  if (view_.away || viewStands) return false;

  // Use the GMX camera's look-ahead distance and per-step easing.
  // Looking further moves the view to the mouse, also while the aim is locked.
  const auto lookAhead = input.lookFurther && input.look ? viewReach() * *input.look : 24.0F * directionVector(player_.facing);
  const auto roomCenter = glm::vec2(room_->scenery.camera.width, room_->scenery.camera.height) * 0.5F;
  const auto panelFraming = glm::vec2(88, 0);
  const auto speaker = control.listening || hold.showsSpeaker ? speakerPosition() : std::nullopt;
  const bool framed = hold.subject || speaker;
  const auto subject = hold.subject ? *hold.subject : framed ? *speaker : player_.position;
  const auto offset = subject - (framed ? roomCenter - panelFraming : roomCenter);
  // objPlayerMouseHouse pans to the visible train or to the speaker, with an 88-pixel horizontal framing offset.
  // Nothing leads the view in peaceful rooms and in scenes, so the mouse does not move it there. In the source it still did
  // in two talks of the biker at the telephone company.
  const bool scene = control.onlyLooks || (peaceful(room_->id) && !room_->rider) || hold.centered;
  const bool centered = (player_.shield || scene) && !input.lookFurther;
  const auto target = framed ? subject - offset * 0.2F + panelFraming : centered ? player_.position - offset * 0.2F : player_.position + lookAhead;
  view_.away = framed;
  if (!framed && hold.viewFixed) {
    // objDumpster and objMaskMenu center the player with a slight bias towards the room center.
    view_.cursorLean = offset * -0.2F;
    view_.camera.center = player_.position + view_.cursorLean;
  } else {
    leanCursor(!framed && centered ? offset * -0.2F : glm::vec2(0));
    view_.camera.center = glm::mix(view_.camera.center, target, 0.1F);
  }
  view_.camera.angle = glm::length(offset) * std::sin(2 * std::atan2(offset.y, offset.x)) / 160;
  return true;
}

void WalkSession::centerCamera() {
  const auto offset = player_.position - glm::vec2(room_->scenery.camera.width, room_->scenery.camera.height) * 0.5F;
  view_.camera.center = glm::mix(view_.camera.center, player_.position - offset * 0.2F, 0.1F);
  leanCursor(offset * -0.2F);
  view_.camera.angle = glm::length(offset) * std::sin(2 * std::atan2(offset.y, offset.x)) / 160;
}

void WalkSession::dieOfBite(const EnemyHit& hit) {
  auto& random = state_.random;
  const auto between = [&](f32 minimum, f32 maximum) { return std::uniform_real_distribution<f32>(minimum, maximum)(random); };
  const auto direction = directionOf(player_.position - hit.attacker);
  if (player_.shield) {
    // The enemy in the arms only falls down again.
    auto& body = state_.enemies[player_.shield->enemy];
    dropShield(EnemySprite::BackBlunt, 0, player_.facing, between(2, 3));
    body.corpse.reset();
    body.knockedOut = true;
    body.frame = 1;
    body.recovery = between(100, 220);
  }
  fall(5, 0, direction, between(2.5F, 3.5F), 1);
  if (player_.inventory.weapon != WeaponKind::None) {
    const auto dropDirection = direction + between(-25, 25);
    state_.weapons.push_back(spawnWeaponDrop(player_.inventory.weapon, player_.position, dropDirection, between(2, 3), player_.inventory.ammo, random));
    player_.inventory = {};
  }
  spillBlood(state_.effects, player_.position, direction);
  if (player_.masked) dropMask(state_.effects, player_.position, direction, player_.mask);
  else if (room_->rider) dropHelmet(state_.effects, player_.position, direction);
  state_.sounds.push_back(Sound::DogBite);
  auto& dog = state_.enemies[*hit.dog];
  dog.mode = EnemyMode::Eat;
  dog.path.clear();
  dog.speed = 0;
  dog.frame = 0;
  dog.recovery = 1;
}

void WalkSession::feedDogs() {
  for (auto& dog : state_.enemies) {
    if (dog.mode != EnemyMode::Eat || dog.recovery == 0) continue;
    dog.direction = player_.death->direction;
    dog.position = player_.position + 2.0F * directionVector(dog.direction);
    if (player_.death->speed > 0) continue;
    dog.recovery = 0;
    state_.sounds.insert(state_.sounds.end(), {Sound::Bones, Sound::DogTear, Sound::Hit});
  }
}

void WalkSession::die(const EnemyHit& hit) {
  if (hit.dog) {
    dieOfBite(hit);
    return;
  }
  // scrPlayerDieMelee uses a cut frame for knives, or a front/back blunt frame for other melee weapons.
  const bool cut = hit.weapon == WeaponKind::Knife;
  const auto sprite = cut ? usize{2} :
      (std::uniform_int_distribution<i32>(0, 2)(state_.random) == 2 ? usize{1} : usize{0});
  const auto frame = cut ? std::uniform_int_distribution<i32>(2, 4)(state_.random)
                         : std::uniform_int_distribution<i32>(4, 14)(state_.random);
  const auto delta = player_.position - hit.attacker;
  const auto direction = directionOf(delta);
  const auto speed = std::uniform_real_distribution<f32>(1.5F, 2.5F)(state_.random);
  const auto side = std::uniform_int_distribution<i32>(0, 1)(state_.random) == 0 ? -1.0F : 1.0F;
  if (player_.shield) {
    // The enemy in the arms falls with the player.
    const auto turn = std::uniform_real_distribution<f32>(-8, 8)(state_.random);
    dropShield(EnemySprite::BackBlunt, std::uniform_int_distribution<i32>(4, 9)(state_.random), direction + turn, speed);
  }
  fall(sprite, static_cast<usize>(frame), direction, speed, side);
  if (player_.inventory.weapon != WeaponKind::None) {
    // scrPlayerDieMelee releases the held weapon at the player, in the direction of the hit.
    const auto dropDirection = direction + std::uniform_real_distribution<f32>(-25, 25)(state_.random);
    const auto dropSpeed = std::uniform_real_distribution<f32>(2, 3)(state_.random);
    state_.weapons.push_back(spawnWeaponDrop(player_.inventory.weapon, player_.position, dropDirection, dropSpeed,
                                             player_.inventory.ammo, state_.random));
    player_.inventory = {};
  }
  spillBlood(state_.effects, player_.position, direction);
  if (player_.masked) dropMask(state_.effects, player_.position, direction, player_.mask);
  else if (room_->rider && !cut) dropHelmet(state_.effects, player_.position, direction);
  shakeCamera(state_.effects, 10);
  state_.sounds.push_back(cut ? Sound::Cut : Sound::Hit);
}

void WalkSession::fall(usize sprite, usize frame, f32 direction, f32 speed, f32 scaleY) {
  player_.lock.reset();
  player_.death = Player::Death{sprite, frame % room_->deathFrames[sprite].size(), direction, speed, scaleY};
  if (player_.execution) {
    state_.enemies[player_.execution->target].executing = false;
    player_.execution.reset();
  }
  player_.attacking = false;
  player_.velocity = {0, 0};
}

void WalkSession::takeBullets(const BulletHit& hit) {
  shakeCamera(state_.effects, 10);
  spillBlood(state_.effects, player_.position, hit.direction, {.sprays = 2 * hit.bullets, .drops = 1 + hit.bullets / 2, .clouds = hit.bullets});
  // Everybody else survives one single bullet every other time. Rufus always does.
  const bool earl = player_.masked && player_.mask == earlMask;
  const bool rufus = player_.masked && player_.mask == rufusMask;
  const bool survives = earl ? player_.wounds < Player::maxWounds : player_.wounds == 0 && (rufus || std::uniform_int_distribution<i32>(0, 1)(state_.random) == 0);
  if (hit.bullets == 1 && survives) {
    ++player_.wounds;
    return;
  }
  // The frame, the speed and the side come from objPlayerMouse and objPlayerDead. The gun is gone with the player.
  const auto frame = std::uniform_int_distribution<usize>(1, 4)(state_.random);
  const auto speed = std::uniform_real_distribution<f32>(1.5F, 2.5F)(state_.random) + static_cast<f32>(hit.bullets) * 0.15F;
  const auto side = std::uniform_int_distribution<i32>(0, 1)(state_.random) == 0 ? -1.0F : 1.0F;
  fall(hit.bullets > 1 ? 3 : 4, frame, hit.direction, speed, side);
  player_.death->shot = true;
  player_.inventory = {};
  if (player_.masked) dropMask(state_.effects, player_.position, hit.direction, player_.mask);
  if (state_.murder) {
    // He falls like this in the dream, too.
    player_.death->sprite = 4;
    player_.death->frame = 0;
  }
}

void WalkSession::stepDead() {
  // objPlayerDead comes to rest with friction 0.1. The camera stops tracking the destroyed player.
  auto& corpse = *player_.death;
  if (corpse.speed == 0) return;
  const auto delta = corpse.speed * directionVector(corpse.direction);
  if (placeFree(player_.position + delta)) {
    player_.position += delta;
    corpse.speed = std::max(0.0F, corpse.speed - 0.1F);
  } else {
    corpse.speed = 0;
  }
  if (corpse.speed > 0 || !corpse.shot) return;
  const auto pools = std::uniform_int_distribution<i32>(2, 3)(state_.random);
  const auto distance = std::uniform_real_distribution<f32>(0, 24)(state_.random);
  for (i32 index = 0; index < pools; ++index) {
    const glm::vec2 offset{std::uniform_real_distribution<f32>(-2, 2)(state_.random), std::uniform_real_distribution<f32>(-2, 2)(state_.random)};
    addBloodPool(state_.effects, player_.position + distance * directionVector(corpse.direction) + offset);
  }
}

usize WalkSession::remainingEnemies(const WalkRoomState& state) {
  // objTransitioner counts idle and knocked-out enemies, including objESubwayStatic.
  return static_cast<usize>(std::ranges::count_if(state.enemies, [](const EnemyState& enemy) {
    return enemy.active && !enemy.corpse;
  }));
}

bool WalkSession::stairsOpen() const {
  // The police drive the player out of the den, whoever is left there. In the source the stairs also open when everybody
  // is dead before the police come. Then the player stood in front of a closed car and did not know why.
  if (room_->id == RoomId::DenFloor) return !state_.raid->officers.empty();
  return !room_->stairs.empty() && !state_.train && !state_.producer && (!state_.owner || state_.owner->phase == ClubOwnerPhase::Dead) && remainingEnemies() == 0;
}

std::span<const Stairway> WalkSession::blockedStairs() const {
  return stairsOpen() ? std::span<const Stairway>{} : room_->stairs;
}

std::optional<usize> WalkSession::stairsContact() const {
  if (dead() || executing() || player_.shield || !stairsOpen()) return std::nullopt;
  const auto shape = collisionShape(room_->playerMask, player_.position);
  for (usize index = 0; index < room_->stairs.size(); ++index) {
    if (overlaps(shape, room_->stairs[index].trigger)) return index;
  }
  return std::nullopt;
}

bool WalkSession::wrongWay(const Stairway& stairs) const {
  const auto destination = roomIdOf(stairs.destination);
  // In a house with several floors a gray arrow marks the way back.
  if (inCondo(room_->id) || inDen(room_->id) || inMafiaClub(room_->id)) return destination < room_->id != missionDone();
  const auto& chapter = chapterInfo(chapterOf(room_->id));
  if (chapter.floors.empty()) return state_.stairsUsed;
  // Nothing is left to do behind these stairs.
  const auto idle = [&](const Stairway& way) {
    const auto floor = roomIdOf(way.destination);
    return missionDone() ? floor != chapter.mission : std::ranges::contains(state_.clearedFloors, floor);
  };
  if (!idle(stairs)) return false;
  // If that is true for all stairs, the way leads through one of those floors. Only the player at his car has arrived.
  return (missionDone() && room_->id == chapter.mission) || !std::ranges::all_of(room_->stairs, idle);
}

void WalkSession::stepStairs() {
  // Nothing hits a player who is on his way out. In the source the police can still shoot him while the picture fades,
  // and then the next room has no player.
  const bool trial = std::exchange(player_.invulnerable, true);
  if (climb_ || ride_) {
    step({});
  } else {
    // The persistent GMX player walks along addy * 3 while the room fades out.
    const auto direction = stairway().direction;
    player_.velocity = direction * 3.0F;
    step({reversed() ? -direction : direction});
  }
  player_.invulnerable = trial;
}

void WalkSession::appendRoomDraws(std::vector<SpriteDraw>& draws, bool leaving) const {
  appendEffectDraws(state_.effects, room_->effectArt, draws);
  appendDecorationDraws(draws);
  appendBriefcaseDraws(draws);
  appendTrainDraws(draws);
  appendCarDraws(draws);
  appendDumpsterDraws(draws);
  appendStoryDraws(draws);
  appendHomeDraws(draws);
  appendProducerDraws(draws);
  appendBombDraws(draws);
  appendHatchDraws(draws);
  appendElevatorDraws(draws);
  appendHotelDraws(draws);
  appendTelephoneDraws(draws);
  appendBikerDraws(draws);
  appendDanceFloorDraws(draws);
  appendDelusionDraws(draws);
  appendRaidDraws(draws);
  if (room_->steam) appendSteam(draws, *room_->steam, state_.effects.ticks);
  appendVanDraws(draws);
  appendClubOwnerDraws(draws);
  appendStationDraws(draws);
  appendWardrobeDraws(draws);
  appendHallDraws(draws);
  appendBalconyDraws(draws);
  appendRiderSceneDraws(draws);
  appendPhoneRaidDraws(draws);
  appendJanitorDraws(draws);
  appendShopDraws(draws);
  appendDeadTableDraws(draws);
  appendHomecomingDraws(draws);
  appendHospitalDraws(draws);
  // The arrows of a flat are hidden, but the dressed player has to know that he can go now.
  const bool dressed = room_->wardrobe && room_->wardrobe->hasClothes() && player_.inventory.order;
  if (dead() || leaving || !stairsOpen() || (peaceful(room_->id) && !dressed)) return;
  for (const auto& stairs : room_->stairs) {
    const bool sideways = stairs.direction.x != 0;
    const auto phase = glm::radians(arrowPhase_);
    if (wrongWay(stairs)) {
      auto arrow = stairs.usedArrow[static_cast<usize>(state_.effects.ticks / 2) % stairs.usedArrow.size()];
      const auto shift = 4.0F * std::cos(phase);
      arrow.position += sideways ? glm::vec2(shift, 0) : glm::vec2(0, shift);
      draws.push_back(std::move(arrow));
    } else {
      auto arrow = stairs.arrow;
      arrow.position += sideways ? glm::vec2(3.0F * std::cos(phase), 0) : glm::vec2(0, -3.0F * std::sin(phase));
      draws.push_back(std::move(arrow));
    }
  }
}

void WalkSession::appendDecorationDraws(std::vector<SpriteDraw>& draws) const {
  if (room_->token && !state_.letterTaken) {
    const auto& frames = room_->token->frames;
    const bool noticed = glm::distance(player_.position, frames.front().position) < 32 || (player_.masked && player_.mask == rasmusMask);
    const auto ticks = state_.effects.ticks;
    auto pose = frames[noticed ? static_cast<usize>(ticks) % frames.size() : 0];
    if (noticed) pose.position.y += std::abs(1.5F * std::cos(glm::radians(static_cast<f32>(ticks) * 4)));
    draws.push_back(std::move(pose));
  }
  for (const auto& find : room_->hiddenMasks) {
    if (find.body) draws.push_back(*find.body);
    if (state_.masksTaken.test(static_cast<usize>(find.mask))) continue;
    const bool noticed = glm::distance(player_.position, find.head.position) < 24 || (player_.masked && player_.mask == rasmusMask);
    if (noticed) appendFloating(draws, find.head, static_cast<f32>(state_.effects.ticks) * 4);
    else draws.push_back(find.head);
  }
  for (usize index = 0; index < room_->glass.size(); ++index) {
    const auto& panel = room_->glass[index];
    if (state_.van && state_.van->crushed[index]) {
      auto remains = panel.bounds.upright() ? room_->van->crushedUprightGlass : room_->van->crushedGlass;
      remains.position = panel.intact.position;
      draws.push_back(std::move(remains));
      continue;
    }
    if (!state_.brokenGlass[index]) {
      auto shade = panel.intact;
      shade.position += panel.bounds.upright() ? glm::vec2(3, 0) : glm::vec2(0, 3);
      shade.color = 0x80000000;
      draws.push_back(std::move(shade));
    }
    draws.push_back(state_.brokenGlass[index] ? panel.broken : panel.intact);
  }
  for (usize index = 0; index < room_->aquariums.size(); ++index) {
    const auto& tank = room_->aquariums[index];
    const auto& burst = state_.aquariumBursts[index];
    const auto frameAt = [](const std::vector<SpriteDraw>& frames, i32 steps) {
      return frames[std::min(static_cast<usize>(steps / 5), frames.size() - 1)];
    };
    if (burst) {
      draws.push_back(frameAt(tank.water, *burst));
      draws.push_back(frameAt(tank.broken, *burst));
    } else {
      draws.push_back(tank.intact[static_cast<usize>(state_.effects.ticks / 5) % tank.intact.size()]);
    }
  }
  for (const auto& bullet : state_.bullets) {
    auto pose = room_->bullet[static_cast<usize>(state_.effects.ticks / 2) % room_->bullet.size()];
    pose.position = bullet.position;
    pose.rotation = bullet.direction;
    draws.push_back(std::move(pose));
  }
  for (const auto& drop : state_.water) {
    auto pose = room_->water[drop.frame % room_->water.size()];
    pose.position = drop.position;
    pose.rotation = drop.direction;
    pose.color = 0xffffff00; // Aqua.
    draws.push_back(std::move(pose));
  }
  for (const auto& decoration : room_->decorations) {
    if (!shown(decoration.scene, state_)) continue;
    const auto length = static_cast<f32>(decoration.frames.size());
    auto frame = decoration.firstFrame + decoration.frameSpeed * static_cast<f32>(state_.effects.ticks);
    if (decoration.pause > 0) frame = std::max(0.0F, std::fmod(frame, length + decoration.pause * decoration.frameSpeed) - decoration.pause * decoration.frameSpeed);
    auto pose = decoration.frames[static_cast<usize>(frame) % decoration.frames.size()];
    if (const auto& drift = decoration.drift) {
      // The way there and back along each side of the area.
      const auto glide = [&](f32 start, f32 velocity, f32 low, f32 high) {
        const auto length = high - low;
        const auto way = std::fmod(start - low + velocity * static_cast<f32>(state_.effects.ticks), 2 * length);
        const auto passed = way < 0 ? way + 2 * length : way;
        return low + (passed < length ? passed : 2 * length - passed);
      };
      pose.position = {glide(pose.position.x, drift->velocity.x, drift->area.left, drift->area.right),
                       glide(pose.position.y, drift->velocity.y, drift->area.top, drift->area.bottom)};
      pose.rotation -= std::abs(drift->velocity.x) * static_cast<f32>(state_.effects.ticks);
    }
    if (decoration.tour) pose.rotation += cameraTurn(state_.effects.ticks + *decoration.tour);
    if (decoration.shadow) {
      auto shade = pose;
      shade.position += *decoration.shadow;
      shade.color = 0x80000000;
      draws.push_back(std::move(shade));
    }
    draws.push_back(pose);
  }
}

void WalkSession::appendLight(std::vector<SpriteDraw>& draws, glm::vec2 position, i32 depth, usize source, f32 flash) const {
  // Standing characters draw a faint circle of 48+random(6) pixels around them in every step.
  auto random = std::minstd_rand(static_cast<u32>(state_.effects.ticks) * 31U + static_cast<u32>(source) * 1'009U + 1);
  random.discard(2);
  const auto radius = std::uniform_real_distribution<f32>(48, 54)(random) + flash;
  constexpr auto size = static_cast<f32>(lightTextureSize);
  const auto level = static_cast<u32>(30 + 2 * flash);
  draws.push_back({.texture = lightTexture, .position = position, .origin = glm::vec2(size * 0.5F),
                   .scale = glm::vec2(radius * 2 / size), .color = 0xff000000 | level * 0x010101, .depth = depth});
}

void WalkSession::appendBackgroundDraws(std::vector<SpriteDraw>& draws, glm::vec2 viewSize) const {
  if (!room_->gradient) return;
  // objBackgroundColor fades from a pulsing pink, blue and red at the top of the view to black at the bottom.
  const auto& effects = state_.effects;
  const auto phase = static_cast<f32>(effects.ticks) * 0.25F;
  const auto sine = [](f32 degrees) { return std::sin(glm::radians(degrees)); };
  constexpr glm::vec3 pink{1, 0, 1}, aqua{0, 1, 1}, red{1, 0, 0}, maroon{0.5F, 0, 0}, yellow{1, 1, 0}, orange{1, 160.0F / 255, 64.0F / 255};
  const auto hue = glm::mix(glm::mix(pink, aqua, 0.5F + 0.5F * sine(phase * 3.12F + 90)), red, 0.125F - 0.125F * sine(phase * 1.73F));
  const auto pack = [](glm::vec3 rgb) {
    const auto channel = [](f32 value) { return static_cast<u32>(std::lround(std::clamp(value, 0.0F, 1.0F) * 255)); };
    return 0xff000000U | channel(rgb.r) | (channel(rgb.g) << 8) | (channel(rgb.b) << 16);
  };
  // The rectangle extends past the view because the camera tilts.
  const auto size = viewSize * 1.25F;
  const auto fill = [&](const std::filesystem::path& texture, glm::vec3 top, glm::vec3 bottom) {
    draws.push_back({.texture = texture, .source = {0, 0, 1, 1}, .position = view_.camera.center - size * 0.5F, .scale = size,
                     .color = pack(top), .gradient = Gradient{pack(bottom), false}});
  };
  // objBackgroundColorClear, behind the hospital: pale yellow, pink and blue. The colors come back when the player has his own clothes again.
  if (wearsGown() || (room_->brightGradient && !room_->wardrobe) || (state_.coma && state_.coma->patient())) {
    constexpr glm::vec3 white{1, 1, 1};
    const auto tint = glm::mix(glm::mix(yellow, pink, 0.5F + 0.5F * sine(phase * 3.12F + 90)), aqua, 0.125F - 0.125F * sine(phase * 1.73F));
    fill(solidTexture, glm::mix(white, tint, 0.75F - 0.25F * sine(phase * 1.73F)), glm::mix(white, yellow, 0.5F + 0.5F * sine(phase * 2.1245F + 90)));
    return;
  }
  fill(solidTexture, hue * (0.75F - 0.25F * sine(phase * 1.73F)), glm::vec3(0));
  if (effects.flash == 0) return;
  const auto fade = std::fmod(static_cast<f32>(effects.flash) * 0.25F, 1.0F);
  fill(additiveTexture, (effects.comboFlash ? yellow : red) * (1 - fade), (effects.comboFlash ? orange : maroon) * (1 - fade));
}

void WalkSession::appendEnemyDraws(std::vector<SpriteDraw>& draws) const {
  const auto appendWithShadow = [&](SpriteDraw pose) {
    auto shadow = pose;
    shadow.position += glm::vec2(1, 1);
    shadow.color = 0x80000000;
    draws.push_back(std::move(shadow));
    draws.push_back(std::move(pose));
  };
  const auto& assets = room_->enemyAssets;
  for (const auto& enemy : state_.enemies) {
    if (!enemy.active || enemy.executing) continue;
    const auto& art = assets.art(enemy.sprite());
    const bool guest = isGuest(enemy.kind) || enemy.kind == EnemyKind::Chief;
    const bool glows = enemy.mode != EnemyMode::Eat && enemy.mode != EnemyMode::Surrender && enemy.kind != EnemyKind::Waiter && !guest;
    if (!enemy.corpse && !enemy.knockedOut && glows) {
      appendLight(draws, enemy.position, art.frames.front().depth, static_cast<usize>(&enemy - state_.enemies.data()) + 1, enemy.light);
    }
    if (art.legs) {
      const auto& legFrames = enemy.kind == EnemyKind::Briefcase ? room_->legs :
                              enemy.kind == EnemyKind::Hobo ? assets.hoboLegs :
                              enemy.kind == EnemyKind::Waiter ? assets.waiterLegs :
                              enemy.kind == EnemyKind::Brute ? assets.bruteLegs :
                              enemy.police ? assets.policeLegs : assets.legs;
      const auto index = static_cast<usize>(enemy.frame * 2) % legFrames.size();
      auto legs = legFrames[index];
      legs.position = enemy.position;
      legs.rotation = enemy.direction;
      legs.scale.y = enemy.scaleY;
      legs.depth = art.frames.front().depth;
      appendWithShadow(std::move(legs));
    }
    if (enemy.sprite() == EnemySprite::KneelAim) {
      auto legs = assets.kneelingLegs.front();
      legs.position = enemy.position;
      legs.rotation = enemy.direction;
      appendWithShadow(std::move(legs));
    }
    if (enemy.kind == EnemyKind::Drinking && !enemy.corpse && !enemy.knockedOut) {
      auto legs = assets.drinkingLegs.front();
      legs.position = enemy.position;
      legs.rotation = enemy.direction;
      appendWithShadow(std::move(legs));
    }
    auto body = art.frames[static_cast<usize>(enemy.frame) % art.frames.size()];
    body.position = enemy.position;
    if (enemy.recoil > 0) {
      auto random = std::minstd_rand(static_cast<u32>(state_.effects.ticks) * 31U + 7);
      random.discard(2);
      std::uniform_real_distribution<f32> kick(-enemy.recoil, -enemy.recoil * 0.5F);
      body.position += glm::vec2(kick(random), kick(random));
    }
    body.rotation = enemy.direction;
    body.scale.y = enemy.scaleY;
    if (guest) draws.push_back(std::move(body));
    else appendWithShadow(std::move(body));
    if (enemy.kind == EnemyKind::Hobo && enemy.knockedOut) {
      auto arrow = room_->dumpster->arrow;
      arrow.position = enemy.position - glm::vec2(0, 8 - 3 * std::cos(glm::radians(arrowPhase_)));
      arrow.depth = art.frames.front().depth;
      draws.push_back(std::move(arrow));
    }
  }
  for (const auto& weapon : state_.weapons) {
    auto pose = assets.weapons.at(static_cast<usize>(weapon.kind));
    pose.position = weapon.position;
    pose.rotation = weapon.angle;
    pose.scale.y = weapon.scaleY;
    if (weapon.speed > 0) {
      appendWithShadow(std::move(pose));
      continue;
    }
    // objWeapon floats over its shadow. Each one starts at its own point of the wave.
    pose.depth = weapon.depth;
    appendTreasure(draws, std::move(pose), static_cast<f32>(state_.effects.ticks) * 4 + weapon.angle);
  }
  if (player_.death && !player_.death->burning) {
    auto pose = room_->deathFrames[player_.death->sprite][player_.death->frame];
    pose.position = player_.position;
    pose.rotation = player_.death->direction;
    pose.scale.y = player_.death->scaleY;
    appendWithShadow(std::move(pose));
  }
}

void WalkSession::dateHolds(SceneHold& hold) const {
  if (dateSteps_ && *dateSteps_ < dateHold) hold.locked = true;
}

bool WalkSession::waitForDate() {
  if (dateSteps_ && ++*dateSteps_ >= dateHold + dateFadeSteps) dateSteps_.reset();
  return dateSteps_ && *dateSteps_ < dateHold;
}

std::optional<f32> WalkSession::dateFade() const {
  if (!dateSteps_) return std::nullopt;
  return 1 - std::clamp(static_cast<f32>(*dateSteps_ - dateHold) / dateFadeSteps, 0.0F, 1.0F);
}

void WalkSession::appendDateDraws(std::vector<SpriteDraw>& draws, glm::vec2 viewSize) const {
  if (!dateSteps_) return;
  const auto steps = static_cast<f32>(*dateSteps_);
  const auto alpha = std::min(steps / 60, 0.5F - 0.5F * std::cos(*dateFade() * glm::pi<f32>()));
  const std::array<std::string_view, 2> lines{chapterText(chapterOf(room_->id)).date, texts().city};
  const auto& font = room_->hudArt.title;
  for (usize index = 0; index < lines.size(); ++index) {
    const auto y = viewSize.y * 0.5F + (static_cast<f32>(index) - 0.5F) * lineHeight(font);
    const auto line = [&](f32 offset, u32 level) {
      const auto color = (static_cast<u32>(std::lround(alpha * 255)) << 24) | level * 0x010101;
      appendText(draws, font, lines[index], {.anchor = {viewSize.x * 0.5F + offset, y + offset}, .alignment = {0.5F, 0.5F}}, color);
    };
    line(1, 0x80);
    line(0, 0xff);
  }
}

}
