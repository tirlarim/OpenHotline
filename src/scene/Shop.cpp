#include "Shop.hpp"

#include "Angles.hpp"
#include "Effects.hpp"
#include "Palette.hpp"
#include "Player.hpp"
#include "PlayerMovement.hpp"
#include "Talk.hpp"
#include "Texts.hpp"
#include "errors/RuntimeError.hpp"

#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>
#include <random>

namespace oh {
namespace {

// The barkeeper puts the glass down in the 21st frame of his animation, and it slides for a quarter of a second.
constexpr f32 serveSpeed = 0.1F;
constexpr i32 drinkAppears = 210;
constexpr i32 drinkStops = drinkAppears + 15;

constexpr f32 dogSight = 40;
// The last frame in which the men at the table look at the player.
constexpr f32 awake = 5;
constexpr f32 wakeSpeed = 0.2F;

Speech clerkTalk(RoomId shop) {
  switch (shop) {
    case RoomId::SecondBar: return {texts().speeches->sad_barkeeper, Face::Barkeeper};
    case RoomId::ThirdBar: return {texts().speeches->bar_stranger, Face::Assassin};
    case RoomId::Bar: return {texts().speeches->barkeeper, Face::Barkeeper};
    case RoomId::PizzaShop: return {texts().speeches->pizza_clerk, Face::Cook};
    case RoomId::SecondPizzaShop: return {texts().speeches->gloomy_cook, Face::Cook};
    case RoomId::ThirdPizzaShop: return {texts().speeches->cook_killer, Face::Assassin};
    case RoomId::ThirdVideoStore: return {texts().speeches->familiar_stranger, Face::Assassin};
    case RoomId::SecondVideoStore: return {texts().speeches->excited_clerk, Face::VideoClerk};
    case RoomId::VideoStore: return {texts().speeches->video_clerk, Face::VideoClerk};
    case RoomId::Store: return {texts().speeches->store_clerk, Face::Clerk};
    case RoomId::SecondStore: return {texts().speeches->worried_clerk, Face::Clerk};
    default: throw RuntimeError("The clerk in {} has nothing to say", roomName(shop));
  }
}

// Space works like the mouse buttons wherever nobody fights.
bool acts(const WalkInput& input) {
  return input.attackPressed || input.secondaryPressed || input.executePressed;
}

// The shadow stays where it is, and the thing itself floats over it.
void appendFloatingOver(std::vector<SpriteDraw>& draws, SpriteDraw pose, f32 lift) {
  auto shadow = pose;
  shadow.color = 0x80000000;
  draws.push_back(std::move(shadow));
  pose.position += glm::vec2(lift);
  draws.push_back(std::move(pose));
}

}

xyz::polymorphic<Scene> ShopArt::start(WalkRoomState& state) const {
  auto scene = makeScene<ShopScene>(*this);
  // objVictimWall removes itself and the others in one case of four.
  if (!gang.empty() && std::uniform_int_distribution<i32>(0, 3)(state.random) > 0) dynamic_cast<ShopScene&>(*scene).shop.threat = ShopState::Threat::Present;
  return scene;
}

void ShopArt::depths(std::vector<i32>& depths) const {
  if (!clerk.empty()) depths.push_back(clerk.front().depth);
  if (!deadTable.empty()) depths.push_back(deadTable.front().depth);
  for (const auto* list : {&threat, &murder, &floor}) {
    for (const auto& decoration : *list) depths.push_back(decoration.frames.front().depth);
  }
}

void ShopScene::hold(SceneHold& hold, const SceneFacts& facts) const { hold.speaker = shop.tableMet ? art_->deadTable.front().position : facts.player.position; }

void ShopScene::reshape(RoomShape& shape) const {
  if (shop.threat == ShopState::Threat::Present) return;
  std::ranges::copy_if(art_->gang, std::back_inserter(shape.opened), [&](const CollisionBox& box) { return shop.threat == ShopState::Threat::None || box != art_->victim; });
}

bool ShopScene::giftReady() const { return art_->givesAway() && (art_->serve.empty() || shop.serveSteps >= drinkStops); }

Turn ShopScene::step(SceneStage stage, const SceneWorld& world) {
  if (stage == SceneStage::Talks) serve(world);
  return Turn::Open;
}

void ShopScene::serve(const SceneWorld& world) {
  const auto& input = world.input;
  const auto& art = *art_;
  if (!art.talks) {
    shop.greeted = shop.greeted || (acts(input) && !world.talk.conversation && overlaps(collisionShape(world.room.playerMask, world.player.position), art.counter));
    return;
  }
  stepThreat(world);
  if (shop.greeted && !world.talk.conversation && !art.serve.empty()) ++shop.serveSteps;
  meetDogOwner(world);
  passDeadTable(world);
  if (!acts(input) || world.talk.conversation) return;
  if (!shop.greeted) {
    if (!overlaps(collisionShape(world.room.playerMask, world.player.position), art.counter)) return;
    shop.greeted = true;
    world.talk.say(world.player, clerkTalk(world.room.id));
  } else if (!shop.giftTaken && giftReady() && overlaps(reach(world.player, world.room), art.giftBounds)) {
    shop.giftTaken = true;
    world.state.sounds.push_back(Sound::PickUp);
  }
}

void ShopScene::stepThreat(const SceneWorld& world) {
  if (shop.threat != ShopState::Threat::Present) return;
  // The man with the cigarette breathes out at the end of his animation.
  for (const auto& decoration : art_->threat) {
    if (!decoration.smokes) continue;
    const auto cycle = static_cast<i32>(decoration.pause + static_cast<f32>(decoration.frames.size()) / decoration.frameSpeed);
    const auto passed = world.state.effects.ticks + static_cast<i32>(decoration.firstFrame / decoration.frameSpeed);
    if (passed % cycle == cycle - 1) exhaleSmoke(world.state.effects, decoration.frames.front().position, decoration.frames.front().rotation);
  }
  if (!shop.greeted || world.talk.conversation) return;
  shop.threat = ShopState::Threat::Over;
  world.room.updateGeometry(world.state);
}

// objDogPetCorpse sits in front of the pizza shop. First he speaks, and after a short silence his dog.
void ShopScene::meetDogOwner(const SceneWorld& world) {
  if (!art_->deadMan || world.talk.talking()) return;
  using DeadMan = ShopState::DeadMan;
  if (shop.deadMan == DeadMan::Silent && glm::distance(world.player.position, *art_->deadMan) < dogSight) {
    shop.deadMan = DeadMan::Spoke;
    world.talk.say(world.player, {texts().speeches->dog_owner, Face::DogOwner});
  } else if (shop.deadMan == DeadMan::Spoke && shop.dogWait-- == 0) {
    shop.deadMan = DeadMan::Over;
    world.talk.say(world.player, {texts().speeches->dead_dog, Face::DeadDog});
  }
}

void ShopScene::passDeadTable(const SceneWorld& world) {
  if (art_->deadTable.empty()) return;
  const auto place = art_->deadTable.front().position;
  // They speak only to somebody who was sent away from the counter.
  if (shop.greeted && !shop.tableMet && !world.talk.talking() && world.player.position.x > place.x) {
    shop.tableMet = true;
    world.talk.say(world.player, {texts().speeches->dead_drinker, Face::DeadDrinker});
  }
  shop.tablePose = std::clamp(shop.tablePose + (shop.tableMet && world.talk.talking() ? wakeSpeed : -wakeSpeed), 0.0F, awake);
}

void ShopScene::draw(std::vector<SpriteDraw>& draws, const SceneFacts& facts) const {
  const auto& art = *art_;
  const auto ticks = static_cast<f32>(facts.state.effects.ticks);
  const auto serving = static_cast<usize>(static_cast<f32>(shop.serveSteps) * serveSpeed);
  const auto& clerk = shop.serveSteps > 0 && serving < art.serve.size() ? art.serve[serving]
                                                                          : art.clerk[static_cast<usize>(ticks * art.clerkSpeed) % art.clerk.size()];
  appendFloatingOver(draws, clerk, -1);
  if (!shop.greeted) {
    auto arrow = art.arrow;
    arrow.position = clerk.position + art.front * (16 - 3 * gm::cosine(ticks * 8));
    arrow.rotation = directionOf(art.front) - 90;
    draws.push_back(std::move(arrow));
  }
  if (shop.threat != ShopState::Threat::None) {
    for (const auto& decoration : art.floor) appendDecoration(draws, decoration, facts.state.effects.ticks);
    for (const auto& decoration : shop.threat == ShopState::Threat::Present ? art.threat : art.murder) appendDecoration(draws, decoration, facts.state.effects.ticks);
  }
  if (!art.deadTable.empty()) {
    const auto& pose = art.deadTable[static_cast<usize>(shop.tablePose)];
    auto shade = pose;
    shade.position += glm::vec2(2, 3);
    shade.color = 0x80000000;
    draws.push_back(std::move(shade));
    draws.push_back(pose);
  }
  drawGift(draws, facts);
}

void ShopScene::drawGift(std::vector<SpriteDraw>& draws, const SceneFacts& facts) const {
  const auto& art = *art_;
  const auto ticks = static_cast<f32>(facts.state.effects.ticks);
  if (!art.givesAway() || shop.giftTaken || (!art.serve.empty() && shop.serveSteps < drinkAppears)) return;
  if (!giftReady()) {
    auto drink = art.gift;
    const auto left = static_cast<f32>(drinkStops - shop.serveSteps);
    drink.position.y -= 0.05F * left * (left - 1);
    appendFloatingOver(draws, std::move(drink), -0.3F);
    return;
  }
  const bool offered = shop.greeted && !facts.talk.conversation;
  if (!offered) {
    appendFloatingOver(draws, art.gift, -0.3F);
    return;
  }
  appendTreasure(draws, art.gift, ticks * 4);
  auto arrow = art.arrow;
  arrow.position = art.gift.position + art.giftSide * (12 + 4 * gm::cosine(ticks * 8));
  arrow.rotation = directionOf(-art.giftSide) + 90;
  draws.push_back(std::move(arrow));
}

}
