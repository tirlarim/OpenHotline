#pragma once

#include "SceneArtLoader.hpp"

namespace oh {
struct PhoneRaidArt;
}

namespace oh::gmx {

class PhoneRaidLoader final : public SceneArtLoader {
public:
  bool place(RoomInstance& instance, const RoomDraft& draft) override;
  std::shared_ptr<const SceneArt> finish(const RoomDraft& draft) override;

private:
  void loadPictures(const RoomInstance& instance, const RoomDraft& draft);

  std::shared_ptr<PhoneRaidArt> raid_;
  // The office of the executive, until he is there himself.
  std::vector<SpriteDraw> golfBag_;
  std::pair<glm::vec2, CollisionBox> desk_;
};

}
