#pragma once

#include "SceneArtLoader.hpp"

namespace oh {
struct ClubOwnerArt;
}

namespace oh::gmx {

class ClubOwnerLoader final : public SceneArtLoader {
public:
  bool place(RoomInstance& instance, const RoomDraft& draft) override;
  std::shared_ptr<const SceneArt> finish(const RoomDraft& draft) override;

private:
  std::shared_ptr<ClubOwnerArt> owner_;
};

}
