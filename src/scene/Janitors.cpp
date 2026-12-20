#include "Janitors.hpp"

#include "Angles.hpp"
#include "Blend.hpp"
#include "Effects.hpp"
#include "EnemyRules.hpp"
#include "Hud.hpp"
#include "Mission.hpp"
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

xyz::polymorphic<Scene> CleanerArt::start(WalkRoomState&) const {
  auto scene = makeScene<CleanerScene>(*this);
  auto& man = dynamic_cast<CleanerScene&>(*scene).man;
  man.position = man.previous = position;
  return scene;
}

void CleanerArt::depths(std::vector<i32>& depths) const {
  for (const auto* draw : {&mop, &terminal.typing.front(), &terminal.arrow}) depths.push_back(draw->depth);
}

void CleanerScene::hold(SceneHold& hold, const SceneFacts&) const {
  hold.musicVolume = volume_;
  if (holdsPlayer()) hold.locked = hold.looks = hold.viewStands = true;
  // He does not turn to the cursor while he types.
  if (terminal.steps) hold.turned = hold.keepsFacing = true;
}

void CleanerScene::report(Progress& progress, const WalkRoomState&) const { progress.shutsHatch = holdsPlayer(); }

void CleanerScene::blend(const Scene&, f32 amount) { man.position = blendPosition(man.previous, man.position, amount); }

std::optional<PlayerPose> CleanerScene::playerPose(const SceneFacts& facts) const {
  if (!terminal.steps) return std::nullopt;
  const auto& typing = art_->terminal.typing;
  PlayerPose pose;
  pose.parts.push_back({.sprite = &typing[static_cast<usize>(facts.state.effects.ticks / 4) % typing.size()], .shadow = std::nullopt});
  return pose;
}

Turn CleanerScene::step(SceneStage stage, const SceneWorld& world) {
  if (stage == SceneStage::Talks) {
    clean(world);
    type(world);
  }
  if (stage != SceneStage::Camera || !man.holdsPlayer()) return Turn::Open;
  moveView(world);
  return Turn::Taken;
}

void CleanerScene::clean(const SceneWorld& world) {
  using Phase = CleanerState::Phase;
  man.previous = man.position;
  volume_ = man.phase == Phase::Smirks ? std::max(quietVolume, volume_ - 0.01F) : std::min(1.0F, volume_ + 0.05F);
  switch (man.phase) {
    case Phase::Cleans:
      // In the source he also sees somebody who walks around outside of the house.
      if (!noticedFrom(world.player, world.players().ground(), man.position, art_->mask, noticeDistance)) break;
      world.talk.say(world.player, {texts().speeches->janitor, Face::Dennis, 0});
      man.phase = Phase::Smirks;
      world.player.velocity = {0, 0};
      break;
    case Phase::Smirks:
      if (world.talk.talking()) break;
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
      const auto body = collisionShape(art_->mask, man.position);
      for (usize index = 0; index < world.state.doors.size(); ++index) {
        if (world.state.doors[index].contactEnemy(world.room.doors[index], man.position, body, false) == DoorState::EnemyContact::Opened) world.state.sounds.push_back(Sound::DoorOpen);
      }
      if (--man.wait <= -17) man.phase = Phase::Gone;
      break;
    }
    case Phase::Gone: break;
  }
}

void CleanerScene::moveView(const SceneWorld& world) const {
  const bool back = man.wait <= 0;
  const auto subject = back ? world.player.position : man.position;
  const auto target = subject + glm::vec2(man.phase == CleanerState::Phase::Smirks ? 80 : 0, 0);
  world.view.camera.center = glm::mix(world.view.camera.center, target, 0.1F);
  world.view.camera.tilt(subject - roomCenter(world.room));
}

bool CleanerScene::offersTerminal(const Player& player, const WalkRoomState& state) const {
  return !missionDone(state) && !player.inventory.files && !holdsPlayer() && !(terminal.used && !player.knowsPassword);
}

