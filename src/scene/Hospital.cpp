#include "Hospital.hpp"
#include "Angles.hpp"
#include "Blend.hpp"
#include "DateTitle.hpp"
#include "EnemyRules.hpp"
#include "Film.hpp"
#include "Palette.hpp"
#include "PlayerCombat.hpp"
#include "PlayerMovement.hpp"
#include "PlayerView.hpp"
#include "SpriteDraws.hpp"
#include "Talk.hpp"
#include "Texts.hpp"

// The colors of GameMaker have a hue, a saturation and a value.
#define GLM_ENABLE_EXPERIMENTAL
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtx/color_space.hpp>
#include <glm/matrix.hpp>
#include <algorithm>
#include <cmath>
#include <string>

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

const SpriteDraw& frameOf(const std::vector<SpriteDraw>& frames, f32 frame) {
  return frames[static_cast<usize>(frame) % frames.size()];
}

glm::vec2 framedCenter(const Room& room) {
  // The panel with the head of the speaker covers the right side of the view.
  constexpr f32 panel = 88;
  return glm::vec2(room.scenery.camera.width, room.scenery.camera.height) * 0.5F - glm::vec2(panel, 0);
}

void frameSpeaker(const SceneWorld& world, glm::vec2 speaker) {
  constexpr glm::vec2 panel{88, 0};
  world.view.camera.center = glm::mix(world.view.camera.center, speaker - 0.2F * (speaker - framedCenter(world.room)) + panel, 0.1F);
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

xyz::polymorphic<Scene> HospitalArt::start(RoomState&) const {
  HospitalScene scene(std::static_pointer_cast<const HospitalArt>(shared_from_this()));
  for (const auto& [place, direction, police] : staff) scene.ward.staff.push_back({.position = place, .direction = direction, .police = police});
  return xyz::polymorphic<Scene>(std::in_place_type<HospitalScene>, std::move(scene));
}

void HospitalScene::hold(SceneHold& hold, const SceneFacts& facts) const {
  if (!patientTurns()) hold.player.turned = true;
  if (const auto use = reachable(facts)) hold.picture.use = *use;
  // Nothing shows the patient the way to the elevator.
  hold.picture.hidesWay = true;
  // Nobody plays beside the hospital bed.
  if (art_->talk) {
    hold.picture.hidesCrosshair = true;
    return;
  }
  auto& vision = hold.picture.vision.emplace(DizzyView{.ghosts = {}, .dizziness = ward.vision.dizziness});
  for (usize index = 0; index < vision.ghosts.size(); ++index) {
    const auto& ghost = ward.vision.ghosts[index];
    vision.ghosts[index] = {ghost.offset, glm::rgbColor(glm::vec3(ghost.hue * 360 / 255, 1, 1))};
  }
}

void HospitalScene::report(Progress& progress, const RoomState&) const {
  // Whoever has found him says first what he thinks of that.
  if (ward.witness) progress.sendsBack = true;
  // He walks slowly out of the hospital.
  progress.fadeSpeed = art_->exit ? 1 : 10;
}

void HospitalScene::reshape(RoomShape& shape) const {
  if (!art_->exit) return;
  shape.opened.push_back(art_->exit->bounds);
  shape.closed.append_range(art_->exit->leaves(static_cast<usize>(ward.exitFrame)));
}

void HospitalScene::blend(const Scene& previous, f32 amount) {
  const auto& before = dynamic_cast<const HospitalScene&>(previous).ward;
  const auto staff = std::min(ward.staff.size(), before.staff.size());
  for (usize index = 0; index < staff; ++index) {
    ward.staff[index].position = blendPosition(before.staff[index].position, ward.staff[index].position, amount);
    ward.staff[index].direction = blendDirection(before.staff[index].direction, ward.staff[index].direction, amount);
  }
  ward.vision.dizziness = glm::mix(before.vision.dizziness, ward.vision.dizziness, amount);
  for (usize index = 0; index < ward.vision.ghosts.size(); ++index) {
    auto& ghost = ward.vision.ghosts[index];
    ghost.offset = glm::mix(before.vision.ghosts[index].offset, ghost.offset, amount);
  }
}

Turn HospitalScene::step(SceneStage stage, const SceneWorld& world) {
  if (stage != SceneStage::Opening) return Turn::Open;
  // The world waits until the date is gone.
  world.date.step();
  if (world.date.black()) return Turn::Taken;
  if (art_->talk) stepBedsideTalk(world);
  else stepPlay(world);
  return Turn::Taken;
}

void HospitalScene::stepPlay(const SceneWorld& world) {
  const auto& input = world.input;
  // The click that ends the conversation belongs to it.
  const bool listening = world.talk.talking();
  world.talk.step(world.player, world.input);
  stepVision(world);
  stepStaff(world);
  stepElevators(world);
  stepExit(world);
  const bool held = listening || world.talk.talking() || ward.witness || world.state.story->over || world.ride;
  reachFurther(world.view, input.lookFurther ? 1.8F : 1.0F);
  if (ward.headache) {
    // He holds his head and neither walks nor turns. Rest helps.
    *ward.headache += headacheSpeed;
    ward.shake = std::min(6.0F, ward.shake + 0.25F);
    if (*ward.headache >= static_cast<f32>(art_->headache.size())) ward.headache.reset();
  } else {
    ward.shake = std::max(0.0F, ward.shake - 0.5F);
  }
  // The source adds the whole shake to the view in every step, so the picture only moves aside. Its random part is missing.
  if (ward.shake > 0) shakeCamera(world.state.effects, ward.shake + 0.5F);

  if (ward.outside()) {
    stepOutside(world, held ? PlayerInput{} : input);
  } else if (ward.unlocking) {
    stepUnlocking(world);
  } else {
    if (!held && !ward.headache) {
      walkDizzily(world, input.movement);
      if (input.acts()) reachOut(world);
    } else {
      world.player.velocity = {0, 0};
    }
    for (usize index = 0; index < world.state.doors.size(); ++index) {
      auto& door = world.state.doors[index];
      const bool quiet = std::abs(door.swingSpeed) < DoorState::quietSpeed;
      door.contactPlayer(world.room.doors[index], world.player.position, world.room.playerMask);
      if (quiet && std::abs(door.swingSpeed) > DoorState::quietSpeed) world.state.sounds.push_back(Sound::DoorOpen);
    }
    if (input.look && patientTurns()) {
      const auto aim = cursorOffset(world.view, *input.look);
      if (glm::length(aim) > 0.5F) world.player.facing = directionOf(aim);
    } else if (!input.look && patientTurns() && glm::length(input.movement) > 0 && !held) {
      world.player.facing = directionOf(input.movement);
    }
  }
  if (ward.checkpointWait > 0 && --ward.checkpointWait == 0 && !ward.witness) world.state.checkpoint = true;
  stepCamera(world);
}

// The picture turns like the deck of a ship, and its two ghosts drift away from it.
void HospitalScene::stepVision(const SceneWorld& world) {
  auto& vision = ward.vision;
  auto& random = world.state.effects.random;
  const auto level = vision.dizziness;
  const auto between = [&](f32 limit) { return std::uniform_real_distribution<f32>(-limit, limit)(random); };
  for (auto& ghost : vision.ghosts) {
    ghost.hue = std::fmod(ghost.hue + between(10 * level) + 255, 255.0F);
    for (auto* const axis : {&ghost.offset.x, &ghost.offset.y}) {
      *axis = chance(world.state.effects, 100) ? between(20 * level) : *axis + between(2 * level);
      // The walk of the ghosts has no end in the source. They stay near the picture here.
      *axis = std::clamp(*axis, -20 * level, 20 * level);
    }
  }
  if (vision.dizziness > restingDizziness) vision.dizziness = std::max(restingDizziness, vision.dizziness - (ward.headache ? 0.01F : 0.005F));
}

void HospitalScene::walkDizzily(const SceneWorld& world, glm::vec2 direction) {
  if (direction == glm::vec2(0)) {
    const auto rest = [](f32 speed) { return speed > 0 ? speed - acceleration : speed < -acceleration ? speed + acceleration : 0; };
    world.player.velocity = {rest(world.player.velocity.x), rest(world.player.velocity.y)};
  } else {
    // The keys follow the screen, whatever way the picture leans.
    world.player.velocity += acceleration * (glm::transpose(world.view.camera.rotation()) * glm::sign(direction));
  }
  const auto phase = static_cast<f32>(world.state.effects.ticks) * 3;
  const glm::vec2 drift{stagger * gm::cosine(phase), -stagger * gm::sine(phase)};
  world.player.velocity = glm::clamp(world.player.velocity, drift - walkSpeed, drift + walkSpeed);

  if (world.player.velocity == glm::vec2(0)) {
    world.player.stride = 0;
  } else {
    const auto pace = std::abs(world.player.velocity.x) + std::abs(world.player.velocity.y);
    world.player.stride = std::fmod(world.player.stride + std::min(0.3F, pace * 0.1F), static_cast<f32>(art_->legs.size()));
    ward.walkFrame = std::fmod(ward.walkFrame + pace * 0.05F, static_cast<f32>(art_->walk.size()));
    world.player.strideDirection = directionOf(world.player.velocity);
    if (ward.vision.dizziness < headacheDizziness) {
      ward.vision.dizziness += 0.01F;
    } else {
      world.player.velocity = {0, 0};
      world.player.stride = 0;
      ward.headache = 0;
      world.state.sounds.push_back(Sound::Tinnitus);
      return;
    }
  }
  if (placeFree(world.player, world.players().ground(), world.player.position + glm::vec2(world.player.velocity.x, 0))) world.player.position.x += world.player.velocity.x;
  if (placeFree(world.player, world.players().ground(), world.player.position + glm::vec2(0, world.player.velocity.y))) world.player.position.y += world.player.velocity.y;
}

// Either mouse button opens the window, takes the letter or the card, and opens the door with the card.
std::optional<UseAction> HospitalScene::reachable(const SceneFacts& facts) const {
  const auto& art = *art_;
  if (art.talk || ward.headache || ward.unlocking || ward.outside() || facts.talk.talking()) return std::nullopt;
  const auto body = collisionShape(facts.room.playerMask, facts.player.position);
  if (art.window && ward.window == HospitalState::WindowPhase::Closed && overlaps(body, art.window->touch)) return UseAction::Open;
  if (reachesHiddenLetter(facts.player, facts.room, facts.state)) return UseAction::Take;
  if (art.keycard && !ward.hasCard && overlaps(body, art.keycard->bounds)) return UseAction::Take;
  if (!art.lockedDoor || !ward.hasCard || !facts.state.doors[*art.lockedDoor].locked(facts.room.doors[*art.lockedDoor])) return std::nullopt;
  const auto& door = facts.room.doors[*art.lockedDoor];
  if (overlaps(collisionShape(door.mask, door.draw.position - glm::vec2(8, 0)), body)) return UseAction::Open;
  return std::nullopt;
}

void HospitalScene::reachOut(const SceneWorld& world) {
  const auto& art = *art_;
  const auto body = collisionShape(world.room.playerMask, world.player.position);
  if (art.window && ward.window == HospitalState::WindowPhase::Closed && overlaps(body, art.window->touch)) {
    ward.window = HospitalState::WindowPhase::Out;
    ward.windowFrame = 0;
    world.player.position = art.window->start;
    world.player.velocity = {0, 0};
    world.player.stride = 0;
    return;
  }
  if (takeHiddenLetter(world.player, world.players())) return;
  if (art.keycard && !ward.hasCard && overlaps(body, art.keycard->bounds)) {
    ward.hasCard = true;
    ward.checkpointWait = 1;
    world.state.sounds.push_back(Sound::PickUp);
    return;
  }
  if (!art.lockedDoor || !ward.hasCard || !world.state.doors[*art.lockedDoor].locked(world.room.doors[*art.lockedDoor])) return;
  const auto& door = world.room.doors[*art.lockedDoor];
  if (!overlaps(collisionShape(door.mask, door.draw.position - glm::vec2(8, 0)), collisionShape(world.room.playerMask, world.player.position))) return;
  // He stands in front of the lock.
  world.player.position = door.draw.position + glm::vec2(-16, 16);
  world.player.facing = 0;
  world.player.velocity = {0, 0};
  world.player.stride = 0;
  ward.unlocking = 0;
  world.state.sounds.push_back(Sound::Keycard);
}

void HospitalScene::stepUnlocking(const SceneWorld& world) {
  *ward.unlocking += unlockSpeed;
  if (*ward.unlocking < static_cast<f32>(art_->unlock.size() - 1)) return;
  ward.unlocking.reset();
  world.state.doors[*art_->lockedDoor].unlocked = true;
  world.room.updateGeometry(world.state);
}

void HospitalScene::stepOutside(const SceneWorld& world, const PlayerInput& input) {
  using Phase = HospitalState::WindowPhase;
  ++ward.windowSteps;
  world.player.facing = 180;
  switch (ward.window) {
    case Phase::Out:
      ward.windowFrame += 0.2F;
      if (ward.windowFrame < climbOutEnds) break;
      ward.window = Phase::Along;
      ward.windowFrame = 0;
      world.player.scaleY = 1;
      break;
    case Phase::Along: {
      if (input.movement.y != 0) {
        const bool down = input.movement.y > 0;
        const auto frames = static_cast<f32>(art_->window->walk.size());
        ward.windowFrame = std::fmod(ward.windowFrame + (down ? 0.2F : frames - 0.2F), frames);
        world.player.position.y = std::clamp(world.player.position.y + (down ? 1.0F : -1.0F), wallTop, wallBottom);
        world.player.scaleY = down ? 1.0F : -1.0F;
      }
      if (!input.acts() || world.player.position.y < wallBottom) break;
      ward.window = Phase::In;
      ward.windowFrame = 0;
      break;
    }
    case Phase::In:
      ward.windowFrame += 0.15F;
      if (ward.windowFrame < climbInEnds) break;
      ward.window = Phase::Open;
      world.player.position.x += 3;
      world.player.scaleY = 1;
      ward.checkpointWait = 2;
      break;
    default: break;
  }
}

void HospitalScene::stepStaff(const SceneWorld& world) {
  const auto& art = *art_;
  const auto free = [&](glm::vec2 place) {
    const auto shape = collisionShape(art.staffMask, place);
    return std::ranges::none_of(world.room.geometry(world.state).obstacles, [&](const auto& box) { return overlaps(shape, box); });
  };
  // Nobody sees the player outside of the window, on his way down or behind the front door. A trial can hide him as well.
  const bool hidden = ward.outside() || world.state.mercy > 0 || world.player.invulnerable || world.state.story->over || world.player.position.x < exitLine;
  for (usize index = 0; index < ward.staff.size(); ++index) {
    auto& person = ward.staff[index];
    const auto way = world.player.position - person.position;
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
      noticed = (glm::length(way) < policeHearing && world.player.position.x > corridor) ||
                (person.frame >= 3 && noticedFrom(world.player, world.players().ground(), person.position, art.staffMask, policeSight));
    } else {
      // scrPatrol: he goes straight ahead and turns where he gets no further. Doors do not stop him.
      for (i32 turn = 0; turn < 20 && !free(person.position); ++turn) {
        const auto aside = person.position + 4.0F * directionVector(person.direction + static_cast<f32>(turn) * 18);
        if (free(aside)) person.position = aside;
      }
      if (!free(person.position + 8.0F * directionVector(person.direction)) || std::abs(std::remainder(person.direction, 90.0F)) > 0.01F) {
        person.direction = std::fmod(person.direction + 10, 360.0F);
      }
      noticed = std::abs(std::remainder(directionOf(way) - person.direction, 360.0F)) <= 90 && noticedFrom(world.player, world.players().ground(), person.position, art.staffMask, doctorSight);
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
    if (person.police) world.talk.say(world.player, {.pages = texts().speeches->police_stops_patient, .face = Face::Police});
    else world.talk.say(world.player, {.pages = texts().speeches->doctor_stops_patient, .face = Face::Doctor});
  }
}

void HospitalScene::stepElevators(const SceneWorld& world) {
  constexpr f32 near = 96;
  constexpr f32 pull = 2;
  const auto shape = collisionShape(world.room.playerMask, world.player.position);
  for (usize index = 0; index < world.room.elevators.size(); ++index) {
    const auto& elevator = world.room.elevators[index];
    auto& state = world.state.elevators[index];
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
      const auto target = world.player.position + glm::clamp(elevator.floor.position - world.player.position, -pull, pull);
      if (placeFree(world.player, world.players().ground(), target)) world.player.position = target;
      if (ward.boardingWait > 0) {
        --ward.boardingWait;
      } else if (!ward.witness) {
        // In the source the elevator cuts off the words of a doctor, and the patient cannot move any more downstairs.
        world.ride = index;
        close();
      }
    } else if (glm::distance(world.player.position, elevator.floor.position) < near) {
      if (state.wait > 0) --state.wait;
      else open();
    } else {
      close();
      state.wait = 10;
    }
    if (state.open() != wasOpen) world.room.updateGeometry(world.state);
  }
}

