#include "Telephone.hpp"

#include "Palette.hpp"
#include "PlayerCombat.hpp"
#include "PlayerMovement.hpp"
#include "Texts.hpp"
#include "WalkSession.hpp"

namespace oh {
namespace {

constexpr i32 ringInterval = 200;

}

bool WalkSession::floorDone() const {
  return missionDone() || (onUpperFloor(room_->id) && remainingEnemies() == 0);
}

void WalkSession::telephoneHolds(SceneHold& hold) const {
  if (state_.telephone.call) hold.lit = true;
}

void WalkSession::stepTelephone() {
  if (!room_->telephone) return;
  auto& phone = state_.telephone;
  if (phone.call) {
    ++*phone.call;
    if (!talking()) phone.call.reset();
  }
  if (phone.answered || remainingEnemies() > 0 || dead()) return;
  if (phone.wait > 0) --phone.wait;
  if (phone.wait == 0 && phone.ringSteps++ % ringInterval == 0) state_.sounds.push_back(Sound::PhoneRing);
}

bool WalkSession::answerTelephone(const WalkInput& input) {
  if (!room_->telephone || !state_.telephone.rings() || executing() || player_.shield) return false;
  if (!(input.attackPressed || input.secondaryPressed || input.executePressed) || !overlaps(reach(), room_->telephone->bounds)) return false;
  if (player_.inventory.weapon != WeaponKind::None) letGoOfWeapon(player_, state_, 1);
  state_.telephone.answered = true;
  state_.telephone.call = 0;
  player_.attacking = false;
  player_.velocity = {0, 0};
  player_.secondaryHold = 0;
  state_.sounds.push_back(Sound::Phone);
  talk_.say(player_, {texts().speeches->phone_change_of_plans, Face::Phone});
  finishMission();
  return true;
}

void WalkSession::appendTelephoneDraws(std::vector<SpriteDraw>& draws) const {
  if (!room_->telephone) return;
  const auto& art = *room_->telephone;
  auto phone = art.frames[state_.telephone.call ? 1 : 0];
  auto shade = phone;
  shade.color = 0x80000000;
  draws.push_back(std::move(shade));
  phone.position -= glm::vec2(1, 1);
  draws.push_back(std::move(phone));
  if (!state_.telephone.rings()) return;
  auto arrow = art.arrow;
  arrow.position.y += 3 * gm::cosine(static_cast<f32>(state_.effects.ticks) * 8) - 12;
  draws.push_back(std::move(arrow));
}

}
