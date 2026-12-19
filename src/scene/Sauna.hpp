#pragma once

#include "GmxScene.hpp"

#include <types/types.h>

#include <vector>

namespace openhotline {

// objSaunaSteam lies over the hot rooms of Hot & Heavy and hides whoever waits there. It changes only the picture:
// the enemies see through it.
struct Steam {
  std::vector<SpriteDraw> clouds;
};

void appendSteam(std::vector<SpriteDraw>& draws, const Steam& steam, i32 ticks);

}
