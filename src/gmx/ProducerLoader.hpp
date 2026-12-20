#pragma once

#include "SceneArtLoader.hpp"

namespace oh {
struct ProducerArt;
}

namespace oh::gmx {

class ProducerLoader final : public SceneArtLoader {
public:
  bool place(RoomInstance& instance, const RoomDraft& draft) override;
  std::shared_ptr<const SceneArt> finish(const RoomDraft& draft) override;

private:
  std::shared_ptr<ProducerArt> producer_;
};

}
