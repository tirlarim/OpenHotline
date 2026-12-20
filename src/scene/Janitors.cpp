#include "Janitors.hpp"

#include "Angles.hpp"
#include "EnemyRules.hpp"
#include "Palette.hpp"
#include "PlayerCombat.hpp"
#include "PlayerMovement.hpp"
#include "Texts.hpp"
#include "WalkSession.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>

namespace oh {
namespace {

constexpr f32 noticeDistance = 220;
constexpr f32 quietVolume = 0.35F;
constexpr i32 typingSteps = 120;
constexpr f32 talkDistance = 60;
constexpr f32 turnDistance = 120;
constexpr f32 finishDistance = 22;
// The biker looks at this place between the two janitors while they talk.
constexpr glm::vec2 betweenJanitors{324, 128};

void appendWithShadow(std::vector<SpriteDraw>& draws, SpriteDraw pose, glm::vec2 position, f32 direction) {
  pose.position = position + glm::vec2(1, 1);
  pose.rotation = direction;
  auto shade = pose;
  shade.color = 0x80000000;
  draws.push_back(std::move(shade));
  pose.position = position;
  draws.push_back(std::move(pose));
}

const SpriteDraw& at(const std::vector<SpriteDraw>& frames, f32 frame) {
  return frames[std::min(static_cast<usize>(std::max(0.0F, frame)), frames.size() - 1)];
}

}

bool WalkSession::janitorsHoldPlayer() const {
  return (state_.cleaner && state_.cleaner->holdsPlayer()) || state_.terminal.steps || (state_.janitors && state_.janitors->holdsPlayer());
}

void WalkSession::janitorsHold(SceneHold& hold) const {
  if (janitorsHoldPlayer()) hold.locked = hold.looks = hold.viewStands = true;
  // He does not turn to the cursor while he types, and while the pictures show him together with somebody.
  if (state_.terminal.steps || (state_.janitors && state_.janitors->holdsPlayer())) hold.turned = hold.keepsFacing = true;
}

void WalkSession::stepJanitors(const WalkInput& input) {
  stepCleaner();
  stepTerminal(input);
  stepHideoutTalk(input);
}

void WalkSession::stepCleaner() {
  if (!state_.cleaner) return;
  auto& man = *state_.cleaner;
  using Phase = CleanerState::Phase;
  man.previous = man.position;
  janitorVolume_ = man.phase == Phase::Smirks ? std::max(quietVolume, janitorVolume_ - 0.01F) : std::min(1.0F, janitorVolume_ + 0.05F);
  switch (man.phase) {
    case Phase::Cleans:
      // In the source he also sees somebody who walks around outside of the house.
      if (!noticedFrom(man.position, room_->cleaner->mask, noticeDistance)) break;
      say({texts().speeches->janitor, Face::Dennis, 0});
      man.phase = Phase::Smirks;
      player_.velocity = {0, 0};
      break;
    case Phase::Smirks:
      if (talking()) break;
      man.phase = Phase::Flees;
      man.position.x -= 8;
      man.previous = man.position;
      man.frame = 0;
      break;
    case Phase::Flees: {
      if (man.speed < 3) man.speed += 0.2F;
      man.position.x -= man.speed;
      man.frame += 0.2F;
      // In the source the door lets only fighters through, and he ran into it without moving it.
      const auto body = collisionShape(room_->cleaner->mask, man.position);
      for (usize index = 0; index < state_.doors.size(); ++index) {
        if (state_.doors[index].contactEnemy(room_->doors[index], man.position, body, false) == DoorState::EnemyContact::Opened) state_.sounds.push_back(Sound::DoorOpen);
      }
      if (--man.wait <= -17) man.phase = Phase::Gone;
      break;
    }
    case Phase::Gone: break;
  }
}

// The view goes to the janitor and comes back to the biker.
bool WalkSession::followCleaner() {
  if (!state_.cleaner || !state_.cleaner->holdsPlayer()) return false;
  const auto& man = *state_.cleaner;
  const bool back = man.wait <= 0;
  const auto subject = back ? player_.position : man.position;
  const auto target = subject + glm::vec2(man.phase == CleanerState::Phase::Smirks ? 80 : 0, 0);
  const auto offset = subject - glm::vec2(room_->scenery.camera.width, room_->scenery.camera.height) * 0.5F;
  view_.camera.center = glm::mix(view_.camera.center, target, 0.1F);
  view_.camera.angle = glm::length(offset) * std::sin(2 * std::atan2(offset.y, offset.x)) / 160;
  return true;
}

// In the source the biker gets only one try. Whoever solves the puzzle of the letters after that had to start the chapter again.
bool WalkSession::offersTerminal() const {
  return room_->terminal && !missionDone() && !player_.inventory.files && !janitorsHoldPlayer() && !(state_.terminal.used && !knowsPassword_);
}

void WalkSession::stepTerminal(const WalkInput& input) {
  if (!room_->terminal) return;
  const auto& desk = *room_->terminal;
  auto& terminal = state_.terminal;
  if (terminal.steps) {
    ++*terminal.steps;
    if (!terminal.spoke && *terminal.steps >= typingSteps) {
      terminal.spoke = true;
      if (knowsPassword_) player_.inventory.files = true;
      say({knowsPassword_ ? texts().speeches->computer_opens : texts().speeches->computer_locked, Face::Biker, 0});
    } else if (terminal.spoke && !talking()) {
      terminal.steps.reset();
    }
    return;
  }
  const bool acts = input.attackPressed || input.secondaryPressed || input.executePressed;
  if (!acts || conversation_ || missionDone() || player_.inventory.files || janitorsHoldPlayer()) return;
  if (std::abs(player_.position.x - desk.position.x) >= 12 || !overlaps(collisionShape(room_->playerMask, player_.position), desk.touch)) return;
  terminal = {.steps = 0, .spoke = false, .used = true};
  if (placeFree(player_, ground(), desk.seat)) player_.position = desk.seat;
  player_.velocity = {0, 0};
  player_.facing = 270;
}

void WalkSession::stepHideoutTalk(const WalkInput& input) {
  if (!state_.janitors) return;
  auto& scene = *state_.janitors;
  using Phase = JanitorsState::Phase;
  if (scene.phase == Phase::Waiting) janitorVolume_ = std::max(quietVolume, janitorVolume_ - 0.01F);
  if (scene.phase == Phase::Waiting && !climb_) {
    const auto speaker = std::ranges::find(scene.men, true, &JanitorsState::Man::speaks);
    if (speaker != scene.men.end() && glm::distance(speaker->position, player_.position) < talkDistance) {
      scene.phase = Phase::Talking;
      interrogation_.emplace(player_.inventory.files);
      player_.velocity = {0, 0};
      player_.facing = directionOf(betweenJanitors - player_.position);
    }
  } else if (scene.phase == Phase::Talking) {
    interrogation_->step({.pointer = input.look, .view = input.view, .vertical = input.movement.y, .click = input.attackPressed,
                          .confirm = input.executePressed, .skip = input.secondaryHeld});
    if (interrogation_->finished()) {
      interrogation_.reset();
      scene.phase = Phase::Over;
      janitorVolume_ = 1;
      player_.reload = 20;
      completeMission();
    }
  }
  if (!scene.finish || scene.finish->over) {
    for (auto& man : scene.men) {
      if (!man.gone && glm::distance(man.position, player_.position) < turnDistance) man.direction = turnToward(man.direction, directionOf(player_.position - man.position), 6);
    }
  }
  // The mask lies on the table behind them.
  if (!riderArmed() && !janitorsHoldPlayer() && (input.attackPressed || input.secondaryPressed || input.executePressed)) takeHiddenMask(player_, world());
}

void WalkSession::strikeJanitors() {
  if (!state_.janitors || state_.janitors->phase != JanitorsState::Phase::Over) return;
  auto& scene = *state_.janitors;
  if (auto& body = scene.body) {
    body->previous = body->position;
    body->position += body->speed * directionVector(body->direction);
    body->speed = std::max(0.0F, body->speed - 0.25F);
    if (body->speed <= 0) body->frame = std::min(static_cast<f32>(room_->janitors->fall.size() - 1), body->frame + 0.2F);
    if (!body->bled && body->frame > 19) {
      body->bled = true;
      bleedFromHead(state_.effects, body->position, body->direction);
    }
    scene.fingerFrame = std::min(static_cast<f32>(room_->janitors->finger.size() - 1), scene.fingerFrame + 0.1F);
  }
  if (auto& finish = scene.finish) {
    const auto last = static_cast<f32>(room_->janitors->finish.size() - 1);
    finish->frame = std::min(last, finish->frame + 0.2F);
    if (!finish->bled && finish->frame >= 3) {
      finish->bled = true;
      state_.sounds.insert(state_.sounds.end(), {Sound::Hit, Sound::Cut});
      bleedFromThroat(state_.effects, finish->position, finish->direction);
    }
    if (finish->over || finish->frame < 13) return;
    finish->over = true;
    const auto place = finish->position - 11.0F * directionVector(finish->direction);
    if (placeFree(player_, ground(), place)) player_.position = place;
    dropCap(state_.effects, finish->position + 18.0F * directionVector(finish->direction));
    return;
  }
  for (auto& man : scene.men) {
    if (man.gone) continue;
    if (scene.body) {
      // He does not even run away. The biker finishes him as soon as he is near.
      if (glm::distance(man.position, player_.position) >= finishDistance) continue;
      man.gone = true;
      scene.finish = JanitorsState::Finish{.position = (man.position + player_.position) * 0.5F, .direction = directionOf(man.position - player_.position)};
      player_.attacking = false;
      player_.velocity = {0, 0};
      return;
    }
    const auto blade = collisionShape(room_->playerMask, player_.position + 12.0F * directionVector(player_.facing));
    if (!player_.attacking || player_.throwsKnife || !overlaps(blade, collisionShape(room_->janitors->mask, man.position, man.direction))) continue;
    man.gone = true;
    const auto away = directionOf(man.position - player_.position);
    scene.body = JanitorsState::Body{.position = man.position, .previous = man.position, .direction = away};
    spillBlood(state_.effects, man.position, away);
    dropCap(state_.effects, man.position);
    state_.sounds.insert(state_.sounds.end(), {Sound::Cut, Sound::DoorHit, Sound::Hit});
  }
}

void WalkSession::appendJanitorDraws(std::vector<SpriteDraw>& draws) const {
  const auto ticks = static_cast<f32>(state_.effects.ticks);
  if (state_.cleaner) {
    const auto& art = *room_->cleaner;
    const auto& man = *state_.cleaner;
    const bool cleans = man.phase <= CleanerState::Phase::Smirks;
    appendWithShadow(draws, cleans ? art.clean[static_cast<usize>(ticks * 0.085F) % art.clean.size()] : art.mop, art.position, 0);
    if (man.phase == CleanerState::Phase::Flees) {
      appendWithShadow(draws, art.legs[static_cast<usize>(man.frame * 2) % art.legs.size()], man.position, 180);
      appendWithShadow(draws, art.walk[static_cast<usize>(man.frame) % art.walk.size()], man.position, 180);
    }
  }
  if (offersTerminal()) {
    auto arrow = room_->terminal->arrow;
    arrow.position = room_->terminal->position + glm::vec2(0, 3 * gm::cosine(ticks * 3) - 20);
    draws.push_back(std::move(arrow));
  }
  if (!state_.janitors) return;
  const auto& scene = *state_.janitors;
  const auto& art = *room_->janitors;
  if (scene.body) appendWithShadow(draws, at(art.fall, scene.body->frame), scene.body->position, scene.body->direction);
  for (const auto& man : scene.men) {
    if (!man.gone) appendWithShadow(draws, scene.body ? at(art.finger, scene.fingerFrame) : art.walk.front(), man.position, man.direction);
  }
  if (!scene.finish) return;
  auto pose = at(art.finish, scene.finish->frame);
  // The biker steps over him.
  if (scene.finish->over) pose.depth = art.fall.front().depth;
  appendWithShadow(draws, std::move(pose), scene.finish->position, scene.finish->direction);
}

// Returns true when he is not on his own feet.
bool WalkSession::appendBusyRider(std::vector<SpriteDraw>& draws) const {
  if (climb_) {
    appendWithShadow(draws, at(room_->hatch->climb, climb_->frame), player_.position, player_.facing);
    return true;
  }
  if (state_.terminal.steps) {
    const auto& typing = room_->terminal->typing;
    auto pose = typing[static_cast<usize>(state_.effects.ticks / 4) % typing.size()];
    pose.position = player_.position;
    draws.push_back(std::move(pose));
    return true;
  }
  return state_.janitors && state_.janitors->finish && !state_.janitors->finish->over;
}

}
