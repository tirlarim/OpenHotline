#pragma once

#include "SceneArtLoader.hpp"

namespace oh {
struct HotelArt;
}

namespace oh::gmx {

class HotelLoader final : public SceneArtLoader {
public:
  bool place(RoomInstance& instance, const RoomDraft& draft) override;
  std::shared_ptr<const SceneArt> finish(const RoomDraft& draft) override;

private:
  HotelArt& hotel();

  std::shared_ptr<HotelArt> hotel_;
};

}
