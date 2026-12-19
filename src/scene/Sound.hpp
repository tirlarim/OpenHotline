#pragma once

#include <types/types.h>

namespace openhotline {

// Everything that can be heard in the Metro. The simulation reports these, and the audio code picks a recording.
enum class Sound : u8 {
  Swing, Hit, Punch, Cut, WeaponHit, DoorHit, DoorOpen, WallHit, Throw, PickUp,
  SubwayDoor, Train, CarOpen, CarClose, CarEngine, MissionClear, Count
};

}
