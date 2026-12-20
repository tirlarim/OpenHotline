#include "TelephoneLoader.hpp"

#include "scene/Telephone.hpp"

#include <utility>

namespace oh::gmx {

bool TelephoneLoader::place(RoomInstance& instance, const RoomDraft& draft) {
  if (instance.name != "objPhone") return false;
  phone_ = std::make_shared<TelephoneArt>();
  phone_->frames = draft.resources.animation(instance.sprite, instance.draw.depth);
  for (auto& frame : phone_->frames) {
    frame.position = instance.draw.position;
    frame.rotation = 0;
  }
  phone_->bounds = draft.maskBounds(instance);
  phone_->arrow = draft.resources.animation("sprArrow", draft.resources.object("objEffectorHouse").depth).front();
  phone_->arrow.position = instance.draw.position;
  phone_->call = draft.resources.animation("sprPTakePhone", draft.resources.object("objPlayerMouse").depth);
  return true;
}

std::shared_ptr<const SceneArt> TelephoneLoader::finish(const RoomDraft&) { return std::move(phone_); }

}
