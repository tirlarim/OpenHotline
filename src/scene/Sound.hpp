#pragma once
#include <types/types.h>

namespace oh {

// Everything that can be heard in the Metro. The simulation reports these, and the audio code picks a recording.
enum class Sound : u8 {
  Swing, Hit, Punch, Cut, WeaponHit, DoorHit, DoorOpen, WallHit, Throw, PickUp,
  SubwayDoor, Train, CarOpen, CarClose, CarEngine, MissionClear, Vomit, Letter, Rifle, EnemyRifle, Shotgun, DoubleBarrel, Glass, Typewriter, Phone, Box, Lock, Release, Neck, Bones, Splash, Silencer, Scald, Parry, DogBite, DogTear, Explosion, Manhole, Ladder, Uzi, SubmachineGun, PhoneRing, DrawKnife, Drill, Noise, Siren, CarThrottle, CarSkid, BreakDoor, Molotov, Lighter, Tinnitus, Keycard, Alarm, Electric, Magnum, BikeStart, Rewind, IntroShells, IntroWave, IntroLogo, Count
};

// The tracks of the Metro, by the names of their GMX files.
enum class Music : u8 { Paris2, Static, Release, Miami2, Daisuke, HorseSteppin, SilverLights, DeepCover, Crystals, Hotline, Hydrogen, Perturbator, TurfIntro, Flatline, Knock, InnerAnimal, TurfMain, ElectricDreams, ItsSafeNow, ToTheTop, Musikk2, ANewMorning, Count };

}
