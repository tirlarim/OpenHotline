#pragma once

#include "SceneArtLoader.hpp"

namespace oh {
struct HospitalArt;
}

namespace oh::gmx {

class HospitalLoader final : public SceneArtLoader {
public:
  bool place(RoomInstance& instance, const RoomDraft& draft) override;
  std::shared_ptr<const SceneArt> finish(const RoomDraft& draft) override;

private:
  // The pictures that all rooms of the hospital share. The first object of the hospital loads them.
  HospitalArt& hospital(const RoomDraft& draft);

  std::shared_ptr<HospitalArt> hospital_;
};

}
