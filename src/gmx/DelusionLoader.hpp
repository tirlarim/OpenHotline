#pragma once

#include "SceneArtLoader.hpp"

namespace oh {
struct DelusionArt;
}

namespace oh::gmx {

class DelusionLoader final : public SceneArtLoader {
public:
  bool place(RoomInstance& instance, const RoomDraft& draft) override;
  std::shared_ptr<const SceneArt> finish(const RoomDraft& draft) override;

private:
  std::shared_ptr<DelusionArt> delusion_;
};

}
