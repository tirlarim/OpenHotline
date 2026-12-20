#include "Hospital.hpp"

#include "Angles.hpp"
#include "EnemyRules.hpp"
#include "Film.hpp"
#include "Palette.hpp"
#include "PlayerCombat.hpp"
#include "PlayerMovement.hpp"
#include "Texts.hpp"
#include "WalkSession.hpp"

// The colors of GameMaker have a hue, a saturation and a value.
#define GLM_ENABLE_EXPERIMENTAL
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtx/color_space.hpp>
#include <glm/matrix.hpp>

#include <algorithm>
#include <cmath>

namespace oh {
namespace {

constexpr f32 restingDizziness = 0.1F;
constexpr f32 headacheDizziness = 1.25F;
constexpr f32 headacheSpeed = 0.15F;

// The patient speeds up slowly and never walks quite straight.
constexpr f32 acceleration = 0.25F;
constexpr f32 walkSpeed = 2;
constexpr f32 stagger = 0.25F;

constexpr f32 doctorSight = 120;
constexpr f32 policeSight = 200;
// A policeman in the corridor hears the patient at this distance.
constexpr f32 policeHearing = 56;
constexpr f32 corridor = 192;
constexpr f32 turnSpeed = 10;
constexpr f32 pointSpeed = 0.15F;

constexpr f32 climbOutEnds = 19;
constexpr f32 climbInEnds = 12;
constexpr f32 wallTop = 368;
constexpr f32 wallBottom = 528;

constexpr f32 unlockSpeed = 0.2F;
constexpr f32 exitSpeed = 1.5F;
// Far behind the door of the hospital the picture fades.
constexpr f32 exitFade = -32;
constexpr f32 exitLine = 32;

constexpr i32 pauseBetweenWords = 10;

bool acts(const WalkInput& input) {
  return input.attackPressed || input.secondaryPressed || input.executePressed;
}

void appendWithShadow(std::vector<SpriteDraw>& draws, SpriteDraw pose) {
  auto shade = pose;
  shade.position += glm::vec2(1, 1);
  shade.color = 0x80000000;
  draws.push_back(std::move(shade));
  draws.push_back(std::move(pose));
}

const SpriteDraw& frameOf(const std::vector<SpriteDraw>& frames, f32 frame) {
  return frames[static_cast<usize>(frame) % frames.size()];
}

}

std::array<CollisionBox, 2> SlidingDoors::leaves(usize frame) const {
  // The first row of the upper leaf in each picture.
  constexpr std::array<f32, 10> tops{32, 31, 28, 24, 20, 16, 12, 8, 4, 3};
  constexpr f32 closed = 32;
  constexpr f32 length = 32;
  const auto open = closed - tops[std::min(frame, tops.size() - 1)];
  return {CollisionBox{bounds.left, bounds.top - open, bounds.right, bounds.top - open + length},
          CollisionBox{bounds.left, bounds.bottom + open - length, bounds.right, bounds.bottom + open}};
}

void WalkSession::hospitalHolds(SceneHold& hold) const {
  if (!state_.hospital) return;
  if (!patientTurns()) hold.keepsFacing = true;
  // Nobody plays beside the hospital bed.
  if (room_->hospital->talk) hold.hidesCrosshair = true;
}

bool WalkSession::stepHospital(const WalkInput& input) {
  if (!state_.hospital) return false;
  auto& ward = *state_.hospital;
  ward.checkpoint = false;
  // The world waits until the date is gone.
  date_.step();
  if (date_.black()) return true;
  if (room_->hospital->talk) {
    stepBedsideTalk(input);
    return true;
  }
  // The click that ends the conversation belongs to it.
  const bool listening = talking();
  talk_.step(player_, input);
  stepVision();
  stepStaff();
  stepHospitalElevators();
  stepExit();
  const bool held = listening || talking() || ward.witness || state_.story->over || ride_;
  reachFurther(view_, input.lookFurther ? 1.8F : 1.0F);
  if (ward.headache) {
    // He holds his head and neither walks nor turns. Rest helps.
    *ward.headache += headacheSpeed;
    ward.shake = std::min(6.0F, ward.shake + 0.25F);
    if (*ward.headache >= static_cast<f32>(room_->hospital->headache.size())) ward.headache.reset();
  } else {
    ward.shake = std::max(0.0F, ward.shake - 0.5F);
  }
  // The source adds the whole shake to the view in every step, so the picture only moves aside. Its random part is missing.
  if (ward.shake > 0) shakeCamera(state_.effects, ward.shake + 0.5F);

  if (ward.outside()) {
    stepOutside(held ? WalkInput{} : input);
  } else if (ward.unlocking) {
    stepUnlocking();
  } else {
    if (!held && !ward.headache) {
      walkDizzily(input.movement);
      if (acts(input)) reachOut();
    } else {
      player_.velocity = {0, 0};
    }
    for (usize index = 0; index < state_.doors.size(); ++index) {
      auto& door = state_.doors[index];
      const bool quiet = std::abs(door.swingSpeed) < DoorState::quietSpeed;
      door.contactPlayer(room_->doors[index], player_.position, room_->playerMask);
      if (quiet && std::abs(door.swingSpeed) > DoorState::quietSpeed) state_.sounds.push_back(Sound::DoorOpen);
    }
    if (input.look && patientTurns()) {
      const auto aim = cursorOffset(view_, *input.look);
      if (glm::length(aim) > 0.5F) player_.facing = directionOf(aim);
    } else if (!input.look && patientTurns() && glm::length(input.movement) > 0 && !held) {
      player_.facing = directionOf(input.movement);
    }
  }
  if (ward.checkpointWait > 0 && --ward.checkpointWait == 0 && !ward.witness) ward.checkpoint = true;
  stepDizzyCamera(input);
  return true;
}

// The picture turns like the deck of a ship, and its two ghosts drift away from it.
void WalkSession::stepVision() {
  auto& vision = state_.hospital->vision;
  auto& random = state_.effects.random;
  const auto level = vision.dizziness;
  const auto between = [&](f32 limit) { return std::uniform_real_distribution<f32>(-limit, limit)(random); };
  for (auto& ghost : vision.ghosts) {
    ghost.hue = std::fmod(ghost.hue + between(10 * level) + 255, 255.0F);
    for (auto* const axis : {&ghost.offset.x, &ghost.offset.y}) {
      *axis = chance(state_.effects, 100) ? between(20 * level) : *axis + between(2 * level);
      // The walk of the ghosts has no end in the source. They stay near the picture here.
      *axis = std::clamp(*axis, -20 * level, 20 * level);
    }
  }
  if (vision.dizziness > restingDizziness) vision.dizziness = std::max(restingDizziness, vision.dizziness - (state_.hospital->headache ? 0.01F : 0.005F));
}

void WalkSession::walkDizzily(glm::vec2 direction) {
  auto& ward = *state_.hospital;
  if (direction == glm::vec2(0)) {
    const auto rest = [](f32 speed) { return speed > 0 ? speed - acceleration : speed < -acceleration ? speed + acceleration : 0; };
    player_.velocity = {rest(player_.velocity.x), rest(player_.velocity.y)};
  } else {
    // The keys follow the screen, whatever way the picture leans.
    player_.velocity += acceleration * (glm::transpose(view_.camera.rotation()) * glm::sign(direction));
  }
  const auto phase = static_cast<f32>(state_.effects.ticks) * 3;
  const glm::vec2 drift{stagger * gm::cosine(phase), -stagger * gm::sine(phase)};
  player_.velocity = glm::clamp(player_.velocity, drift - walkSpeed, drift + walkSpeed);

  if (player_.velocity == glm::vec2(0)) {
    player_.stride = 0;
  } else {
    const auto pace = std::abs(player_.velocity.x) + std::abs(player_.velocity.y);
    player_.stride = std::fmod(player_.stride + std::min(0.3F, pace * 0.1F), static_cast<f32>(room_->hospital->legs.size()));
    ward.walkFrame = std::fmod(ward.walkFrame + pace * 0.05F, static_cast<f32>(room_->hospital->walk.size()));
    player_.strideDirection = directionOf(player_.velocity);
    if (ward.vision.dizziness < headacheDizziness) {
      ward.vision.dizziness += 0.01F;
    } else {
      player_.velocity = {0, 0};
      player_.stride = 0;
      ward.headache = 0;
      state_.sounds.push_back(Sound::Tinnitus);
      return;
    }
  }
  if (placeFree(player_, ground(), player_.position + glm::vec2(player_.velocity.x, 0))) player_.position.x += player_.velocity.x;
  if (placeFree(player_, ground(), player_.position + glm::vec2(0, player_.velocity.y))) player_.position.y += player_.velocity.y;
}

// Either mouse button opens the window, takes the letter or the card, and opens the door with the card.
void WalkSession::reachOut() {
  auto& ward = *state_.hospital;
  const auto& art = *room_->hospital;
  const auto body = collisionShape(room_->playerMask, player_.position);
  if (art.window && ward.window == HospitalState::WindowPhase::Closed && overlaps(body, art.window->touch)) {
    ward.window = HospitalState::WindowPhase::Out;
    ward.windowFrame = 0;
    player_.position = art.window->start;
    player_.velocity = {0, 0};
    player_.stride = 0;
    return;
  }
  if (takeHiddenLetter(player_, world())) return;
  if (art.keycard && !ward.hasCard && overlaps(body, art.keycard->bounds)) {
    ward.hasCard = true;
    ward.checkpointWait = 1;
    state_.sounds.push_back(Sound::PickUp);
    return;
  }
  if (!art.lockedDoor || !ward.hasCard || !state_.doors[*art.lockedDoor].locked(room_->doors[*art.lockedDoor])) return;
  const auto& door = room_->doors[*art.lockedDoor];
  if (!overlaps(collisionShape(door.mask, door.draw.position - glm::vec2(8, 0)), collisionShape(room_->playerMask, player_.position))) return;
  // He stands in front of the lock.
  player_.position = door.draw.position + glm::vec2(-16, 16);
  player_.facing = 0;
  player_.velocity = {0, 0};
  player_.stride = 0;
  ward.unlocking = 0;
  state_.sounds.push_back(Sound::Keycard);
}

void WalkSession::stepUnlocking() {
  auto& ward = *state_.hospital;
  *ward.unlocking += unlockSpeed;
  if (*ward.unlocking < static_cast<f32>(room_->hospital->unlock.size() - 1)) return;
  ward.unlocking.reset();
  state_.doors[*room_->hospital->lockedDoor].unlocked = true;
  room_->updateGeometry(state_);
}

void WalkSession::stepOutside(const WalkInput& input) {
  using Phase = HospitalState::WindowPhase;
  auto& ward = *state_.hospital;
  ++ward.windowSteps;
  player_.facing = 180;
  switch (ward.window) {
    case Phase::Out:
      ward.windowFrame += 0.2F;
      if (ward.windowFrame < climbOutEnds) break;
      ward.window = Phase::Along;
      ward.windowFrame = 0;
      player_.scaleY = 1;
      break;
    case Phase::Along: {
      if (input.movement.y != 0) {
        const bool down = input.movement.y > 0;
        const auto frames = static_cast<f32>(room_->hospital->window->walk.size());
        ward.windowFrame = std::fmod(ward.windowFrame + (down ? 0.2F : frames - 0.2F), frames);
        player_.position.y = std::clamp(player_.position.y + (down ? 1.0F : -1.0F), wallTop, wallBottom);
        player_.scaleY = down ? 1.0F : -1.0F;
      }
      if (!acts(input) || player_.position.y < wallBottom) break;
      ward.window = Phase::In;
      ward.windowFrame = 0;
      break;
    }
    case Phase::In:
      ward.windowFrame += 0.15F;
      if (ward.windowFrame < climbInEnds) break;
      ward.window = Phase::Open;
      player_.position.x += 3;
      player_.scaleY = 1;
      ward.checkpointWait = 2;
      break;
    default: break;
  }
}

void WalkSession::stepStaff() {
  auto& ward = *state_.hospital;
  const auto& art = *room_->hospital;
  if (ward.mercy > 0) --ward.mercy;
  const auto free = [&](glm::vec2 place) {
    const auto shape = collisionShape(art.staffMask, place);
    return std::ranges::none_of(room_->geometry(state_).obstacles, [&](const auto& box) { return overlaps(shape, box); });
  };
  // Nobody sees the player outside of the window, on his way down or behind the front door. A trial can hide him as well.
  const bool hidden = ward.outside() || ward.mercy > 0 || player_.invulnerable || state_.story->over || player_.position.x < exitLine;
  for (usize index = 0; index < ward.staff.size(); ++index) {
    auto& person = ward.staff[index];
    const auto way = player_.position - person.position;
    if (person.alarmed) {
      person.direction = turnToward(person.direction, directionOf(way), turnSpeed);
      person.frame = std::min(6.0F, person.frame + pointSpeed);
      continue;
    }
    bool noticed = false;
    if (person.police) {
      if (--person.wait <= 0) {
        person.looksUp = !person.looksUp;
        person.wait = person.looksUp ? 100 : 200;
      }
      person.frame = std::clamp(person.frame + (person.looksUp ? 0.25F : -0.25F), 0.0F, 3.0F);
      noticed = (glm::length(way) < policeHearing && player_.position.x > corridor) ||
                (person.frame >= 3 && noticedFrom(player_, ground(), person.position, art.staffMask, policeSight));
    } else {
      // scrPatrol: he goes straight ahead and turns where he gets no further. Doors do not stop him.
      for (i32 turn = 0; turn < 20 && !free(person.position); ++turn) {
        const auto aside = person.position + 4.0F * directionVector(person.direction + static_cast<f32>(turn) * 18);
        if (free(aside)) person.position = aside;
      }
      if (!free(person.position + 8.0F * directionVector(person.direction)) || std::abs(std::remainder(person.direction, 90.0F)) > 0.01F) {
        person.direction = std::fmod(person.direction + 10, 360.0F);
      }
      noticed = std::abs(std::remainder(directionOf(way) - person.direction, 360.0F)) <= 90 && noticedFrom(player_, ground(), person.position, art.staffMask, doctorSight);
      if (hidden || !noticed) person.position += directionVector(person.direction);
      person.frame = std::fmod(person.frame + 0.1F, static_cast<f32>(art.doctorWalk.size()));
    }
    if (hidden || !noticed) continue;
    person.alarmed = true;
    person.frame = 0;
    ward.headache.reset();
    ward.unlocking.reset();
    if (ward.witness) continue;
    ward.witness = index;
    if (person.police) talk_.say(player_, {.pages = texts().speeches->police_stops_patient, .face = Face::Police});
    else talk_.say(player_, {.pages = texts().speeches->doctor_stops_patient, .face = Face::Doctor});
  }
}

void WalkSession::stepHospitalElevators() {
  constexpr f32 near = 96;
  constexpr f32 pull = 2;
  const auto shape = collisionShape(room_->playerMask, player_.position);
  for (usize index = 0; index < room_->elevators.size(); ++index) {
    const auto& elevator = room_->elevators[index];
    auto& state = state_.elevators[index];
    const bool inside = overlaps(shape, elevator.inside);
    const bool wasOpen = state.open();
    const auto open = [&] { state.frame = std::min(ElevatorState::openFrame, state.frame + 0.5F); };
    const auto close = [&] { state.frame = std::max(0.0F, state.frame - 0.5F); };
    if (elevator.destination.empty()) {
      // This one has brought the player, and it does not go up again. It lets him out and closes behind him.
      if (state.wait > 0) --state.wait;
      else if (!inside) close();
      else if (state.frame < ElevatorState::openFrame) open();
      else state.wait = 30;
    } else if (inside) {
      const auto target = player_.position + glm::clamp(elevator.floor.position - player_.position, -pull, pull);
      if (placeFree(player_, ground(), target)) player_.position = target;
      if (state_.hospital->boardingWait > 0) {
        --state_.hospital->boardingWait;
      } else if (!state_.hospital->witness) {
        // In the source the elevator cuts off the words of a doctor, and the patient cannot move any more downstairs.
        ride_ = index;
        close();
      }
    } else if (glm::distance(player_.position, elevator.floor.position) < near) {
      if (state.wait > 0) --state.wait;
      else open();
    } else {
      close();
      state.wait = 10;
    }
    if (state.open() != wasOpen) room_->updateGeometry(state_);
  }
}

// The glass doors of the entrance, and the way out of the hospital.
void WalkSession::stepExit() {
  if (!room_->hospital->exit) return;
  constexpr f32 near = 80;
  auto& ward = *state_.hospital;
  const auto& doors = *room_->hospital->exit;
  const auto before = static_cast<usize>(ward.exitFrame);
  if (glm::distance(player_.position, doors.bounds.center()) < near || player_.position.x < exitLine) ward.exitFrame = std::min(9.0F, ward.exitFrame + 0.5F);
  else ward.exitFrame = std::max(0.0F, ward.exitFrame - 0.5F);
  if (static_cast<usize>(ward.exitFrame) != before) room_->updateGeometry(state_);
  if (player_.position.x >= exitLine || ward.witness) return;
  // He walks out of the picture by himself.
  player_.position.x -= exitSpeed;
  player_.velocity = {0, 0};
  player_.strideDirection = 180;
  player_.stride = std::fmod(player_.stride + 0.3F, static_cast<f32>(room_->hospital->legs.size()));
  ward.walkFrame = std::fmod(ward.walkFrame + 0.2F, static_cast<f32>(room_->hospital->walk.size()));
  ward.headache.reset();
  if (player_.position.x < exitFade) state_.story->over = true;
}

void WalkSession::stepBedsideTalk(const WalkInput& input) {
  auto& ward = *state_.hospital;
  const auto& talk = *room_->hospital->talk;
  const auto& words = *texts().speeches;
  struct Line {
    const std::vector<std::string>& pages;
    Face face;
  };
  const std::array lines{Line{words.police_asks, Face::Police}, Line{words.doctor_answers, Face::Doctor}, Line{words.police_insists, Face::Police},
                         Line{words.doctor_sighs, Face::Doctor}, Line{words.police_complains, Face::Police}, Line{words.doctor_doubts, Face::Doctor}};
  const bool speaks = talking();
  talk_.step(player_, input);
  if (speaks) {
    const bool doctor = ward.words % 2 == 0;
    ward.speakerFrames[doctor ? 0 : 1] += 0.1F;
    frameSpeaker((doctor ? talk.doctor : talk.police).front().position);
    const auto offset = (doctor ? talk.doctor : talk.police).front().position - framedCenter();
    view_.camera.tilt(offset);
    return;
  }
  if (state_.story->over || ward.wordWait-- > 0) return;
  ward.wordWait = pauseBetweenWords;
  if (ward.words < lines.size()) {
    talk_.say(player_, {.pages = lines[ward.words].pages, .face = lines[ward.words].face});
    ++ward.words;
  } else {
    state_.story->over = true;
  }
}

glm::vec2 WalkSession::framedCenter() const {
  // The panel with the head of the speaker covers the right side of the view.
  constexpr f32 panel = 88;
  return glm::vec2(room_->scenery.camera.width, room_->scenery.camera.height) * 0.5F - glm::vec2(panel, 0);
}

void WalkSession::frameSpeaker(glm::vec2 speaker) {
  constexpr glm::vec2 panel{88, 0};
  view_.camera.center = glm::mix(view_.camera.center, speaker - 0.2F * (speaker - framedCenter()) + panel, 0.1F);
}

void WalkSession::stepDizzyCamera(const WalkInput& input) {
  const auto& ward = *state_.hospital;
  if (talking() && ward.witness) {
    frameSpeaker(ward.staff[*ward.witness].position);
  } else if (ward.window == HospitalState::WindowPhase::Along) {
    const auto offset = player_.position - glm::vec2(room_->scenery.camera.width, room_->scenery.camera.height) * 0.5F;
    view_.camera.center = glm::mix(view_.camera.center, player_.position - offset * 0.2F, 0.1F);
  } else if (!ward.outside()) {
    const auto ahead = input.lookFurther && input.look && !talking() ? cursorOffset(view_, *input.look) : 24.0F * directionVector(player_.facing);
    view_.camera.center = glm::mix(view_.camera.center, player_.position + ahead, 0.1F);
  }
  const auto level = ward.vision.dizziness;
  view_.camera.angle = -20 * level * gm::sine(30 * level * gm::cosine(static_cast<f32>(state_.effects.ticks) * 3));
}

bool WalkSession::patientTurns() const {
  const auto& ward = *state_.hospital;
  return !room_->hospital->talk && !ward.headache && !ward.unlocking && !ward.outside();
}

bool WalkSession::caught() const {
  return state_.hospital && state_.hospital->witness && !talking();
}

bool WalkSession::reachedCheckpoint() const {
  return state_.hospital && state_.hospital->checkpoint;
}

void WalkSession::forgive() {
  // Without this somebody who stands in front of the player would find him again before he can move.
  constexpr i32 mercy = 60;
  if (!state_.hospital) return;
  state_.hospital->mercy = mercy;
  // The date does not appear again.
  date_.clear();
}

std::optional<DizzyView> WalkSession::dizzyView() const {
  if (!state_.hospital || room_->hospital->talk) return std::nullopt;
  const auto& vision = state_.hospital->vision;
  DizzyView view{.ghosts = {}, .dizziness = vision.dizziness};
  for (usize index = 0; index < view.ghosts.size(); ++index) {
    view.ghosts[index] = {vision.ghosts[index].offset, glm::rgbColor(glm::vec3(vision.ghosts[index].hue * 360 / 255, 1, 1))};
  }
  return view;
}

void WalkSession::appendHospitalDraws(std::vector<SpriteDraw>& draws) const {
  if (!state_.hospital) return;
  const auto& art = *room_->hospital;
  const auto& ward = *state_.hospital;
  const auto ticks = static_cast<f32>(state_.effects.ticks);
  if (art.talk) {
    appendWithShadow(draws, frameOf(art.talk->doctor, ward.speakerFrames[0]));
    appendWithShadow(draws, frameOf(art.talk->police, ward.speakerFrames[1]));
  }
  if (art.exit) {
    const auto& doors = frameOf(art.exit->frames, ward.exitFrame);
    auto shade = doors;
    shade.position += glm::vec2(2, 3);
    shade.color = 0x80000000;
    draws.push_back(std::move(shade));
    draws.push_back(doors);
  }
  const auto arrow = [&](glm::vec2 place, f32 angle) {
    auto sign = art.arrow;
    sign.position = place;
    sign.rotation = angle;
    draws.push_back(std::move(sign));
  };
  const auto sway = 3 * gm::cosine(ticks * 8);
  if (const auto& window = art.window) {
    if (ward.window == HospitalState::WindowPhase::Closed) {
      draws.push_back(window->window);
      if (!art.talk) arrow(window->window.position + glm::vec2(12 + sway, 16), 270);
    } else {
      draws.push_back(window->sill);
      const auto frame = std::clamp(ward.windowSteps - 15, 0, static_cast<i32>(window->casement.size()) - 1);
      auto casement = window->casement[static_cast<usize>(frame)];
      casement.color = gm::pack(gm::white, 1 - 0.1F * static_cast<f32>(frame));
      draws.push_back(std::move(casement));
    }
  }
  if (art.keycard && !ward.hasCard) {
    appendTreasure(draws, art.keycard->card, ticks * 4);
    if (!art.talk) arrow(art.keycard->card.position + glm::vec2(0, 4 * gm::cosine(ticks * 8) - 12), 0);
  }
  if (art.lockedDoor && ward.hasCard && !ward.unlocking && state_.doors[*art.lockedDoor].locked(room_->doors[*art.lockedDoor])) {
    arrow(room_->doors[*art.lockedDoor].draw.position + glm::vec2(sway - 12, 16), 90);
  }
  for (usize index = 0; index < ward.staff.size(); ++index) {
    const auto& person = ward.staff[index];
    const auto place = [&](SpriteDraw pose) {
      pose.position = person.position;
      pose.rotation = person.direction;
      return pose;
    };
    if (!person.police) {
      appendLight(draws, state_.effects, person.position, art.doctorWalk.front().depth, index + 1);
      appendWithShadow(draws, place(frameOf(art.doctorLegs, person.alarmed ? 0 : person.frame * 2)));
    }
    const auto& frames = person.police ? person.alarmed ? art.policePoint : art.policeRead : person.alarmed ? art.doctorPoint : art.doctorWalk;
    appendWithShadow(draws, place(frameOf(frames, person.frame)));
  }
}

void WalkSession::appendPatientDraws(std::vector<SpriteDraw>& draws) const {
  using Phase = HospitalState::WindowPhase;
  const auto& art = *room_->hospital;
  if (art.talk) return;
  const auto& ward = *state_.hospital;
  const auto add = [&](SpriteDraw pose, f32 angle, f32 scaleY = 1) {
    pose.position = player_.position;
    pose.rotation = angle;
    pose.scale.y = scaleY;
    appendWithShadow(draws, std::move(pose));
  };
  if (ward.outside()) {
    const auto& frames = ward.window == Phase::Out ? art.window->climbOut : ward.window == Phase::Along ? art.window->walk : art.window->climbIn;
    const auto frame = std::min(static_cast<usize>(ward.windowFrame), frames.size() - 1);
    if (ward.window == Phase::Along) add(frames[frame], 0, player_.scaleY);
    else add(frames[frame], 180);
    return;
  }
  appendLight(draws, state_.effects, player_.position, art.walk.front().depth, 0);
  if (!ward.headache) add(frameOf(art.legs, player_.stride), player_.strideDirection);
  const auto& frames = ward.headache ? art.headache : ward.unlocking ? art.unlock : art.walk;
  add(frameOf(frames, ward.headache ? *ward.headache : ward.unlocking ? *ward.unlocking : ward.walkFrame), player_.facing);
}

// The noise and the black bars of objDizzy lie over the room, below the words.
void WalkSession::appendDizzyDraws(std::vector<SpriteDraw>& draws, glm::vec2 viewSize) const {
  const auto level = state_.hospital->vision.dizziness;
  const auto first = draws.size();
  appendTiles(draws, frameOf(room_->hospital->noise, static_cast<f32>(state_.effects.ticks) * 0.25F), viewSize);
  for (auto& tile : std::span(draws).subspan(first)) {
    tile.additive = true;
    tile.color = gm::pack(glm::mix(gm::black, gm::lightGray, std::min(1.0F, level * 0.5F)));
  }
  Conversation::appendBars(draws, viewSize, std::max(Conversation::closedBars, talk_.conversation ? talk_.conversation->bars() : 0));
}

}
