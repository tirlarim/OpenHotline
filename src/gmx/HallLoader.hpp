#pragma once

#include "SceneArtLoader.hpp"

#include <random>

namespace oh {
struct HallArt;
}

namespace oh::gmx {

class HallLoader final : public SceneArtLoader {
public:
  bool place(RoomInstance& instance, const RoomDraft& draft) override;
  std::shared_ptr<const SceneArt> finish(const RoomDraft& draft) override;

private:
  std::shared_ptr<HallArt> hall_;
  // The floor of glass looks the same on every visit.
  std::mt19937 sparkle_;
};

}
