#pragma once

#include "SceneArtLoader.hpp"

namespace oh {
struct BikerArt;
}

namespace oh::gmx {

class BikerLoader final : public SceneArtLoader {
public:
  bool place(RoomInstance& instance, const RoomDraft& draft) override;
  std::shared_ptr<const SceneArt> finish(const RoomDraft& draft) override;

private:
  BikerArt& biker();

  std::shared_ptr<BikerArt> biker_;
};

}
