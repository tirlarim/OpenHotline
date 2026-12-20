#include "Catalog.hpp"
#include "CreditsLoader.hpp"
#include "GmxResources.hpp"
#include "scene/FrontEnd.hpp"

namespace oh {

FrontEndArt loadFrontEndArt(const std::filesystem::path& directory) {
  @autoreleasepool {
    const auto root = directory.parent_path();
    gmx::Resources resources(root);
    // objLevelSelect lists them in the order of the chapters.
    constexpr std::array<std::string_view, chapterCount> maps{
        "sprTrainstation", "sprApartment1", "sprApartment2", "sprHouse1", "sprHouse5", "sprHouse2", "sprHotel", "sprBuilding",
        "sprHouse3", "sprSwatLevel", "sprHouse4", "sprOffice", "sprHospital", "sprPoliceHQ", "sprBossClub", "sprMansion", "sprNoodleShop", "sprArcade",
        "sprPhoneLevel", "sprBossClub2", "sprVenusLevel", "sprEurogamerLogo"};
    const auto palms = resources.animation("sprPalmTrees", 0);
    const auto menu = gmx::loadFont(root, "fntMenu");
    FrontEndArt art{
        .title = {.menu = menu, .logo = resources.animation("sprTitle", 0), .palms = palms},
        .chapters = {.menu = menu, .date = gmx::loadFont(root, "fntDate"), .grade = gmx::loadFont(root, "fntGradeSmall"), .palms = palms,
                     .maps = {}, .masks = resources.animation("sprMaskDropFront", 0),
                     .noMask = resources.animation("sprNoMask", 0).front(),
                     .letter = resources.animation("sprToken", 0).front()},
        .credits = {.heading = gmx::loadFont(root, "fntCredits"), .names = gmx::loadFont(root, "fntBands"),
                    .wave = resources.animation("sprWave", 0), .bands = gmx::loadCredits(root).bands},
        .controls = {.menu = menu, .palms = palms, .poses = {}, .items = {}},
        .splash = {.publisher = resources.animation("sprDevolver", 0).front(), .halves = resources.animation("splDennatonPieces", 0),
                   .face = resources.animation("splDennatonFlash", 0), .bullet = resources.animation("splBullet", 0),
                   .wave = resources.animation("splWaveComing", 0), .spray = resources.animation("splSplashShift", 0),
                   .speaker = resources.animation("splSpeaker", 0).front(), .name = resources.animation("splDennatonTitle", 0),
                   .games = resources.animation("splGames", 0), .noise = resources.animation("sprNoise", 0)}};
    constexpr std::array<std::string_view, ControlsArt::PoseCount> poses{
        "sprPWalkUnarmed", "sprPAttackPunch", "sprPWalkBat", "sprPAttackBat", "sprPAttackShotgun", "sprPWalkKnife", "sprPAttackBash", "sprPTakePhone"};
    for (usize pose = 0; pose < poses.size(); ++pose) art.controls.poses[pose] = resources.animation(poses[pose], 0);
    const auto weapons = resources.animation("sprWeapons", 0);
    art.controls.items = {weapons.at(4), weapons.at(5), resources.animation("sprEGetUp", 0).front(), resources.animation("sprDrawersH24Phone", 0).front()};
    for (usize chapter = 0; chapter < maps.size(); ++chapter) art.chapters.maps[chapter] = resources.animation(maps[chapter], 0);
    return art;
  }
}

}
