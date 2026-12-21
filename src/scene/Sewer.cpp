#include "Sewer.hpp"
#include "Player.hpp"
#include "PlayerCombat.hpp"
#include "PlayerMovement.hpp"
#include "Talk.hpp"
#include "Texts.hpp"
#include <glm/geometric.hpp>
#include <algorithm>

namespace oh {

xyz::polymorphic<Scene> SewerArt::start(RoomState&) const { return makeScene<SewerScene>(*this); }

void SewerScene::report(Progress& progress, const RoomState&) const { progress.shutsHatch = phase != CrocodilePhase::Dies; }

Turn SewerScene::step(SceneStage stage, const SceneWorld& world) {
  if (stage != SceneStage::Talks) return Turn::Open;
  switch (phase) {
    case CrocodilePhase::Waits:
      if (glm::distance(world.player.position, art_->talk.front().position) >= 40) break;
      world.talk.say(world.player, {texts().speeches->crocodile, Face::Crocodile});
      phase = CrocodilePhase::Talks;
      break;
    case CrocodilePhase::Talks:
      frame = frame < 2.33F ? frame + 0.1F : 1;
      if (world.talk.talking()) break;
      phase = CrocodilePhase::Dies;
      frame = 0;
      break;
    case CrocodilePhase::Dies: frame = std::min(static_cast<f32>(art_->die.size() - 1), frame + 0.2F); break;
  }
  const auto& input = world.input;
  if ((input.secondaryPressed || input.attackPressed || input.executePressed) && !world.talk.conversation) takeHiddenMask(world.player, world.players());
  return Turn::Open;
}

void SewerScene::hold(SceneHold& hold, const SceneFacts& facts) const {
  if (!facts.talk.conversation && reachedHiddenMask(facts.player, facts.room, facts.state)) hold.picture.use = UseAction::Take;
}

void SewerScene::draw(std::vector<SpriteDraw>& draws, const SceneFacts&) const {
  const auto& frames = phase == CrocodilePhase::Dies ? art_->die : art_->talk;
  const auto& pose = frames[std::min(static_cast<usize>(frame), frames.size() - 1)];
  auto shade = pose;
  shade.position += glm::vec2(1, 1);
  shade.color = 0x80000000;
  draws.push_back(std::move(shade));
  draws.push_back(pose);
}

}
