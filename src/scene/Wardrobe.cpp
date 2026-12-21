#include "Wardrobe.hpp"
#include "Talk.hpp"
#include "DateTitle.hpp"
#include "Palette.hpp"
#include "Player.hpp"
#include "PlayerInput.hpp"
#include "PlayerMovement.hpp"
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

xyz::polymorphic<Scene> WardrobeArt::start(RoomState&) const { return makeScene<WardrobeScene>(*this); }

// The clothes come with the will to go.
bool WardrobeScene::wearsGown(const Player& player) const { return !player.inventory.order; }

void WardrobeScene::hold(SceneHold& hold, const SceneFacts& facts) const {
  if (wardrobe.arrived == false || wardrobe.tearing) hold.player.limitTo(PlayerControl::Look);
  if (wearsGown(facts.player)) {
    hold.player.slowTo(2);
    hold.picture.paleSky = true;
  }
  if (art_->hasClothes() && wearsGown(facts.player) && !facts.player.inventory.order && !facts.talk.conversation) {
    // The basket opens, and then the clothes that fell out of it are there to take.
    const auto hand = reach(facts.player, facts.room);
    const auto body = collisionShape(facts.room.playerMask, facts.player.position);
    if (!wardrobe.emptied && overlaps(hand, art_->basket)) hold.picture.use = UseAction::Open;
    else if (wardrobe.emptied && wardrobe.wait == 0 && (overlaps(hand, art_->jacketBounds) || overlaps(body, art_->jacketBounds))) hold.picture.use = UseAction::Take;
  }
  // The arrows of a flat are hidden, but the dressed player has to know that he can go now.
  if (art_->hasClothes() && facts.player.inventory.order) hold.picture.showsWay = true;
}

void WardrobeScene::reshape(RoomShape& shape) const {
  if (art_->tape && wardrobe.tapeTorn) shape.opened.push_back(art_->tape->bounds);
}

std::optional<PlayerPose> WardrobeScene::playerPose(const SceneFacts& facts) const {
  const auto& player = facts.player;
  PlayerPose pose;
  if (wardrobe.tearing) {
    const auto& frames = art_->tape->tear;
    pose.parts.push_back({.sprite = &frames[std::min(static_cast<usize>(*wardrobe.tearing), frames.size() - 1)], .placed = true});
    return pose;
  }
  if (!wearsGown(player)) return std::nullopt;
  pose.light = player.muzzleLight;
  // The gown has fewer pictures of a stride.
  const auto share = player.stride / static_cast<f32>(facts.room.legs.size());
  const auto pick = [&](const std::vector<SpriteDraw>& frames) {
    return &frames[static_cast<usize>(share * static_cast<f32>(frames.size())) % frames.size()];
  };
  pose.parts.push_back({.sprite = pick(art_->legs), .direction = player.strideDirection});
  pose.parts.push_back({.sprite = pick(art_->gown), .direction = player.facing, .side = player.scaleY});
  return pose;
}

Turn WardrobeScene::step(SceneStage stage, const SceneWorld& world) {
  // He comes in from the street only when the day begins.
  if (!wardrobe.arrived) wardrobe.arrived = world.player.position != art_->entrance;
  if (stage != SceneStage::Talks || (world.date.shown() && *world.date.fade() >= 1)) return Turn::Open;
  if (!*wardrobe.arrived) comeHome(world);
  else if (art_->tape && !wardrobe.tapeTorn) tearTape(world);
  else if (art_->hasClothes() && wearsGown(world.player)) dress(world);
  return Turn::Open;
}

void WardrobeScene::comeHome(const SceneWorld& world) {
  auto& player = world.player;
  player.position.y -= arrivalSpeed;
  player.strideDirection = 90;
  player.stride = std::fmod(player.stride + 0.4F, static_cast<f32>(world.room.legs.size()));
  wardrobe.arrived = player.position.y <= arrivalLine;
}

void WardrobeScene::tearTape(const SceneWorld& world) {
  auto& player = world.player;
  const auto& tape = *art_->tape;
  if (wardrobe.tearing) {
    const bool heard = *wardrobe.tearing > tearSound;
    *wardrobe.tearing += tearSpeed;
    if (!heard && *wardrobe.tearing > tearSound) world.state.sounds.push_back(Sound::Box);
    if (*wardrobe.tearing < static_cast<f32>(tape.tear.size())) return;
    wardrobe.tearing.reset();
    wardrobe.tapeTorn = true;
    player.position = tape.whole.position + glm::vec2(16, -6);
    world.room.updateGeometry(world.state);
    return;
  }
  // The source waits until the player stands exactly in the middle. Here it is enough that he walks against it.
  const auto touch = collisionShape(world.room.playerMask, player.position + glm::vec2(0, 2));
  if (world.input.movement.y <= 0 || player.position.y > tape.bounds.top || !overlaps(touch, tape.bounds)) return;
  wardrobe.tearing = 1;
  player.velocity = {0, 0};
}

void WardrobeScene::dress(const SceneWorld& world) {
  const auto& art = *art_;
  const auto& input = world.input;
  if (wardrobe.emptied && wardrobe.wait > 0) --wardrobe.wait;
  if (!input.attackPressed && !input.secondaryPressed && !input.executePressed) return;
  const auto hand = reach(world.player, world.room);
  if (!wardrobe.emptied) {
    wardrobe.emptied = overlaps(hand, art.basket);
    return;
  }
  // The source takes a click at any place of the room.
  if (wardrobe.wait > 0 || (!overlaps(hand, art.jacketBounds) && !overlaps(collisionShape(world.room.playerMask, world.player.position), art.jacketBounds))) return;
  // Nobody has called. He knows himself where to go.
  world.player.inventory.order = true;
  world.state.startNoise(dressingNoise);
}

void WardrobeScene::draw(std::vector<SpriteDraw>& draws, const SceneFacts& facts) const {
  const auto& art = *art_;
  const auto append = [&](SpriteDraw pose, glm::vec2 shift) {
    auto shade = pose;
    shade.position += shift;
    shade.color = 0x80000000;
    draws.push_back(std::move(shade));
    draws.push_back(std::move(pose));
  };
  if (art.tape && wardrobe.tapeTorn) draws.push_back(art.tape->torn);
  else if (art.tape && !wardrobe.tearing) append(art.tape->whole, {2, 3});
  if (!art.hasClothes() || facts.player.inventory.order) return;
  const auto slide = 3 * gm::cosine(static_cast<f32>(facts.state.effects.ticks) * 4) - 12;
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