// The glass doors of the entrance, and the way out of the hospital.
void HospitalScene::stepExit(const SceneWorld& world) {
  if (!art_->exit) return;
  constexpr f32 near = 80;
  const auto& doors = *art_->exit;
  const auto before = static_cast<usize>(ward.exitFrame);
  if (glm::distance(world.player.position, doors.bounds.center()) < near || world.player.position.x < exitLine) ward.exitFrame = std::min(9.0F, ward.exitFrame + 0.5F);
  else ward.exitFrame = std::max(0.0F, ward.exitFrame - 0.5F);
  if (static_cast<usize>(ward.exitFrame) != before) world.room.updateGeometry(world.state);
  if (world.player.position.x >= exitLine || ward.witness) return;
  // He walks out of the picture by himself.
  world.player.position.x -= exitSpeed;
  world.player.velocity = {0, 0};
  world.player.strideDirection = 180;
  world.player.stride = std::fmod(world.player.stride + 0.3F, static_cast<f32>(art_->legs.size()));
  ward.walkFrame = std::fmod(ward.walkFrame + 0.2F, static_cast<f32>(art_->walk.size()));
  ward.headache.reset();
  if (world.player.position.x < exitFade) world.state.story->over = true;
}

void HospitalScene::stepBedsideTalk(const SceneWorld& world) {
  const auto& talk = *art_->talk;
  const auto& words = *texts().speeches;
  struct Line {
    const std::vector<std::string>& pages;
    Face face;
  };
  const std::array lines{Line{words.police_asks, Face::Police}, Line{words.doctor_answers, Face::Doctor}, Line{words.police_insists, Face::Police},
                         Line{words.doctor_sighs, Face::Doctor}, Line{words.police_complains, Face::Police}, Line{words.doctor_doubts, Face::Doctor}};
  const bool speaks = world.talk.talking();
  world.talk.step(world.player, world.input);
  if (speaks) {
    const bool doctor = ward.words % 2 == 0;
    ward.speakerFrames[doctor ? 0 : 1] += 0.1F;
    frameSpeaker(world, (doctor ? talk.doctor : talk.police).front().position);
    const auto offset = (doctor ? talk.doctor : talk.police).front().position - framedCenter(world.room);
    world.view.camera.tilt(offset);
    return;
  }
  if (world.state.story->over || ward.wordWait-- > 0) return;
  ward.wordWait = pauseBetweenWords;
  if (ward.words < lines.size()) {
    world.talk.say(world.player, {.pages = lines[ward.words].pages, .face = lines[ward.words].face});
    ++ward.words;
  } else {
    world.state.story->over = true;
  }
}

