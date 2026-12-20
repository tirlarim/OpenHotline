#include "AtlasIndex.hpp"
#include "Catalog.hpp"
#include "CreditsLoader.hpp"
#include "GmxResources.hpp"
#include "RoomFile.hpp"
#include "errors/RuntimeError.hpp"
#include "scene/LastRide.hpp"

namespace oh {

LastRideArt loadLastRideArt(const std::filesystem::path& directory) {
  @autoreleasepool {
    const auto root = directory.parent_path();
    gmx::Resources resources(root);
    const auto& atlas = gmx::AtlasIndex::of(root);
    const gmx::RoomFile room(directory / "rmBikeEnding.room");
    LastRideArt art{.road = {}, .drive = resources.animation("sprMCDrive", 0), .leave = resources.animation("sprMCDriveOff", 0), .smoke = resources.animation("sprBikeSmoke", 0),
                    .palm = resources.animation("sprPalmTreeTop", 0).front(), .lane = 0, .names = gmx::loadFont(root, "fntDate"),
                    .list = gmx::loadCredits(root).ride};
    for (const auto* background : *room.data().backgrounds()) {
      const std::filesystem::path texture = background->tileset()->string_view();
      const auto size = atlas.image(texture).size;
      if (!background->repeats() || size.x <= 0) throw RuntimeError("The road {} does not repeat", texture.string());
      art.road.push_back({{.texture = texture, .source = {0, 0, size.x, size.y}}, static_cast<f32>(size.x), background->speed()});
    }
    for (const auto* object : *room.data().objects()) {
      if (object->object()->string_view() == "objBikeEnding") art.lane = object->position()->y();
    }
    return art;
  }
}

}
