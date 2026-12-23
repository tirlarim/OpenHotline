#include "RoomSession.hpp"
#include "Angles.hpp"
#include "EnemyRules.hpp"
#include "PlayerCombat.hpp"
#include "PlayerMovement.hpp"
#include "errors/RuntimeError.hpp"
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include <algorithm>
#include <cmath>
#include <utility>

namespace oh {
RoomSession::RoomSession(const Room& room, glm::vec2 spawn, std::optional<RoomState> saved,
                         PlayerInventory inventory, f32 facing, MissionScore score, u32 seed)
    : room_(&room), player_{.position = spawn, .facing = facing, .inventory = inventory}, view_{.camera = {spawn}}, score_(std::move(score)) {
  if (saved) {
    state_ = std::move(*saved);
    // A saved floor must not repeat what was heard when the player left it.
    state_.sounds.clear();
    state_.checkpoint = false;
    state_.clearedFloors.clear();
    for (auto& elevator : state_.elevators) elevator.wait = ElevatorState::arrivalWait;
    // Some rooms get more enemies later, but nobody leaves the list.
    if (state_.elevators.size() != room.elevators.size() || state_.doors.size() != room.doors.size() || state_.scenes.size() != room.scenes.size() ||
        state_.enemies.size() < room.enemies.size()) {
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
    state_.crushedGlass.resize(room.glass.size());
    state_.aquariumBursts.resize(room.aquariums.size());
    state_.elevators.resize(room.elevators.size());
    if (room.danceFloor) state_.spotlights = startSpotlights(*room.danceFloor, state_.effects.random);
    state_.banners.resize(room.banners.size(), 3);
    if (room.id == RoomId::Tutorial || peaceful(room.id)) state_.story = StoryState{.lights = std::vector<LightState>(room.lights.size())};
    for (const auto& art : room.scenes) state_.scenes.push_back(art->start(state_));
    // Some scenes change the walls from the beginning.
    RoomShape shape;
    for (const auto& scene : state_.scenes) scene->reshape(shape);
    if (!shape.opened.empty() || !shape.closed.empty()) room.updateGeometry(state_);
  }
  if (room.rider) {
    player_.masked = false;
    // He takes his helmet off at home.
    bareheaded_ = atHome(room.id) || inHomeHall(room.id);
  }
  hud_ = Hud(score_.points());
  wasClear_ = stageClear();
}

const Settings& RoomSession::defaultSettings() {
  static const Settings settings;
  return settings;
}

void RoomSession::step(const PlayerInput& requested) {
  auto input = requested;
  if (stepProbe) stepProbe->before(*this, input);
  touch_ = input.assist;
  pad_ = input.pad;
  state_.sounds.clear();
  state_.checkpoint = false;
  if (state_.mercy > 0) --state_.mercy;
  stepEffects(state_.effects, room_->effectArt);
  if (std::ranges::any_of(state_.effects.stains, [](const Effect& stain) { return stain.speed > 0; })) {
    stopPieces({*room_, room_->geometry(state_), state_.doors}, state_.effects);
  }
  if (room_->danceFloor) stepSpotlights(*room_->danceFloor, state_.spotlights, state_.effects.random);
  if (state_.noise > 0) --state_.noise;
  if (rewinding()) state_.startNoise(talk_.rewind);
  if (trainPasses(state_.effects)) state_.sounds.push_back(Sound::Train);
  stepWorld(input);
  for (const auto& [points, position] : score_.takeAwards()) hud_.addPoints(points, position - glm::vec2(0, 12));
  if (const auto combo = score_.advanceCombo(comboTick(player_, sceneHold().picture.lit)); combo > 1) {
    flashBackground(state_.effects, 10 + combo * 5, true);
    if (!dead()) hud_.addCombo(combo, MissionScore::comboPoints(combo), player_.position - glm::vec2(0, 32));
  }
  stepHud();
  if (stepProbe) stepProbe->after(*this);
}

Ground RoomSession::ground() const { return {*room_, state_, talk_.conversation.has_value()}; }

PlayerWorld RoomSession::world() { return {*room_, state_, score_, hud_, talk_.conversation.has_value()}; }

SceneFacts RoomSession::sceneFacts() const { return {*room_, state_, player_, view_, talk_}; }

SceneWorld RoomSession::sceneWorld(const PlayerInput& input) { return {*room_, state_, player_, view_, score_, hud_, talk_, date_, ride_, input, blow_, script_}; }

bool RoomSession::stepScenesAt(SceneStage stage, const PlayerInput& input) {
  const auto world = sceneWorld(input);
  return std::ranges::any_of(state_.scenes, [&](auto& scene) { return scene->step(stage, world) == Turn::Taken; });
}

SceneHold RoomSession::sceneHold() const {
  SceneHold hold;
  const auto facts = sceneFacts();
  for (const auto& scene : state_.scenes) scene->hold(hold, facts);
  maskMenuHolds(hold);
  dateHolds(hold);
  storyHolds(hold);
  riderHolds(hold);
  carHolds(hold);
  return hold;
}

void RoomSession::forgive() {
  // Without this somebody who stands in front of the player would find him again before he can move.
  constexpr i32 mercy = 60;
  state_.mercy = mercy;
  date_.clear();
}

void RoomSession::stepWorld(const PlayerInput& input) {
  stepGunfire();
  // Nobody is left in the room when the player drives away.
  if (stepScenesAt(SceneStage::Opening, input) || stepDeparture()) return;
  if (stepSurroundings(input)) return;
  if (stepFixtures(input)) return;
  if (player_.death) {
    stepAfterDeath(input);
    return;
  }

  stepMask(input);
  fillEnemyGuns(player_, state_);
  stepHelmet();
  // The click that ends the conversation belongs to it, so the player stays locked for that step.
  const bool listening = talking();
  const bool rewound = rewinding();
  stepScenes(input);
  auto control = takeControl(input, listening);
  // Behind the noise nobody speaks, so the view has nobody to turn to.
  if (rewound) control.listening = false;
  stepLock(player_, view_, *room_, state_, control.input);
  view_.assist = control.input.assist && !player_.lock ? assistTarget(player_, view_, *room_, state_) : std::nullopt;
  stepWalk(control);
  if (input.look) view_.crosshair = player_.position + *aimOffset(player_, view_, state_, input.look);
  turnPlayer(control);
  stepActions(control);
  if (!stepOpponents(input)) return;
  // The click that ends the words of somebody starts nothing else.
  stepScenesAt(SceneStage::Finale, listening ? PlayerInput{} : input);
  if (!dead() && stepCamera(control)) stepParkedCar();
}

void RoomSession::stepGunfire() {
  for (auto& burst : state_.aquariumBursts) {
    if (burst) ++*burst;
  }
  if (player_.muzzleLight > 3) player_.muzzleLight -= 3;
  else player_.muzzleLight = 0;
  // Bullets pass a player who executes somebody, as in the project of version 1.1. The conversion to GameMaker Studio lets
  // them hit him while he uses his fists or a blunt weapon, which is a mistake.
  const auto hold = sceneHold();
  const bool exposed = (!player_.invulnerable || hold.player.mortal) && !executing() && !hold.player.safe;
  const auto place = player_.death ? std::nullopt : std::optional(player_.position);
  if (const auto hit = stepBullets(*room_, place, state_, score_, exposed)) {
    if (player_.shield) takeBulletsWithShield(player_, world(), *hit);
    else takeBullets(player_, world(), *hit);
  }
  stepWater(*room_, state_);
  steamPots(player_, state_);
  for (usize index = 0; index < state_.doors.size(); ++index) {
    state_.doors[index].step(room_->doors[index], room_->furniture);
  }
}

bool RoomSession::stepSurroundings(const PlayerInput& input) {
  stepBriefcase();
  if (stairsOpen() || !room_->enemyAssets.hoboLegs.empty()) arrowPhase_ = std::fmod(arrowPhase_ + 8.0F, 360.0F);
  if (stepScenesAt(SceneStage::Surroundings, input)) return true;
  watchExits(player_, *room_, state_);
  return false;
}

bool RoomSession::stepFixtures(const PlayerInput& input) {
  stepElevators();
  stepKnives();
  stepBanners();
  return stepScenesAt(SceneStage::Fixtures, input);
}

void RoomSession::stepAfterDeath(const PlayerInput& input) {
  slideBody(player_, world());
  feedDogs(player_, state_);
  stepEnemies(*room_, std::nullopt, state_, score_);
  stepScenesAt(SceneStage::Finale, {});
  stepScenesAt(SceneStage::Opponents, input);
}

void RoomSession::stepScenes(const PlayerInput& input) {
  talk_.step(player_, input);
  stepLights();
  if (!storyOver()) stepScenesAt(SceneStage::Talks, input);
  date_.step();
}

RoomSession::Control RoomSession::takeControl(const PlayerInput& requested, bool listening) {
  auto hold = sceneHold().player;
  if (listening) hold.limitTo(PlayerControl::Look);
  const bool locked = hold.control != PlayerControl::Full;
  // The player looks around during the menu and the conversation but does nothing else. A finger there only points at the
  // words or taps to go on, so on a touch screen he stays as he stands.
  const bool onlyLooks = hold.control == PlayerControl::Look;
  const auto look = requested.assist ? std::nullopt : requested.look;
  auto input = onlyLooks ? PlayerInput{.look = look} : locked ? PlayerInput{} : requested;
  if (player_.reversed()) input.movement = -input.movement;
  if (locked) {
    player_.velocity = {0, 0};
    player_.attacking = false;
    player_.secondaryHold = 0;
  }
  // The source forgets to move the crosshair of George with the view.
  reachFurther(view_, requested.lookFurther ? player_.viewReach() + 0.8F : 1.0F);
  const auto direction = glm::length(input.movement) > 1 ? glm::normalize(input.movement) : input.movement;
  return {.input = input, .direction = direction, .locked = locked, .onlyLooks = onlyLooks, .listening = listening};
}

void RoomSession::stepWalk(const Control& control) {
  const auto hold = sceneHold();
  // scrPlayerMoveKeyboard slows him down on the steps after the masks and the bike, and the legs go faster there. Only the
  // pace of a scene, such as with the girl in his arms, comes after it.
  const auto body = collisionShape(room_->playerMask, player_.position);
  const bool stairs = std::ranges::any_of(room_->stairShadows, [&](const CollisionBox& shadow) { return overlaps(body, shadow); });
  const f32 walkSpeed = hold.player.pace ? *hold.player.pace : stairs ? 2.25F : room_->rider && riderArmed() ? 3.5F : player_.walkSpeed();
  const auto previousPosition = player_.position;
  script_.reset();
  stepScenesAt(SceneStage::Walk, control.input);
  if (script_) player_.position += script_->move;
  if (player_.shield) moveWithShield(player_, ground(), control.input.movement);
  if (!executing() && !hold.player.pinned) {
    if (!player_.shield) walk(player_, ground(), control.direction, walkSpeed);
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
  player_.stride = travel > 0 ? std::fmod(player_.stride + (script_ ? script_->stride : travel * 0.12F * (stairs ? 1.35F : 1.0F)), static_cast<f32>((hold.picture.legs ? *hold.picture.legs : room_->legs).size())) : 0;
}

void RoomSession::turnPlayer(const Control& control) {
  if (executing() || sceneHold().player.turned) return;
  const auto& input = control.input;
  auto aim = aimOffset(player_, view_, state_, input.look);
  // Without a pointer he looks where he walks. For a blow, a shot or a throw he turns to his target, and stays turned
  // until the blow is over, because it hits what is in front of him in every step.
  const bool throwsKnife = room_->rider && (input.secondaryPressed || input.secondaryHeld);
  if (!aim && view_.assist && (input.attackPressed || input.attackHeld || input.secondaryReleased || throwsKnife || player_.attacking)) {
    if (const auto place = targetPlace(state_, *view_.assist)) aim = *place - player_.position;
  }
  turnTo(player_, aim.value_or(control.direction));
}

void RoomSession::stepActions(const Control& control) {
  const auto& input = control.input;
  if (player_.shield) {
    stepShield(player_, world(), input);
    return;
  }
  if (control.locked || player_.maskSlip || (peaceful(room_->id) && !riderArmed()) || sceneHold().player.noCombat) return;
  if (!stepScenesAt(SceneStage::Press, input)) stepCombat(input);
}

void RoomSession::stepCombat(const PlayerInput& input) {
  if (room_->rider) {
    stepRider(input);
    return;
  }
  // The revolver is only for the old man.
  if (player_.inventory.lastGun) return;
  if (player_.execution) {
    stepExecution(player_, world(), input.attackPressed);
    return;
  }
  if (player_.reload > 0) --player_.reload;
  if (!useRoom(input)) fight(player_, world(), input);
}

bool RoomSession::useRoom(const PlayerInput& input) {
  if (stepScenesAt(SceneStage::Use, input)) return true;
  // scrPlayerPickUp looks for a letter before anything else, with any weapon in the hands.
  if (input.secondaryReleased && player_.secondaryHold < Player::dropHoldSteps && (takeHiddenLetter(player_, world()) || takeHiddenMask(player_, world()))) {
    player_.secondaryHold = 0;
    return true;
  }
  if (input.secondaryPressed) pickUpBriefcase();
  return false;
}

bool RoomSession::stepOpponents(const PlayerInput& input) {
  blow_ = sceneHold().player.enemiesWait ? std::nullopt : stepEnemies(*room_, player_.position, state_, score_, !player_.invulnerable);
  stepScenesAt(SceneStage::Opponents, input);
  if (!blow_ || player_.invulnerable) return true;
  die(player_, world(), *blow_);
  return false;
}

std::optional<usize> RoomSession::stairsContact() const {
  if (dead() || executing() || player_.shield || !stairsOpen()) return std::nullopt;
  const auto shape = collisionShape(room_->playerMask, player_.position);
  for (usize index = 0; index < room_->stairs.size(); ++index) {
    if (overlaps(shape, room_->stairs[index].trigger)) return index;
  }
  return std::nullopt;
}

bool RoomSession::wrongWay(const Stairway& stairs) const {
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

void RoomSession::stepStairs(const PlayerInput& still) {
  // Nothing hits a player who is on his way out. In the source the police can still shoot him while the picture fades,
  // and then the next room has no player.
  const bool trial = std::exchange(player_.invulnerable, true);
  if (climbs() || ride_) {
    step(still);
  } else {
    // The persistent GMX player walks along addy * 3 while the room fades out.
    const auto direction = stairway().direction;
    player_.velocity = direction * 3.0F;
    step({player_.reversed() ? -direction : direction});
  }
  player_.invulnerable = trial;
}

bool RoomSession::stepCamera(const Control& control) {
  const auto& input = control.input;
  const auto hold = sceneHold();
  // objPVomit replaces the player, so nothing moves the camera. The end of the dream holds it as well.
  if (hold.camera.mode == CameraMode::Stops) return false;

  view_.away = stepScenesAt(SceneStage::Camera, input);
  // Words take the biker out of the room as well.
  const bool viewStands = hold.camera.mode == CameraMode::Stands || (room_->rider && control.listening && !hold.camera.staysInTalk);
  if (view_.away || viewStands) return false;

  const auto speaker = control.listening || hold.camera.showsSpeaker ? hold.camera.speaker : std::nullopt;
  // Nothing leads the view in peaceful rooms and in scenes, so the mouse does not move it there. In the source it still did
  // in two talks of the biker at the telephone company.
  const bool rests = player_.shield || control.onlyLooks || (peaceful(room_->id) && !room_->rider) || hold.camera.mode == CameraMode::Centered;
  view_.away = hold.camera.subject || speaker;
  if (view_.away) frameSubject(view_, *room_, hold.camera.subject ? *hold.camera.subject : *speaker);
  // objDumpster and objMaskMenu center the player with a slight bias towards the room center.
  else if (hold.camera.mode == CameraMode::Fixed) holdAt(view_, *room_, player_.position);
  else if (rests && !input.lookFurther) restAt(view_, *room_, player_.position);
  // Use the GMX camera's look-ahead distance and per-step easing.
  // Looking further moves the view to the mouse, also while the aim is locked.
  else lookAhead(view_, *room_, player_.position, input.lookFurther && input.look ? player_.viewReach() * *input.look : 24.0F * directionVector(player_.facing));
  return true;
}

void RoomSession::appendRoomDraws(std::vector<SpriteDraw>& draws, bool leaving) const {
  appendEffectDraws(state_.effects, room_->effectArt, draws);
  appendDecorationDraws(draws);
  appendBriefcaseDraws(draws);
  appendCarDraws(draws);
  appendElevatorDraws(draws);
  for (const auto& scene : state_.scenes) scene->draw(draws, sceneFacts());
  appendDanceFloorDraws(draws);
  if (room_->steam) appendSteam(draws, *room_->steam, state_.effects.ticks);
  appendRiderSceneDraws(draws);
  if (dead() || leaving || !stairsOpen() || (peaceful(room_->id) && !sceneHold().picture.showsWay)) return;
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

void RoomSession::appendDecorationDraws(std::vector<SpriteDraw>& draws) const {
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
    if (state_.crushedGlass[index]) {
      draws.push_back(*panel.crushed);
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
  for (const auto& decoration : room_->decorations) appendDecoration(draws, decoration, state_.effects.ticks);
}

void RoomSession::appendBackgroundDraws(std::vector<SpriteDraw>& draws, glm::vec2 viewSize) const {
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
  if (room_->brightGradient || sceneHold().picture.paleSky) {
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

void RoomSession::appendEnemyDraws(std::vector<SpriteDraw>& draws) const {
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
      appendLight(draws, state_.effects, enemy.position, art.frames.front().depth, static_cast<usize>(&enemy - state_.enemies.data()) + 1, enemy.light);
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
      auto arrow = assets.hoboArrow;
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

void RoomSession::dateHolds(SceneHold& hold) const {
  if (date_.black()) hold.player.limitTo(PlayerControl::None);
}

}
