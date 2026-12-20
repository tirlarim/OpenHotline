#include "SceneArtLoader.hpp"

#include "AlleyLoader.hpp"
#include "BalconyLoader.hpp"
#include "BarLoader.hpp"
#include "BikerLoader.hpp"
#include "BombLoader.hpp"
#include "CleanerLoader.hpp"
#include "ClubOwnerLoader.hpp"
#include "ComaLoader.hpp"
#include "DelusionLoader.hpp"
#include "DreamLoader.hpp"
#include "HallLoader.hpp"
#include "HatchLoader.hpp"
#include "HideoutLoader.hpp"
#include "HomeLoader.hpp"
#include "HospitalLoader.hpp"
#include "HotelLoader.hpp"
#include "JanitorsLoader.hpp"
#include "MurderLoader.hpp"
#include "PhoneRaidLoader.hpp"
#include "ProducerLoader.hpp"
#include "RaidLoader.hpp"
#include "RitualLoader.hpp"
#include "SewerLoader.hpp"
#include "ShopLoader.hpp"
#include "StationLoader.hpp"
#include "SubwayLoader.hpp"
#include "TelephoneLoader.hpp"
#include "TutorialLoader.hpp"
#include "VanLoader.hpp"
#include "WardrobeLoader.hpp"

namespace oh::gmx {

void loadLastGun(const RoomDraft& draft) {
  if (draft.room.lastGun) return;
  const auto& gun = draft.resources.object("objBossgun");
  draft.room.lastGun = LastGunArt{draft.resources.animation("sprPWalkBossgun", draft.resources.object("objPlayerMouse").depth),
                                  draft.resources.animation(gun.sprite, gun.depth).front(), draft.resources.sprite(gun.sprite).mask};
}

void loadActors(const RoomDraft& draft, std::span<const ActorArt> actors) {
  for (const auto& actor : actors) {
    const auto& object = draft.resources.object(actor.object);
    const auto& mask = draft.resources.sprite(object.mask.empty() ? actor.sprite : std::string_view(object.mask)).mask;
    draft.room.enemyAssets.actors[static_cast<usize>(actor.actor)] = {draft.resources.animation(actor.sprite, object.depth), mask, actor.legs};
  }
}

std::vector<std::unique_ptr<SceneArtLoader>> sceneArtLoaders() {
  std::vector<std::unique_ptr<SceneArtLoader>> loaders;
  loaders.push_back(std::make_unique<SubwayLoader>());
  loaders.push_back(std::make_unique<AlleyLoader>());
  loaders.push_back(std::make_unique<TutorialLoader>());
  loaders.push_back(std::make_unique<DreamLoader>());
  loaders.push_back(std::make_unique<WardrobeLoader>());
  loaders.push_back(std::make_unique<HomeLoader>());
  loaders.push_back(std::make_unique<ShopLoader>());
  loaders.push_back(std::make_unique<DelusionLoader>());
  loaders.push_back(std::make_unique<ProducerLoader>());
  loaders.push_back(std::make_unique<BombLoader>());
  loaders.push_back(std::make_unique<HatchLoader>());
  loaders.push_back(std::make_unique<SewerLoader>());
  loaders.push_back(std::make_unique<HotelLoader>());
  loaders.push_back(std::make_unique<TelephoneLoader>());
  loaders.push_back(std::make_unique<BikerLoader>());
  loaders.push_back(std::make_unique<RaidLoader>());
  loaders.push_back(std::make_unique<BarLoader>());
  loaders.push_back(std::make_unique<HideoutLoader>());
  loaders.push_back(std::make_unique<PhoneRaidLoader>());
  loaders.push_back(std::make_unique<CleanerLoader>());
  loaders.push_back(std::make_unique<JanitorsLoader>());
  loaders.push_back(std::make_unique<RitualLoader>());
  loaders.push_back(std::make_unique<MurderLoader>());
  loaders.push_back(std::make_unique<ComaLoader>());
  loaders.push_back(std::make_unique<HospitalLoader>());
  loaders.push_back(std::make_unique<VanLoader>());
  loaders.push_back(std::make_unique<ClubOwnerLoader>());
  loaders.push_back(std::make_unique<StationLoader>());
  loaders.push_back(std::make_unique<HallLoader>());
  loaders.push_back(std::make_unique<BalconyLoader>());
  return loaders;
}

}
