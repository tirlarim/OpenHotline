#include "Corpses.hpp"

#include "Texts.hpp"
#include "WalkSession.hpp"

#include <glm/geometric.hpp>

#include <algorithm>

namespace oh {
namespace {

constexpr f32 dogSight = 40;
constexpr f32 kitchenSight = 80;
// The last frame in which the men at the table look at the player.
constexpr f32 awake = 5;
constexpr f32 wakeSpeed = 0.2F;

}

void WalkSession::meetKitchenCorpse() {
  auto& story = *state_.story;
  if (!room_->kitchenCorpse || story.corpseMet || talking()) return;
  if (glm::distance(player_.position, room_->kitchenCorpse->position) >= kitchenSight) return;
  story.corpseMet = true;
  talk_.say(player_, {texts().speeches->kitchen_corpse, Face::KitchenCorpse});
}

// objDogPetCorpse sits in front of the pizza shop. First he speaks, and after a short silence his dog.
void WalkSession::meetDogOwner() {
  if (!room_->shop->deadMan || talking()) return;
  using DeadMan = StoryState::DeadMan;
  auto& story = *state_.story;
  if (story.deadMan == DeadMan::Silent && glm::distance(player_.position, *room_->shop->deadMan) < dogSight) {
    story.deadMan = DeadMan::Spoke;
    talk_.say(player_, {texts().speeches->dog_owner, Face::DogOwner});
  } else if (story.deadMan == DeadMan::Spoke && story.dogWait-- == 0) {
    story.deadMan = DeadMan::Over;
    talk_.say(player_, {texts().speeches->dead_dog, Face::DeadDog});
  }
}

void WalkSession::passDeadTable() {
  if (!room_->deadTable) return;
  auto& story = *state_.story;
  const auto place = room_->deadTable->frames.front().position;
  // They speak only to somebody who was sent away from the counter.
  if (story.greeted && !story.corpseMet && !talking() && player_.position.x > place.x) {
    story.corpseMet = true;
    talk_.say(player_, {texts().speeches->dead_drinker, Face::DeadDrinker});
  }
  story.pose = std::clamp(story.pose + (story.corpseMet && talking() ? wakeSpeed : -wakeSpeed), 0.0F, awake);
}

void WalkSession::appendDeadTableDraws(std::vector<SpriteDraw>& draws) const {
  if (!room_->deadTable || !state_.story) return;
  const auto& pose = room_->deadTable->frames[static_cast<usize>(state_.story->pose)];
  auto shade = pose;
  shade.position += glm::vec2(2, 3);
  shade.color = 0x80000000;
  draws.push_back(std::move(shade));
  draws.push_back(pose);
}

}
