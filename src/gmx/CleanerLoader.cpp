#include "CleanerLoader.hpp"

#include "scene/Janitors.hpp"

#include <string_view>
#include <utility>

namespace oh::gmx {

bool CleanerLoader::place(RoomInstance& instance, const RoomDraft& draft) {
  const bool computer = instance.name == "objJanitorComputer";
  if ((!computer && instance.name != "objJanitorNotice") || !withBiker(draft.room.id)) return false;
  auto& resources = draft.resources;
  auto& room = draft.room;
  const auto& draw = instance.draw;
  const auto art = [&](std::string_view sprite) { return resources.animation(sprite, draw.depth); };
  if (!cleaner_) cleaner_ = std::make_shared<CleanerArt>();
  if (computer) {
    auto& terminal = cleaner_->terminal;
    terminal.position = draw.position;
    terminal.seat = draw.position - glm::vec2(0, 21);
    terminal.touch = draft.maskBounds(instance);
    terminal.touch.top -= 8;
    terminal.touch.bottom -= 8;
    terminal.typing = resources.animation("sprBoss2Computer", resources.object("objPlayerBikerHouse").depth);
    terminal.arrow = art("sprArrow").front();
    return false;
  }
  cleaner_->position = draw.position;
  cleaner_->clean = art(instance.sprite);
  cleaner_->mop = art("sprJanitorMop").front();
  cleaner_->walk = art("sprJanitorWalk");
  cleaner_->legs = art("sprJanitorLegs");
  cleaner_->mask = resources.sprite("sprJanitorWalk").mask;
  // He himself is gone before the biker can touch him.
  room.obstacles.push_back(placedMask(resources.sprite("sprJanitorMop").mask, draw));
  room.lowObstacles.push_back(room.obstacles.back());
  return true;
}

std::shared_ptr<const SceneArt> CleanerLoader::finish(const RoomDraft&) { return std::move(cleaner_); }

}
