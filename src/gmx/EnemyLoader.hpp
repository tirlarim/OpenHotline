#pragma once
#include "RoomDraft.hpp"
#include <span>

namespace oh::gmx {

// The pictures of an enemy in one state, and whether he has legs of his own there.
struct ActorArt {
  EnemySprite actor;
  std::string_view object;
  std::string_view sprite;
  bool legs;
};

void loadActors(const RoomDraft& draft, std::span<const ActorArt> actors);

// The people and the dogs that the player fights.
bool placeEnemy(const RoomInstance& instance, const RoomDraft& draft);
// After all of them are in their places.
void loadEnemyArt(const RoomDraft& draft);

}
