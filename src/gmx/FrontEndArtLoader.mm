#include "Fonts.hpp"
#include "GmxResources.hpp"

#include "scene/FrontEnd.hpp"

namespace openhotline {

FrontEndArt loadFrontEndArt(const std::filesystem::path& directory) {
  @autoreleasepool {
    const auto root = directory.parent_path();
    gmx::Resources resources(root);
    // objLevelSelect lists them in the order of the chapters.
    constexpr std::array<std::string_view, chapterCount> maps{
        "sprTrainstation", "sprApartment1", "sprApartment2", "sprHouse1", "sprHouse5", "sprHouse2", "sprHotel", "sprBuilding",
        "sprHouse3", "sprSwatLevel", "sprHouse4", "sprOffice", "sprHospital", "sprPoliceHQ", "sprBossClub", "sprMansion"};
    const auto palms = resources.animation("sprPalmTrees", 0);
    const auto menu = gmx::loadFont(root, "fntMenu");
    FrontEndArt art{
        .title = {.menu = menu, .logo = resources.animation("sprTitle", 0), .palms = palms},
        .chapters = {.menu = menu, .date = gmx::loadFont(root, "fntDate"), .grade = gmx::loadFont(root, "fntGradeSmall"), .palms = palms,
                     .maps = {}, .masks = resources.animation("sprMaskDropFront", 0),
                     .letter = resources.animation("sprToken", 0).front()},
        .credits = {.heading = gmx::loadFont(root, "fntCredits"), .names = gmx::loadFont(root, "fntBands"),
                    .wave = resources.animation("sprWave", 0)}};
    for (usize chapter = 0; chapter < maps.size(); ++chapter) art.chapters.maps[chapter] = resources.animation(maps[chapter], 0);
    return art;
  }
}

}
