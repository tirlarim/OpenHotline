#include "BikerLoader.hpp"

#include "scene/Biker.hpp"

#include <string_view>
#include <utility>

namespace oh::gmx {

BikerArt& BikerLoader::biker() {
  if (!biker_) biker_ = std::make_shared<BikerArt>();
  return *biker_;
}

bool BikerLoader::place(RoomInstance& instance, const RoomDraft& draft) {
  // The first player finds another golf bag when he comes for the biker.
  if (draft.room.id != RoomId::PhoneCompanyOffice || (instance.name != "objGolfBag" && instance.name != "objBoss2")) return false;
  const auto& draw = instance.draw;
  const auto signs = draft.resources.object("objEffectorHouse").depth;
  const auto placed = [&](std::string_view sprite, f32 rotation) {
    auto frames = draft.resources.animation(sprite, draw.depth);
    for (auto& frame : frames) {
      frame.position = draw.position;
      frame.rotation = rotation;
    }
    return frames;
  };
  const auto arrow = [&] {
    auto sign = draft.resources.animation("sprArrow", signs).front();
    sign.position = draw.position;
    return sign;
  };
  if (instance.name == "objGolfBag") {
    auto frames = placed(instance.sprite, 20);
    const auto bounds = enclosingBox(collisionShape(draft.resources.sprite(instance.sprite).mask, draw.position, 20));
    biker().bag = {std::move(frames), bounds, arrow()};
    return true;
  }
  const auto art = [&](std::string_view sprite, std::string_view object) { return draft.resources.animation(sprite, draft.resources.object(object).depth); };
  auto& scene = biker();
  scene.position = draw.position;
  scene.computer = art("sprBoss2Computer", "objBoss2");
  scene.legs = art("sprBikerLegs", "objBoss2");
  scene.walk = art("sprBoss2Walk", "objBoss2");
  scene.draw = art("sprBoss2WalkCleaver", "objBoss2");
  scene.swing = art("sprBoss2AttackCleaver", "objBoss2");
  scene.toss = art("sprBoss2Throw", "objBoss2");
  scene.dodge = art("sprBoss2Dodge", "objBoss2");
  scene.pry = art("sprBoss2Pry", "objBoss2Pry");
  scene.rise = art("sprBoss2GetUp2", "objBoss2GetUp");
  scene.fall = art("sprBoss2CrawlStart", "objBoss2Crawl");
  scene.crawl = art("sprBoss2Crawl", "objBoss2Crawl");
  scene.finish = art("sprPClubBoss2", "objPClubBoss2");
  scene.clubbed = art("sprBoss2Clubbed", "objPClubBoss2");
  scene.cleaver = art("sprCleaver", "objCleaver").front();
  scene.pryMask = draft.resources.sprite("sprBoss2Pry").mask;
  scene.pryRoom = draft.resources.sprite("sprBoss2PryMask").mask;
  scene.arrow = arrow();
  return true;
}

std::shared_ptr<const SceneArt> BikerLoader::finish(const RoomDraft&) { return std::move(biker_); }

}
