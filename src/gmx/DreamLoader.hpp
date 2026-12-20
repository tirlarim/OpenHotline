#pragma once

#include "SceneArtLoader.hpp"

namespace oh::gmx {

class DreamLoader final : public SceneArtLoader {
public:
  // The three people sit in the scenery.
  bool place(RoomInstance&, const RoomDraft&) override { return false; }
  std::shared_ptr<const SceneArt> finish(const RoomDraft& draft) override;
};

}
