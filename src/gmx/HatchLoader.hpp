#pragma once

#include "SceneArtLoader.hpp"

namespace oh {
struct HatchArt;
}

namespace oh::gmx {

class HatchLoader final : public SceneArtLoader {
public:
  bool place(RoomInstance& instance, const RoomDraft& draft) override;
  std::shared_ptr<const SceneArt> finish(const RoomDraft& draft) override;

private:
  // The way back up.
  void placeLadder(const RoomDraft& draft);
  // The secret manhole of Full House, below a grate.
  void placeSewer(const RoomInstance& instance, const RoomDraft& draft);
  // The manhole of the janitors.
  void placeManhole(const RoomInstance& instance, const RoomDraft& draft);

  std::shared_ptr<HatchArt> hatch_;
};

}
