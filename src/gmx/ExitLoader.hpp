#pragma once
#include "RoomDraft.hpp"

namespace oh::gmx {

// The ways out of a room: the stairs, the elevators, the car and the motorcycle.
bool placeExit(RoomInstance& instance, const RoomDraft& draft);

}
