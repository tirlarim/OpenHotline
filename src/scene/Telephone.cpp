#include "Telephone.hpp"
#include "Mission.hpp"
#include "Palette.hpp"
#include "PlayerCombat.hpp"
#include "PlayerMovement.hpp"
#include "Talk.hpp"
#include "Texts.hpp"

namespace oh {
namespace {

constexpr i32 ringInterval = 200;

}

xyz::polymorphic<Scene> TelephoneArt::start(RoomState&) const { return makeScene<TelephoneScene>(*this); }

void TelephoneScene::hold(SceneHold& hold, const SceneFacts& facts) const {
  if (phone.call) hold.picture.lit = true;
  if (reachesPhone(facts.player, facts.room)) hold.picture.use = UseAction::Phone;
}

bool TelephoneScene::reachesPhone(const Player& player, const Room& room) const {
  return phone.rings() && !player.execution && !player.shield && overlaps(reach(player, room), art_->bounds);
}

std::optional<PlayerPose> TelephoneScene::playerPose(const SceneFacts& facts) const {
  if (!phone.call) return std::nullopt;
  PlayerPose pose;
  call(pose, facts.room, facts.player, art_->call, *phone.call);
  return pose;
}

Turn TelephoneScene::step(SceneStage stage, const SceneWorld& world) {
  if (stage == SceneStage::Fixtures) ring(world);
  return stage == SceneStage::Press && answer(world) ? Turn::Taken : Turn::Open;
}

void TelephoneScene::ring(const SceneWorld& world) {
  if (phone.call) {
    ++*phone.call;
    if (!world.talk.talking()) phone.call.reset();
  }
  if (phone.answered || remainingEnemies(world.state) > 0 || world.player.death) return;
  if (phone.wait > 0) --phone.wait;
  if (phone.wait == 0 && phone.ringSteps++ % ringInterval == 0) world.state.sounds.push_back(Sound::PhoneRing);
}

bool TelephoneScene::answer(const SceneWorld& world) {
  const auto& input = world.input;
  if (!(input.attackPressed || input.secondaryPressed || input.executePressed) || !reachesPhone(world.player, world.room)) return false;
  if (world.player.inventory.weapon != WeaponKind::None) letGoOfWeapon(world.player, world.state, 1);
  phone.answered = true;
  phone.call = 0;
  world.player.attacking = false;
  world.player.velocity = {0, 0};
  world.player.secondaryHold = 0;
  world.state.sounds.push_back(Sound::Phone);
  world.talk.say(world.player, {texts().speeches->phone_change_of_plans, Face::Phone});
  world.state.missionDone = true;
  return true;
}

void TelephoneScene::draw(std::vector<SpriteDraw>& draws, const SceneFacts& facts) const {
  const auto& art = *art_;
  auto receiver = art.frames[phone.call ? 1 : 0];
  auto shade = receiver;
  shade.color = 0x80000000;
  draws.push_back(std::move(shade));
  receiver.position -= glm::vec2(1, 1);
  draws.push_back(std::move(receiver));
  if (!phone.rings()) return;
  auto arrow = art.arrow;
  arrow.position.y += 3 * gm::cosine(static_cast<f32>(facts.state.effects.ticks) * 8) - 12;
  draws.push_back(std::move(arrow));
}

}
