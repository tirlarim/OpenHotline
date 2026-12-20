#include "SoundSources.hpp"
#include "Catalog.hpp"
#include <algorithm>
#include <array>
#include <string_view>

namespace oh {
namespace {

struct Recording {
  Sound sound;
  std::string_view resource;
  f32 length = 0;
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
    Recording{Sound::Splash, "sndSplashFace"}, Recording{Sound::Silencer, "sndSilencer"}, Recording{Sound::Scald, "sndBoilingWater"}, Recording{Sound::Parry, "sndKnifeWall"},
    Recording{Sound::DogBite, "sndDogAttack"}, Recording{Sound::DogTear, "sndDogRip"}, Recording{Sound::Explosion, "sndBigExplosion"},
    Recording{Sound::Manhole, "sndManhole"}, Recording{Sound::Ladder, "sndLadder"},
    Recording{Sound::Uzi, "sndUzi"}, Recording{Sound::SubmachineGun, "sndMP5"},
    Recording{Sound::PhoneRing, "sndPhoneCall"}, Recording{Sound::DrawKnife, "sndDrawKnife"},
    Recording{Sound::Drill, "sndDrill"}, Recording{Sound::Noise, "sndNoise"}, Recording{Sound::Siren, "sndPolice"},
    // The van brakes in its 33rd step.
    Recording{Sound::CarThrottle, "sndCarThrottle", 32 / 60.0F}, Recording{Sound::CarSkid, "sndCarSkid"}, Recording{Sound::BreakDoor, "sndBreakDoor"},
    Recording{Sound::Molotov, "sndMolotov"}, Recording{Sound::Lighter, "sndLighter"},
    Recording{Sound::Tinnitus, "sndTinnitusHospital"}, Recording{Sound::Keycard, "sndKeycard"},
    Recording{Sound::Alarm, "sndAlarm"}, Recording{Sound::Electric, "sndElectric"}, Recording{Sound::Magnum, "sndMagnum"},
    Recording{Sound::BikeStart, "sndBikeStart"}, Recording{Sound::Rewind, "sndRewind"},
    Recording{Sound::IntroShells, "sndSplashAmmo"}, Recording{Sound::IntroWave, "sndSplashWave"}, Recording{Sound::IntroLogo, "sndSplashLogo"},
};

}

std::vector<SoundSource> loadGmxSounds(const std::filesystem::path& rooms) {
  const auto& catalog = gmx::Catalog::of(rooms.parent_path());
  std::vector<SoundSource> sources;
  sources.reserve(recordings.size());
  for (const auto& [sound, resource, length] : recordings) {
    auto [file, volume] = catalog.sound(resource);
    sources.push_back({sound, std::move(file), volume, length});
  }
  return sources;
}

MusicFiles findGmxMusic(const std::filesystem::path& rooms) {
  const auto& catalog = gmx::Catalog::of(rooms.parent_path());
  MusicFiles files;
  // In the order of Music.
  constexpr std::array<std::string_view, files.size()> tracks{"Paris2", "Static", "Release", "Miami2", "Daisuke", "HorseSteppin",
                                                              "SilverLights", "DeepCover", "Crystals", "Hotline", "Hydrogen", "Perturbator", "TurfIntro", "Flatline", "Knock", "InnerAnimal", "TurfMain", "ElectricDreams", "ItsSafeNow", "ToTheTop", "Musikk2", "ANewMorning"};
  std::ranges::transform(tracks, files.begin(), [&](auto track) { return catalog.music(track); });
  return files;
}

}
