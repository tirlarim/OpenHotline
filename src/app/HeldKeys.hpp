#pragma once
#include "scene/PlayerInput.hpp"
#include "scene/Settings.hpp"

namespace oh {

// Walking and the further look from the keys that are down.
void readHeldKeys(PlayerInput& input, const Settings& settings);

}
