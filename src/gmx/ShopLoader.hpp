#pragma once

#include "SceneArtLoader.hpp"

namespace oh {
struct ShopArt;
}

namespace oh::gmx {

class ShopLoader final : public SceneArtLoader {
public:
  bool place(RoomInstance& instance, const RoomDraft& draft) override;
  void takeTiles(const RoomDraft& draft) override;
  std::shared_ptr<const SceneArt> finish(const RoomDraft& draft) override;

private:
  ShopArt& art();
  void placeClerk(const RoomInstance& instance, const RoomDraft& draft);
  void placeThreat(const RoomInstance& instance, const RoomDraft& draft);

  std::shared_ptr<ShopArt> shop_;
};

}
