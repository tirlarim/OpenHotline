#pragma once

#include "WalkRun.hpp"

#include <types/types.h>

namespace openhotline {

// Repeatable setups for the inspector and the tests. The game itself does not use them.

enum class DoorTrial { EnemyPush, PlayerSlam };
WalkSession makeDoorTrial(const WalkRoom& room, usize doorIndex, DoorTrial trial);

enum class AiTrial { WallChase, MeleeAttack, ReturnToPost, LostTarget };
WalkSession makeAiTrial(const WalkRoom& room, AiTrial trial);

enum class CombatTrial { Strike, Execution, Pickup, Throw };
WalkSession makeCombatTrial(const WalkRoom& room, CombatTrial trial, WeaponKind weapon);

// Trials that span rooms or the results screen. A trial that the current room does not support changes nothing.
enum class RunTrial { Stairs, Briefcase, Train, Car, Alley, AlleyDeparture, Score, Unlock, Recording, Bodyguard, LastBoss, OldMan };

// Returns true when the renderer needs to load a different room or the results screen.
bool startTrial(WalkRun& run, RunTrial trial);

}
