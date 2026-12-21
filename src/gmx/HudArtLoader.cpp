#include "HudArtLoader.hpp"
#include "Catalog.hpp"
#include <string_view>

namespace oh::gmx {

void loadHudArt(const RoomDraft& draft) {
  const auto root = draft.directory.parent_path();
  const auto frames = [&](std::string_view sprite) { return draft.resources.animation(sprite, 0); };
  draft.room.hudArt = {.points = loadFont(root, "fntPointShow"), .banner = loadFont(root, "fntCheckpoint"),
                       .score = loadFont(root, "fntScore"), .scoreRising = loadFont(root, "fntScoreUpdate"),
                       .title = loadFont(root, "fntDate"), .menu = loadFont(root, "fntMenu"),
                       .description = loadFont(root, "fntDescription"), .cursor = frames("sprCursor"),
                       .actions = frames("sprCursorAction"),
                       .masks = frames("sprMasksBig"),
                       .phoneLine = frames("sprPhoneLine").front(),
                       .noise = frames("sprNoise"),
                       .faces = {frames("sprHoboFace"), frames("sprDreamPeople"),
                                 frames("sprPhone"), frames("sprMaskLetter"),
                                 frames("sprNicklasStoreFace"), frames("sprForms"),
                                 frames("sprNicklasPizzaFace"), frames("sprClueBig"),
                                 frames("sprNicklasVideoFace"), frames("sprBlackGuy"),
                                 frames("sprBlackGuyHurt"), frames("sprGirlfriendFace"),
                                 frames("sprNicklasBarFace"), frames("sprCrocodileFace"),
                                 frames("sprDennisFace"), frames("sprJonatanFace"),
                                 frames("sprBiker"), frames("sprBikerHurt"),
                                 frames("sprBikerDestroyedFace"), frames("sprAssassinBloodyFace"),
                                 frames("sprDogCorpseFace"), frames("sprDogFace"),
                                 frames("sprFatCorpseFace"), frames("sprDeadGuyFace"), frames("sprBoss3Face"),
                                 frames("sprAssassinRatFace"), frames("sprGirlfriendDeadFace"),
                                 frames("sprDoctorFace"), frames("sprPoliceFace"),
                                 frames("sprChiefFace"), frames("sprAssassinFace"), frames("sprAssassinBruisedFace"),
                                 frames("sprFilesBig"), frames("sprClubOwnerFace"), frames("sprClubOwnerScaredFace"),
                                 frames("sprBoss4Face"), frames("sprBoss4CrazyFace"),
                                 frames("sprBodyguardFace"), frames("sprOldmanFace"),
                                 frames("sprBartenderFace"), frames("sprSushiGuyFace"),
                                 frames("sprCEOFace"),
                                 frames("sprDennisStraightFace"), frames("sprJonatanStraightFace"),
                                 frames("sprBrandonFace"), frames("sprWileyFace")}};
  // The space of this font is one pixel wide, which runs the words together.
  draft.room.hudArt.description.glyphs.at(' ').advance = 4;
}

}
