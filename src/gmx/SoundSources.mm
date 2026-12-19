#include "SoundSources.hpp"

#include "GmxXml.hpp"

#include <array>
#include <string_view>

namespace openhotline {
namespace {

struct Recording {
  Sound sound;
  std::string_view resource;
};

constexpr std::array recordings{
    Recording{Sound::Swing, "sndSwing1"}, Recording{Sound::Swing, "sndSwing2"},
    Recording{Sound::Hit, "sndHit"}, Recording{Sound::Punch, "sndPunch"},
    Recording{Sound::Cut, "sndCut1"}, Recording{Sound::Cut, "sndCut2"},
    Recording{Sound::WeaponHit, "sndWeaponHit"}, Recording{Sound::DoorHit, "sndDoorHit"},
    Recording{Sound::DoorOpen, "sndDoorOpen"}, Recording{Sound::WallHit, "sndHitWall"},
    Recording{Sound::Throw, "sndThrow"}, Recording{Sound::PickUp, "sndPickupWeapon"},
    Recording{Sound::SubwayDoor, "sndSubwayDoor"}, Recording{Sound::Train, "sndTrain"},
    Recording{Sound::CarOpen, "sndCarOpen"}, Recording{Sound::CarClose, "sndCarClose"},
    Recording{Sound::CarEngine, "sndCarEngine"}, Recording{Sound::MissionClear, "sndComplete"},
    Recording{Sound::Vomit, "sndVomit"}, Recording{Sound::Letter, "sndToken"},
    Recording{Sound::Rifle, "sndM16"}, Recording{Sound::EnemyRifle, "sndEM16"}, Recording{Sound::DoubleBarrel, "sndDoubleBarrel"},
    Recording{Sound::Shotgun, "sndShotgun"}, Recording{Sound::Glass, "sndGlass1"}, Recording{Sound::Glass, "sndGlass2"},
    Recording{Sound::Typewriter, "sndLetter"},
    Recording{Sound::Phone, "sndPhone"}, Recording{Sound::Box, "sndBox"},
    Recording{Sound::Lock, "sndLock"}, Recording{Sound::Release, "sndRelease"},
    Recording{Sound::Neck, "sndNeck"}, Recording{Sound::Bones, "sndBonesBreak"},
    Recording{Sound::Splash, "sndSplashFace"},
};

}

std::vector<SoundSource> loadGmxSounds(const std::filesystem::path& rooms) {
  @autoreleasepool {
    const auto directory = rooms.parent_path() / "sound";
    std::vector<SoundSource> sources;
    sources.reserve(recordings.size());
    for (const auto& [sound, resource] : recordings) {
      auto* xml = gmx::readXML(gmx::resourcePath(directory, resource, ".sound.gmx"), @"sound");
      auto* volume = [[xml elementsForName:@"volume"] firstObject];
      sources.push_back({sound, directory / "audio" / gmx::localPath(gmx::text(gmx::field(xml, @"data"))),
                         gmx::number<f32>(gmx::field(volume, @"volume"), 1)});
    }
    return sources;
  }
}

MusicFiles findGmxMusic(const std::filesystem::path& rooms) {
  const auto directory = rooms.parent_path() / "datafiles";
  return {directory / "Paris2.ogg", directory / "Static.ogg", directory / "Release.ogg",
          directory / "Miami2.ogg", directory / "Daisuke.ogg", directory / "HorseSteppin.ogg",
          directory / "SilverLights.ogg", directory / "DeepCover.ogg",
          directory / "Crystals.ogg"};
}

}
