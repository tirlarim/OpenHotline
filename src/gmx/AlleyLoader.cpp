#include "AlleyLoader.hpp"
#include "EnemyLoader.hpp"
#include "errors/RuntimeError.hpp"
#include "scene/Alley.hpp"
#include <array>
#include <utility>

namespace oh::gmx {
namespace {

constexpr std::array hoboArt{
    ActorArt{EnemySprite::HoboBat, "objHobo", "sprHoboWalkBat", true},
    ActorArt{EnemySprite::HoboUnarmed, "objHobo", "sprHoboWalk", true},
    ActorArt{EnemySprite::HoboAttack, "objHobo", "sprHoboAttack", true},
    ActorArt{EnemySprite::HoboKnockedOut, "objHoboKnockedOut", "sprHoboGetUp", false},
    ActorArt{EnemySprite::HoboBashed, "objDeadBody", "sprHoboBashed", false},
    ActorArt{EnemySprite::HoboGround, "objDeadBody", "sprHoboGround", false},
};

}

bool AlleyLoader::place(RoomInstance& instance, const RoomDraft& draft) {
  const auto& draw = instance.draw;
  if (instance.name != "objDumpster") return false;
  auto frames = draft.resources.animation(instance.sprite, draw.depth);
  for (auto& frame : frames) frame.position = draw.position;
  const auto bounds = draft.maskBounds(instance);
  auto arrow = draft.resources.animation("sprArrow", draw.depth).front();
  arrow.position = draw.position + glm::vec2(32, 60);
  arrow.rotation = 180;
  auto deposit = draft.resources.animation("sprPLeaveBag", draft.resources.object("objPlayerMouse").depth);
  if (frames.size() != 4 || deposit.size() != 6) throw RuntimeError("Missing GMX dumpster or deposit frames");
  alley_ = std::make_shared<AlleyArt>();
  alley_->frames = std::move(frames);
  alley_->bounds = bounds;
  alley_->arrow = std::move(arrow);
  alley_->depositFrames = std::move(deposit);
  alley_->vomitFrames = draft.resources.animation("sprPVomit", draft.resources.object("objPVomit").depth);
  draft.room.obstacles.push_back(bounds);
  return true;
}

std::shared_ptr<const SceneArt> AlleyLoader::finish(const RoomDraft& draft) {
  if (!alley_) return nullptr;
  loadActors(draft, hoboArt);
  auto& assets = draft.room.enemyAssets;
  assets.hoboLegs = draft.resources.animation("sprHoboLegs", draft.resources.object("objHobo").depth);
  assets.hoboBash = draft.resources.animation("sprPBashHobo", draft.resources.object("objPHoboBash").depth);
  assets.hoboArrow = alley_->arrow;
  draft.walker = assets.art(EnemySprite::HoboBat).mask;
  return std::move(alley_);
}

}
