#include "Scene.hpp"

#include "PlayerMovement.hpp"
#include "Talk.hpp"

namespace oh {

PlayerWorld SceneWorld::players() const { return {room, state, score, hud, talk.conversation.has_value()}; }

}
