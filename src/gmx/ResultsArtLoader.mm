#include "Fonts.hpp"
#include "GmxResources.hpp"
#include "RoomFile.hpp"
#include "errors/RuntimeError.hpp"
#include "scene/RoomId.hpp"

#include "scene/Results.hpp"

namespace openhotline {

ResultsArt loadResultsArt(const std::filesystem::path& directory) {
  @autoreleasepool {
    ResultsArt art;
    for (const auto id : {RoomId::Score, RoomId::ScoreDetails, RoomId::MaskUnlock, RoomId::WeaponUnlock}) {
      const gmx::RoomFile room(roomPath(directory, id));
      art.view = gmx::roomRect(*room.data().camera());
      if (art.view.width != 480 || art.view.height != 270) throw RuntimeError("Unexpected GMX results viewport");
    }
    const auto root = directory.parent_path();
    for (const auto* name : {"fntPointShow", "fntChapter", "fntDate", "fntDetails", "fntFeats", "fntGrade", "fntGrading", "fntUnlock"}) {
      art.fonts.emplace(name, gmx::loadFont(root, name));
    }
    gmx::Resources resources(root);
    art.palms = resources.animation("sprPalmTrees", 0);
    art.scoreBuildings = resources.animation("sprHouse", 0);
    art.houses = resources.animation("sprHouseSilhouettes", 0);
    art.rasmus = resources.animation("sprMasksBig", 0).at(1);
    art.weapons = resources.animation("sprBigWeapons", 0);
    return art;
  }
}

}
