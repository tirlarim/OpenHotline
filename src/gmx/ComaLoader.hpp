#pragma once

#include "SceneArtLoader.hpp"

namespace oh {
struct ComaArt;
}

namespace oh::gmx {

class ComaLoader final : public SceneArtLoader {
public:
  bool place(RoomInstance& instance, const RoomDraft& draft) override;
  std::shared_ptr<const SceneArt> finish(const RoomDraft& draft) override;

private:
  std::shared_ptr<ComaArt> coma_;
};

}
