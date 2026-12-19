#pragma once

#include "GmxScene.hpp"

#include <types/types.h>

#include <vector>

// The dead who talk to the player in the last chapters. They sit where he left them.
namespace openhotline {

// objFatCorpseEat sits in the kitchen of the player.
struct KitchenCorpse {
  glm::vec2 position;
};

// objDeadTable: three dead men at a table of the bar. They look up while one of them speaks.
struct DeadTable {
  std::vector<SpriteDraw> frames;
};

}
