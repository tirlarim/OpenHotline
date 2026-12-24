#include "Tutorial.hpp"
#include "Angles.hpp"
#include "Mission.hpp"
#include "Palette.hpp"
#include "Player.hpp"
#include "Talk.hpp"
#include "Texts.hpp"
#include <algorithm>
#include <cmath>

namespace oh {
namespace {

// The stages of objTutorialHobo.
enum TutorialStage { Arrive, Welcome, PunchSomebody, ExplainBat, UseBat, ExplainGun, UseGun, Farewell, Leave };

constexpr i32 tutorialPause = 30;

}

xyz::polymorphic<Scene> TutorialArt::start(RoomState&) const { return makeScene<TutorialScene>(*this); }

void TutorialScene::hold(SceneHold& hold, const SceneFacts& facts) const {
  hold.picture.glow = art_->position;
  hold.camera.speaker = brightLight(facts.room, facts.state).value_or(art_->position);
}

Turn TutorialScene::step(SceneStage at, const SceneWorld& world) {
  if (at == SceneStage::Talks && world.state.story) explain(world);
  return Turn::Open;
}

void TutorialScene::explain(const SceneWorld& world) {
  const auto turn = std::remainder(directionOf(world.player.position - art_->position) - angle, 360.0F);
  angle += std::clamp(turn, -5.0F, 5.0F);

  const auto unlockDoors = [&](auto&& chosen) {
    for (usize index = 0; index < world.state.doors.size(); ++index) {
      if (chosen(world.room.doors[index])) world.state.doors[index].unlocked = true;
    }
    world.room.updateGeometry(world.state);
  };
  // Counts the steps while the condition holds.
  const auto waited = [&] { return wait-- <= 0; };
  const auto next = [&](i32 following) {
    stage = following;
    wait = tutorialPause;
  };
  const auto speakerX = art_->position.x;
  switch (stage) {
    case Arrive:
      if (!waited()) break;
      world.talk.say(world.player, {.pages = texts().speeches->tutorial_welcome, .face = Face::Hobo, .gamepadPages = texts().speeches->tutorial_welcome_gamepad});
      next(Welcome);
      break;
    case Welcome:
      if (!world.talk.talking()) next(PunchSomebody);
      break;
    case PunchSomebody:
      if (remainingEnemies(world.state) >= 3 || world.player.execution || !waited()) break;
      world.talk.say(world.player, {.pages = texts().speeches->tutorial_bat, .face = Face::Hobo, .gamepadPages = texts().speeches->tutorial_bat_gamepad});
      aimLight(world.room, world.state, gm::red, 1);
      next(ExplainBat);
      break;
    case ExplainBat:
      if (world.talk.talking()) break;
      aimLight(world.room, world.state, gm::red, 0.8F);
      unlockDoors([&](const DoorDefinition& door) { return !door.horizontal && door.draw.position.x > speakerX; });
      next(UseBat);
      break;
    case UseBat:
      if (remainingEnemies(world.state) >= 2 || world.player.execution || !waited()) break;
      world.talk.say(world.player, {.pages = texts().speeches->tutorial_gun, .face = Face::Hobo, .gamepadPages = texts().speeches->tutorial_gun_gamepad});
      aimLight(world.room, world.state, gm::aqua, 1);
      next(ExplainGun);
      break;
    case ExplainGun:
      if (world.talk.talking()) break;
      aimLight(world.room, world.state, gm::aqua, 0.8F);
      // GMX opens the yellow room in the first step of the next stage.
      unlockDoors([](const DoorDefinition&) { return true; });
      next(UseGun);
      break;
    case UseGun:
      if (world.player.inventory.weapon == WeaponKind::Shotgun) aimLight(world.room, world.state, gm::yellow, 0.8F);
      if (remainingEnemies(world.state) > 0 || world.player.execution) break;
      world.talk.say(world.player, {.pages = texts().speeches->tutorial_farewell, .face = Face::Hobo, .gamepadPages = texts().speeches->tutorial_farewell_gamepad});
      next(Farewell);
      break;
    case Farewell:
      if (world.talk.talking()) break;
      world.state.story->over = true;
      stage = Leave;
      break;
    default: break;
  }
}

void TutorialScene::draw(std::vector<SpriteDraw>& draws, const SceneFacts& facts) const {
  const auto ticks = static_cast<f32>(facts.state.effects.ticks);
  auto pose = art_->frames[facts.talk.talking() ? static_cast<usize>(ticks * 0.1F) % art_->frames.size() : 0];
  pose.position = art_->position;
  pose.rotation = angle;
  draws.push_back(std::move(pose));

  const auto bob = 3 * gm::cosine(ticks * 8);
  const auto arrow = [&](glm::vec2 position) {
    auto sign = art_->arrow;
    sign.position = position + glm::vec2(0, bob);
    draws.push_back(std::move(sign));
  };
  const auto overWeapon = [&](WeaponKind kind) {
    for (const auto& weapon : facts.state.weapons) {
      if (weapon.kind == kind && weapon.speed == 0) arrow(weapon.position - glm::vec2(0, 6));
    }
  };
  if (stage == ExplainBat || stage == UseBat) overWeapon(WeaponKind::Bat);
  if (stage == ExplainGun || stage == UseGun) overWeapon(WeaponKind::Shotgun);
  if (stage == UseGun) {
    for (const auto& enemy : facts.state.enemies) {
      if (enemy.active && !enemy.corpse && !enemy.knockedOut) arrow({enemy.position.x, 208});
    }
  }
}

}
