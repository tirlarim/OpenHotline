#include "Wardrobe.hpp"

#include "Palette.hpp"
#include "PlayerMovement.hpp"
#include "WalkSession.hpp"

#include <glm/common.hpp>

#include <cmath>

namespace oh {
namespace {

// objPlayerMouseHouse walks up to this line in the hall.
constexpr f32 arrivalLine = 224;
constexpr f32 arrivalSpeed = 2;

constexpr f32 tearSpeed = 0.2F;
constexpr f32 tearSound = 11;

constexpr i32 dressingNoise = 10;

}

bool WalkSession::wearsGown() const {
  return room_->wardrobe && !player_.inventory.order;
}

void WalkSession::wardrobeHolds(SceneHold& hold) const {
  if (!state_.wardrobe) return;
  if (!state_.wardrobe->arrived || state_.wardrobe->tearing) hold.locked = hold.looks = true;
  if (wearsGown()) hold.slowTo(2);
}

void WalkSession::stepWardrobe(const WalkInput& input, bool acts) {
  if (!state_.wardrobe || (date_.shown() && *date_.fade() >= 1)) return;
  auto& wardrobe = *state_.wardrobe;
  const auto& art = *room_->wardrobe;
  if (!wardrobe.arrived) {
    player_.position.y -= arrivalSpeed;
    player_.strideDirection = 90;
    player_.stride = std::fmod(player_.stride + 0.4F, static_cast<f32>(room_->legs.size()));
    wardrobe.arrived = player_.position.y <= arrivalLine;
    return;
  }
  if (art.tape && !wardrobe.tapeTorn) {
    const auto& tape = *art.tape;
    if (wardrobe.tearing) {
      const bool heard = *wardrobe.tearing > tearSound;
      *wardrobe.tearing += tearSpeed;
      if (!heard && *wardrobe.tearing > tearSound) state_.sounds.push_back(Sound::Box);
      if (*wardrobe.tearing < static_cast<f32>(tape.tear.size())) return;
      wardrobe.tearing.reset();
      wardrobe.tapeTorn = true;
      player_.position = tape.whole.position + glm::vec2(16, -6);
      room_->updateGeometry(state_);
      return;
    }
    // The source waits until the player stands exactly in the middle. Here it is enough that he walks against it.
    const auto touch = collisionShape(room_->playerMask, player_.position + glm::vec2(0, 2));
    if (input.movement.y <= 0 || player_.position.y > tape.bounds.top || !overlaps(touch, tape.bounds)) return;
    wardrobe.tearing = 1;
    player_.velocity = {0, 0};
    return;
  }
  if (!art.hasClothes() || player_.inventory.order) return;
  if (wardrobe.emptied && wardrobe.wait > 0) --wardrobe.wait;
  if (!acts) return;
  if (!wardrobe.emptied) {
    wardrobe.emptied = overlaps(reach(player_, *room_), art.basket);
    return;
  }
  // The source takes a click at any place of the room.
  if (wardrobe.wait > 0 || (!overlaps(reach(player_, *room_), art.jacketBounds) && !overlaps(collisionShape(room_->playerMask, player_.position), art.jacketBounds))) return;
  // Nobody has called. He knows himself where to go.
  player_.inventory.order = true;
  state_.startNoise(dressingNoise);
}

void WalkSession::appendWardrobeDraws(std::vector<SpriteDraw>& draws) const {
  if (!state_.wardrobe) return;
  const auto& art = *room_->wardrobe;
  const auto& wardrobe = *state_.wardrobe;
  const auto append = [&](SpriteDraw pose, glm::vec2 shift) {
    auto shade = pose;
    shade.position += shift;
    shade.color = 0x80000000;
    draws.push_back(std::move(shade));
    draws.push_back(std::move(pose));
  };
  if (art.tape && wardrobe.tapeTorn) draws.push_back(art.tape->torn);
  else if (art.tape && !wardrobe.tearing) append(art.tape->whole, {2, 3});
  if (!art.hasClothes() || player_.inventory.order) return;
  const auto slide = 3 * gm::cosine(static_cast<f32>(state_.effects.ticks) * 4) - 12;
  auto arrow = art.arrow;
  const auto point = [&](glm::vec2 place) {
    arrow.position = place + glm::vec2(slide, 0);
    draws.push_back(arrow);
  };
  if (!wardrobe.emptied) {
    point(art.arrow.position);
    return;
  }
  append(art.trousers, {1, 1});
  append(art.jacket, {1, 1});
  point(art.jacket.position);
}

}
