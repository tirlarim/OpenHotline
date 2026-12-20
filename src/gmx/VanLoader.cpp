#include "VanLoader.hpp"

#include "scene/Van.hpp"

#include <algorithm>
#include <array>
#include <string_view>
#include <utility>

namespace oh::gmx {
namespace {

// The van knocks down three pillars of the corridor behind the door.
void loosenPillars(WalkRoom& room, Resources& resources, VanArt& van) {
  constexpr i32 pillarDepth = -99;
  constexpr std::array places{glm::vec2(320, 128), glm::vec2(384, 128), glm::vec2(320, 192)};
  resources.addDepth(pillarDepth);
  std::erase_if(room.scenery.draws, [&](SpriteDraw& draw) {
    if (draw.depth != pillarDepth || !std::ranges::contains(places, draw.position)) return false;
    van.pillars.push_back(std::move(draw));
    return true;
  });
}

// It also runs over the windows.
void loosenGlass(WalkRoom& room, Resources& resources) {
  const auto picture = [&](std::string_view sprite, std::string_view object) { return resources.animation(sprite, resources.object(object).depth).front(); };
  const auto flat = picture("sprGlassPanelDestroyedH", "objGlassPanelDestroyedH");
  const auto upright = picture("sprGlassPanelDestroyedV", "objGlassPanelDestroyedV");
  for (auto& panel : room.glass) {
    panel.crushed = panel.bounds.upright() ? upright : flat;
    panel.crushed->position = panel.intact.position;
  }
}

}

bool VanLoader::place(RoomInstance& instance, const RoomDraft& draft) {
  auto& resources = draft.resources;
  if (instance.name != "objBoss3Spawn") return false;
  const auto art = [&](std::string_view sprite, std::string_view object) { return resources.animation(sprite, resources.object(object).depth); };
  const auto mask = [&](std::string_view sprite) { return resources.sprite(sprite).mask; };
  van_ = std::make_shared<VanArt>();
  auto& van = *van_;
  van.body = mask("sprVanTop");
  van.drive = art("sprVan", "objVan");
  van.open = art("sprVanOpenDoor", "objVan");
  van.top = art("sprVanTop", "objVan").front();
  van.crew = art("sprVanDoorsOpen", "objVan");
  van.floor = art("sprVanBottom", "objVanBottom").front();
  van.door = art("sprVanDoor", "objVan").front();
  van.head = art("sprBoss3Head", "objVan").front();
  van.bottle = art("sprMolotov", "objMolotov");
  van.bottleMask = mask("sprMolotov");
  van.burst = art("sprBottleExplode", "objBottleExplosion");
  van.spray = art("sprBottleExplodeFlame", "objBottleExplosion");
  van.flames = art("sprBottleFlames", "objBottleExplosion");
  van.burningWalk = art("sprBurningWalk", "objBurningGuy");
  van.burningLegs = art("sprBurningLegs", "objBurningGuy");
  van.burnt = art("sprBurningDie", "objDeadBurning");
  van.leaf = art("sprDestroyedDoor", "objOfficeDoor");
  van.walk = art("sprBoss3Walk", "objBoss3");
  van.legs = art("sprBoss3Legs", "objBoss3");
  van.kneel = art("sprBoss3GiveUp", "objBoss3Kneel");
  van.kneelMask = mask("sprBoss3GiveUp");
  van.beating = art("sprBoss3Bash", "objBoss3Dead");
  van.breaking = art("sprBoss3BreakArm", "objBoss3Dead");
  van.corpse = art("sprBoss3Dead", "objBoss3Dead").front();
  van.burning = art("sprBoss3Burning", "objBoss3Dead");
  van.ash = art("sprBoss3Ash", "objBoss3Dead").front();
  van.lighter = art("sprPlayerLighter", "objBoss3Dead");
  draft.room.noise = resources.animation("sprNoise", 0);
  for (const auto& frame : van.burst) {
    const auto bounds = opaqueBounds(draft.atlas, frame);
    van.reach.push_back(std::min(bounds.right - bounds.left, bounds.bottom - bounds.top) * 0.5F);
  }
  for (const auto& frame : van.leaf) van.leafMasks.push_back(opaqueBounds(draft.atlas, frame));
  return true;
}

std::shared_ptr<const SceneArt> VanLoader::finish(const RoomDraft& draft) {
  if (!van_) return nullptr;
  loosenPillars(draft.room, draft.resources, *van_);
  loosenGlass(draft.room, draft.resources);
  return std::move(van_);
}

}
