#pragma once

#include "SceneArtLoader.hpp"

namespace oh {
struct HomeArt;
}

namespace oh::gmx {

class HomeLoader final : public SceneArtLoader {
public:
  bool place(RoomInstance& instance, const RoomDraft& draft) override;
  std::shared_ptr<const SceneArt> finish(const RoomDraft& draft) override;

private:
  HomeArt& art(const RoomDraft& draft);
  void placeThing(const RoomInstance& instance, const RoomDraft& draft);
  void placeRiderPhone(const RoomInstance& instance, const RoomDraft& draft);

  std::shared_ptr<HomeArt> home_;
};

}
