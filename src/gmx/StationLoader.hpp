#pragma once

#include "SceneArtLoader.hpp"

namespace oh {
struct StationArt;
}

namespace oh::gmx {

class StationLoader final : public SceneArtLoader {
public:
  bool place(RoomInstance& instance, const RoomDraft& draft) override;
  std::shared_ptr<const SceneArt> finish(const RoomDraft& draft) override;

private:
  StationArt& station();

  std::shared_ptr<StationArt> station_;
};

}
