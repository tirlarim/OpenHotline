#include "RaidLoader.hpp"
#include "EnemyLoader.hpp"
#include "scene/Palette.hpp"
#include "scene/Raid.hpp"
#include <glm/common.hpp>
#include <array>
#include <string_view>
#include <utility>

namespace oh::gmx {
namespace {

constexpr std::array raidArt{
    ActorArt{EnemySprite::Officer, "objSwat", "sprSwatWalkM16", true},
    ActorArt{EnemySprite::OfficerDown, "objSwatKnockedOut", "sprSwatGetUp", false},
    ActorArt{EnemySprite::GiveUp, "objEGiveUp", "sprEGiveUp", false},
};

}

bool RaidLoader::place(RoomInstance& instance, const RoomDraft& draft) {
  if (!inDen(draft.room.id)) return false;
  const auto& draw = instance.draw;
  if (instance.name == "objSwatFade") {
    // It hides the stairs of the police in black. A trace of them shines through and flickers.
    std::vector<SpriteDraw> frames;
    for (const auto red : {0.02F, 0.09F, 0.05F, 0.0F, 0.07F, 0.03F, 0.1F}) {
      auto& frame = frames.emplace_back(draw);
      draft.resources.setSprite(frame, instance.sprite, 0);
      frame.color = gm::pack(glm::mix(gm::white, gm::red, red));
      frame.subtract = true;
    }
    draft.room.decorations.push_back({std::move(frames), 0, 1, std::nullopt});
    return true;
  }
  if (!raid_) raid_ = std::make_shared<RaidArt>();
  auto& raid = *raid_;
  const auto placed = [&](std::string_view sprite) {
    auto pose = draw;
    draft.resources.setSprite(pose, sprite, 0);
    return pose;
  };
  if (instance.name == "objSwatOpenDoor") {
    raid.leader = draw.position;
    raid.sign = draft.resources.animation("sprSwatSign", draw.depth);
    raid.kick = draft.resources.animation("sprSwatKickDoor", draw.depth);
  } else if (instance.name == "objSwatSpawn") {
    raid.crew = draw.position;
  } else if (instance.name == "objLaser") {
    raid.sniper = draw.position;
  } else if (instance.name == "objSwatVan" || instance.name == "objCopCar") {
    const auto bounds = draft.maskBounds(instance);
    raid.vehicles.push_back({placed(instance.sprite), bounds, instance.name == "objCopCar"});
    draft.room.lowObstacles.push_back(bounds);
    draft.addCarBody(draft.resources.sprite(instance.mask).mask, draw);
  } else if (draft.room.id == RoomId::DenFloor && instance.name == "objWindowH") {
    raid.windows.push_back({placed(instance.sprite), placed("sprBrokenWindow"), draft.maskBounds(instance)});
    draft.room.obstacles.push_back(raid.windows.back().bounds);
  } else {
    return false;
  }
  return true;
}

std::shared_ptr<const SceneArt> RaidLoader::finish(const RoomDraft& draft) {
  if (!raid_) return nullptr;
  loadActors(draft, raidArt);
  const auto depth = draft.resources.object("objSwat").depth;
  raid_->legs = draft.resources.animation("sprSwatLegs", depth);
  raid_->stumble = draft.resources.animation("sprSwatStumble", depth);
  return std::move(raid_);
}

}