void CleanerScene::type(const SceneWorld& world) {
  const auto& input = world.input;
  const auto& desk = art_->terminal;
  if (terminal.steps) {
    ++*terminal.steps;
    if (!terminal.spoke && *terminal.steps >= typingSteps) {
      terminal.spoke = true;
      if (world.player.knowsPassword) world.player.inventory.files = true;
      world.talk.say(world.player, {world.player.knowsPassword ? texts().speeches->computer_opens : texts().speeches->computer_locked, Face::Biker, 0});
    } else if (terminal.spoke && !world.talk.talking()) {
      terminal.steps.reset();
    }
    return;
  }
  const bool acts = input.attackPressed || input.secondaryPressed || input.executePressed;
  if (!acts || world.talk.conversation || missionDone(world.state) || world.player.inventory.files || holdsPlayer()) return;
  if (std::abs(world.player.position.x - desk.position.x) >= 12 || !overlaps(collisionShape(world.room.playerMask, world.player.position), desk.touch)) return;
  terminal = {.steps = 0, .spoke = false, .used = true};
  if (placeFree(world.player, world.players().ground(), desk.seat)) world.player.position = desk.seat;
  world.player.velocity = {0, 0};
  world.player.facing = 270;
}

void CleanerScene::draw(std::vector<SpriteDraw>& draws, const SceneFacts& facts) const {
  const auto ticks = static_cast<f32>(facts.state.effects.ticks);
  const bool cleans = man.phase <= CleanerState::Phase::Smirks;
  appendWithShadow(draws, cleans ? art_->clean[static_cast<usize>(ticks * 0.085F) % art_->clean.size()] : art_->mop, art_->position, 0);
  if (man.phase == CleanerState::Phase::Flees) {
    appendWithShadow(draws, art_->legs[static_cast<usize>(man.frame * 2) % art_->legs.size()], man.position, 180);
    appendWithShadow(draws, art_->walk[static_cast<usize>(man.frame) % art_->walk.size()], man.position, 180);
  }
  if (offersTerminal(facts.player, facts.state)) {
    auto arrow = art_->terminal.arrow;
    arrow.position = art_->terminal.position + glm::vec2(0, 3 * gm::cosine(ticks * 3) - 20);
    draws.push_back(std::move(arrow));
  }
}

xyz::polymorphic<Scene> JanitorsArt::start(WalkRoomState&) const {
  auto scene = makeScene<JanitorsScene>(*this);
  for (const auto& [place, speaks] : places) dynamic_cast<JanitorsScene&>(*scene).talk.men.push_back({.position = place, .speaks = speaks});
  return scene;
}

void JanitorsArt::depths(std::vector<i32>& depths) const {
  for (const auto* frames : {&walk, &fall, &finish}) depths.push_back(frames->front().depth);
}

void JanitorsScene::hold(SceneHold& hold, const SceneFacts&) const {
  hold.musicVolume = volume_;
  hold.armed = armed();
  // He does not turn to the cursor while the pictures show him together with somebody.
  if (talk.holdsPlayer()) hold.locked = hold.looks = hold.viewStands = hold.turned = hold.keepsFacing = true;
}

void JanitorsScene::report(Progress& progress, const WalkRoomState&) const { progress.shutsHatch = talk.holdsPlayer(); }

void JanitorsScene::blend(const Scene&, f32 amount) {
  if (talk.body) talk.body->position = glm::mix(talk.body->previous, talk.body->position, amount);
}

std::optional<PlayerPose> JanitorsScene::playerPose(const SceneFacts&) const {
  return talk.finish && !talk.finish->over ? std::optional(PlayerPose{}) : std::nullopt;
}

Turn JanitorsScene::step(SceneStage stage, const SceneWorld& world) {
  if (stage == SceneStage::Talks) speak(world);
  if (stage == SceneStage::Opponents && !world.player.death) fight(world);
  return Turn::Open;
}

