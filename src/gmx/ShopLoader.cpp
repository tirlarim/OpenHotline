#include "ShopLoader.hpp"

#include "scene/Shop.hpp"

#include <algorithm>
#include <array>
#include <string_view>
#include <utility>

namespace oh::gmx {

ShopArt& ShopLoader::art() {
  if (!shop_) shop_ = std::make_shared<ShopArt>();
  return *shop_;
}

bool ShopLoader::place(RoomInstance& instance, const RoomDraft& draft) {
  auto& room = draft.room;
  if (room.id == RoomId::ThirdPizzaShop && instance.name == "objDogPetCorpse") {
    art().deadMan = instance.draw.position;
    return false;
  }
  if (instance.name == "objDeadTable") {
    auto& table = art().deadTable;
    table = draft.resources.animation(instance.sprite, instance.draw.depth);
    for (auto& frame : table) frame.position = instance.draw.position;
    for (auto* const list : {&room.obstacles, &room.lowObstacles, &room.furniture}) list->push_back(draft.maskBounds(instance));
    return true;
  }
  if (!inShop(room.id)) return false;
  // The clerks and what they give away.
  constexpr std::array<std::string_view, 12> things{"objNicklasStore", "objSixpack", "objChipsBag", "objNicklasPizza", "objPizzaTake", "objNicklasVHS",
                                                    "objVHSTake", "objNicklasBar", "objNicklasStoreSpecial", "objAssassinPizza", "objAssassinVHS", "objAssassinBar"};
  if (std::ranges::contains(things, instance.name)) {
    placeClerk(instance, draft);
    return true;
  }
  if (instance.name != "objVictimWall" && !instance.name.starts_with("objETaunt")) return false;
  placeThreat(instance, draft);
  return true;
}

void ShopLoader::placeClerk(const RoomInstance& instance, const RoomDraft& draft) {
  auto& shop = art();
  // He warns the player about somebody who is not there.
  if (draft.room.id == RoomId::ThirdStore) shop.talks = false;
  const auto& draw = instance.draw;
  shop.arrow = draft.resources.animation("sprArrow", draw.depth).front();
  const bool pizza = draft.room.id == RoomId::PizzaShop || draft.room.id == RoomId::SecondPizzaShop || draft.room.id == RoomId::ThirdPizzaShop;
  const bool video = draft.room.id == RoomId::VideoStore || draft.room.id == RoomId::SecondVideoStore || draft.room.id == RoomId::ThirdVideoStore;
  if (instance.name == "objSixpack" || instance.name == "objChipsBag" || instance.name == "objPizzaTake" || instance.name == "objVHSTake") {
    // Each gift turns by a random angle. A fixed one looks the same on every visit.
    shop.gift = draw;
    shop.gift.rotation = 20;
    draft.resources.setSprite(shop.gift, instance.sprite, 0);
    shop.giftBounds = draft.maskBounds(instance);
    shop.giftSide = pizza ? glm::vec2(0, 1) : instance.name == "objChipsBag" ? glm::vec2(-1, 0) : glm::vec2(1, 0);
    return;
  }
  shop.clerk = draft.resources.animation(instance.sprite, draw.depth);
  for (auto& frame : shop.clerk) frame.position = draw.position;
  const bool bar = draft.room.id == RoomId::Bar || draft.room.id == RoomId::SecondBar;
  if (bar) {
    shop.serve = draft.resources.animation("sprNicklasServe", draw.depth);
    for (auto& frame : shop.serve) frame.position = draw.position;
    const auto& drink = draft.resources.object("objDrink");
    shop.gift = draft.resources.animation(drink.sprite, drink.depth).front();
    // The glass slides a little over the bar before it stops here.
    shop.gift.position = draw.position + glm::vec2(-10, 24.5F);
    shop.gift.rotation = 20;
    shop.giftBounds = placedMask(draft.resources.sprite(drink.sprite).mask, shop.gift);
    shop.giftSide = {0, 1};
  }
  // A stranger stands behind the bar on the third visit.
  const bool facesDown = pizza || bar || instance.name == "objAssassinBar";
  shop.clerkSpeed = instance.name == "objAssassinVHS" ? 0.125F : facesDown ? 0.1F : video ? 0.2F : 0.15F;
  shop.front = facesDown ? glm::vec2(0, 1) : video ? glm::vec2(1, 0) : glm::vec2(0, -1);
  // He looks for the player 32 pixels in front of himself, on the other side of the counter.
  shop.counter = draft.maskBounds(instance);
  const auto reach = 32.0F * shop.front;
  shop.counter = {shop.counter.left + reach.x, shop.counter.top + reach.y, shop.counter.right + reach.x, shop.counter.bottom + reach.y};
}

void ShopLoader::placeThreat(const RoomInstance& instance, const RoomDraft& draft) {
  auto& shop = art();
  const auto& draw = instance.draw;
  const bool victim = instance.name == "objVictimWall";
  const auto placed = [&](std::string_view sprite) {
    auto frames = draft.resources.animation(sprite, draw.depth);
    for (auto& frame : frames) {
      frame.position = draw.position;
      frame.rotation = draw.rotation;
    }
    return frames;
  };
  auto frames = placed(instance.sprite);
  if (victim) {
    // He has two ways to squirm and waits between them.
    frames.insert(frames.end(), static_cast<usize>(instance.pause * instance.frameSpeed), SpriteDraw(frames.front()));
    const auto other = placed("sprVictimWall2");
    frames.insert(frames.end(), other.begin(), other.end());
    shop.murder.push_back({.frames = placed("sprVictimDead"), .firstFrame = 0, .frameSpeed = 0, .shadow = instance.shadow});
  }
  // Each of them starts at his own time.
  const auto start = victim ? 0.0F : static_cast<f32>(shop.gang.size() * 7);
  shop.threat.push_back({.frames = std::move(frames), .firstFrame = start, .frameSpeed = instance.frameSpeed, .shadow = instance.shadow,
                         .pause = instance.pause, .smokes = instance.name == "objETauntSmoke"});
  const auto bounds = draft.maskBounds(instance);
  draft.room.obstacles.push_back(bounds);
  draft.room.lowObstacles.push_back(bounds);
  shop.gang.push_back(bounds);
  if (victim) shop.victim = bounds;
}

// objVictimWall hides two layers of tiles: the floor below him, and the blood until he is dead.
void ShopLoader::takeTiles(const RoomDraft& draft) {
  if (!shop_ || shop_->gang.empty()) return;
  constexpr i32 bloodDepth = 1001;
  constexpr i32 floorDepth = 1003;
  std::erase_if(draft.room.scenery.draws, [&](SpriteDraw& draw) {
    if (draw.depth != bloodDepth && draw.depth != floorDepth) return false;
    auto& list = draw.depth == bloodDepth ? shop_->murder : shop_->floor;
    draft.resources.addDepth(draw.depth);
    list.push_back({.frames = {std::move(draw)}, .firstFrame = 0, .frameSpeed = 0});
    return true;
  });
}

std::shared_ptr<const SceneArt> ShopLoader::finish(const RoomDraft&) { return std::move(shop_); }

}
