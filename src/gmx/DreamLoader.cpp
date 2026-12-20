#include "DreamLoader.hpp"

#include "scene/Dream.hpp"

namespace oh::gmx {

std::shared_ptr<const SceneArt> DreamLoader::finish(const RoomDraft& draft) {
  return inDream(draft.room.id) && draft.room.id != RoomId::Coma ? std::make_shared<DreamArt>() : nullptr;
}

}
