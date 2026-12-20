#pragma once

#include "SceneArtLoader.hpp"

namespace oh {
struct CleanerArt;
}

namespace oh::gmx {

class CleanerLoader final : public SceneArtLoader {
public:
  bool place(RoomInstance& instance, const RoomDraft& draft) override;
  std::shared_ptr<const SceneArt> finish(const RoomDraft& draft) override;

private:
  std::shared_ptr<CleanerArt> cleaner_;
};

}