void HospitalScene::stepCamera(const SceneWorld& world) const {
  const auto& input = world.input;
  if (world.talk.talking() && ward.witness) {
    frameSpeaker(world, ward.staff[*ward.witness].position);
  } else if (ward.window == HospitalState::WindowPhase::Along) {
    const auto offset = world.player.position - glm::vec2(world.room.scenery.camera.width, world.room.scenery.camera.height) * 0.5F;
    world.view.camera.center = glm::mix(world.view.camera.center, world.player.position - offset * 0.2F, 0.1F);
  } else if (!ward.outside()) {
    const auto ahead = input.lookFurther && input.look && !world.talk.talking() ? cursorOffset(world.view, *input.look) : 24.0F * directionVector(world.player.facing);
    world.view.camera.center = glm::mix(world.view.camera.center, world.player.position + ahead, 0.1F);
  }
  const auto level = ward.vision.dizziness;
  world.view.camera.angle = -20 * level * gm::sine(30 * level * gm::cosine(static_cast<f32>(world.state.effects.ticks) * 3));
}

void HospitalScene::draw(std::vector<SpriteDraw>& draws, const SceneFacts& facts) const {
  const auto& art = *art_;
  const auto ticks = static_cast<f32>(facts.state.effects.ticks);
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
  if (art.lockedDoor && ward.hasCard && !ward.unlocking && facts.state.doors[*art.lockedDoor].locked(facts.room.doors[*art.lockedDoor])) {
    arrow(facts.room.doors[*art.lockedDoor].draw.position + glm::vec2(sway - 12, 16), 90);
  }
  for (usize index = 0; index < ward.staff.size(); ++index) {
    const auto& person = ward.staff[index];
    const auto place = [&](SpriteDraw pose) {
      pose.position = person.position;
      pose.rotation = person.direction;
      return pose;
    };
    if (!person.police) {
      appendLight(draws, facts.state.effects, person.position, art.doctorWalk.front().depth, index + 1);
      appendWithShadow(draws, place(frameOf(art.doctorLegs, person.alarmed ? 0 : person.frame * 2)));
    }
    const auto& frames = person.police ? person.alarmed ? art.policePoint : art.policeRead : person.alarmed ? art.doctorPoint : art.doctorWalk;
    appendWithShadow(draws, place(frameOf(frames, person.frame)));
  }
}