void JanitorsScene::speak(const SceneWorld& world) {
  const auto& input = world.input;
  using Phase = JanitorsState::Phase;
  if (talk.phase == Phase::Waiting) volume_ = std::max(quietVolume, volume_ - 0.01F);
  if (talk.phase == Phase::Waiting) {
    const auto speaker = std::ranges::find(talk.men, true, &JanitorsState::Man::speaks);
    if (speaker != talk.men.end() && glm::distance(speaker->position, world.player.position) < talkDistance) {
      talk.phase = Phase::Talking;
      world.talk.interrogation.emplace(world.player.inventory.files);
      world.player.velocity = {0, 0};
      world.player.facing = directionOf(betweenJanitors - world.player.position);
    }
  } else if (talk.phase == Phase::Talking) {
    world.talk.interrogation->step({.pointer = input.look, .view = input.view, .vertical = input.movement.y, .click = input.attackPressed,
                          .confirm = input.executePressed, .skip = input.secondaryHeld});
    if (world.talk.interrogation->finished()) {
      world.talk.interrogation.reset();
      talk.phase = Phase::Over;
      volume_ = 1;
      world.player.reload = 20;
      completeMission(world.state, world.hud);
    }
  }
  if (!talk.finish || talk.finish->over) {
    for (auto& man : talk.men) {
      if (!man.gone && glm::distance(man.position, world.player.position) < turnDistance) man.direction = turnToward(man.direction, directionOf(world.player.position - man.position), 6);
    }
  }
  // The mask lies on the table behind them.
  if (!armed() && !talk.holdsPlayer() && (input.attackPressed || input.secondaryPressed || input.executePressed)) takeHiddenMask(world.player, world.players());
}

void JanitorsScene::fight(const SceneWorld& world) {
  if (talk.phase != JanitorsState::Phase::Over) return;
  if (auto& body = talk.body) {
    body->previous = body->position;
    body->position += body->speed * directionVector(body->direction);
    body->speed = std::max(0.0F, body->speed - 0.25F);
    if (body->speed <= 0) body->frame = std::min(static_cast<f32>(art_->fall.size() - 1), body->frame + 0.2F);
    if (!body->bled && body->frame > 19) {
      body->bled = true;
      bleedFromHead(world.state.effects, body->position, body->direction);
    }
    talk.fingerFrame = std::min(static_cast<f32>(art_->finger.size() - 1), talk.fingerFrame + 0.1F);
  }
  if (auto& finish = talk.finish) {
    const auto last = static_cast<f32>(art_->finish.size() - 1);
    finish->frame = std::min(last, finish->frame + 0.2F);
    if (!finish->bled && finish->frame >= 3) {
      finish->bled = true;
      world.state.sounds.insert(world.state.sounds.end(), {Sound::Hit, Sound::Cut});
      bleedFromThroat(world.state.effects, finish->position, finish->direction);
    }
    if (finish->over || finish->frame < 13) return;
    finish->over = true;
    const auto place = finish->position - 11.0F * directionVector(finish->direction);
    if (placeFree(world.player, world.players().ground(), place)) world.player.position = place;
    dropCap(world.state.effects, finish->position + 18.0F * directionVector(finish->direction));
    return;
  }
  for (auto& man : talk.men) {
    if (man.gone) continue;
    if (talk.body) {
      // He does not even run away. The biker finishes him as soon as he is near.
      if (glm::distance(man.position, world.player.position) >= finishDistance) continue;
      man.gone = true;
      talk.finish = JanitorsState::Finish{.position = (man.position + world.player.position) * 0.5F, .direction = directionOf(man.position - world.player.position)};
      world.player.attacking = false;
      world.player.velocity = {0, 0};
      return;
    }
    const auto blade = collisionShape(world.room.playerMask, world.player.position + 12.0F * directionVector(world.player.facing));
    if (!world.player.attacking || world.player.throwsKnife || !overlaps(blade, collisionShape(art_->mask, man.position, man.direction))) continue;
    man.gone = true;
    const auto away = directionOf(man.position - world.player.position);
    talk.body = JanitorsState::Body{.position = man.position, .previous = man.position, .direction = away};
    spillBlood(world.state.effects, man.position, away);
    dropCap(world.state.effects, man.position);
    world.state.sounds.insert(world.state.sounds.end(), {Sound::Cut, Sound::DoorHit, Sound::Hit});
  }
}

void JanitorsScene::draw(std::vector<SpriteDraw>& draws, const SceneFacts&) const {
  const auto& art = *art_;
  if (talk.body) appendWithShadow(draws, at(art.fall, talk.body->frame), talk.body->position, talk.body->direction);
  for (const auto& man : talk.men) {
    if (!man.gone) appendWithShadow(draws, talk.body ? at(art.finger, talk.fingerFrame) : art.walk.front(), man.position, man.direction);
  }
  if (!talk.finish) return;
  auto pose = at(art.finish, talk.finish->frame);
  // The biker steps over him.
  if (talk.finish->over) pose.depth = art.fall.front().depth;
  appendWithShadow(draws, std::move(pose), talk.finish->position, talk.finish->direction);
}

}