std::optional<PlayerPose> HospitalScene::playerPose(const SceneFacts& facts) const {
  using Phase = HospitalState::WindowPhase;
  const auto& art = *art_;
  PlayerPose pose;
  if (art.talk) return pose;
  if (ward.outside()) {
    const auto& frames = ward.window == Phase::Out ? art.window->climbOut : ward.window == Phase::Along ? art.window->walk : art.window->climbIn;
    const auto& frame = frames[std::min(static_cast<usize>(ward.windowFrame), frames.size() - 1)];
    if (ward.window == Phase::Along) pose.parts.push_back({.sprite = &frame, .side = facts.player.scaleY});
    else pose.parts.push_back({.sprite = &frame, .direction = 180});
    return pose;
  }
  pose.light = 0.0F;
  // The room of the entrance has no patient among its objects, so its body is the ordinary player, at another depth.
  pose.lightDepth = art.walk.front().depth;
  if (!ward.headache) pose.parts.push_back({.sprite = &frameOf(art.legs, facts.player.stride), .direction = facts.player.strideDirection});
  const auto& frames = ward.headache ? art.headache : ward.unlocking ? art.unlock : art.walk;
  pose.parts.push_back({.sprite = &frameOf(frames, ward.headache ? *ward.headache : ward.unlocking ? *ward.unlocking : ward.walkFrame), .direction = facts.player.facing});
  return pose;
}

void HospitalScene::drawOver(std::vector<SpriteDraw>& draws, const SceneFacts& facts, glm::vec2 viewSize) const {
  if (art_->talk) return;
  const auto level = ward.vision.dizziness;
  const auto first = draws.size();
  appendTiles(draws, frameOf(art_->noise, static_cast<f32>(facts.state.effects.ticks) * 0.25F), viewSize);
  for (auto& tile : std::span(draws).subspan(first)) {
    tile.additive = true;
    tile.color = gm::pack(glm::mix(gm::black, gm::lightGray, std::min(1.0F, level * 0.5F)));
  }
  Conversation::appendBars(draws, viewSize, std::max(Conversation::closedBars, facts.talk.conversation ? facts.talk.conversation->bars() : 0));
}

}
