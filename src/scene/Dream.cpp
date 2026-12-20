#include "Dream.hpp"

#include "Palette.hpp"
#include "Player.hpp"
#include "Talk.hpp"
#include "Texts.hpp"
#include "WalkRoom.hpp"

#include <glm/vec3.hpp>

#include <span>
#include <string>

namespace oh {
namespace {

struct DreamSpeech {
  std::vector<std::string> textdata::SpeechesT::*pages;
  usize face;
  glm::vec3 light;
};
// Each mask has its own light and its own face.
constexpr DreamSpeech dream[]{{&textdata::SpeechesT::dream_horse_greets, 1, gm::aqua}, {&textdata::SpeechesT::dream_rooster_knows, 0, gm::yellow},
                              {&textdata::SpeechesT::dream_owl_rejects, 2, gm::red}, {&textdata::SpeechesT::dream_horse_warns, 1, gm::aqua},
                              {&textdata::SpeechesT::dream_rooster_hints, 0, gm::yellow}};
constexpr DreamSpeech secondDream[]{{&textdata::SpeechesT::dream_horse_returns, 1, gm::aqua}, {&textdata::SpeechesT::dream_rooster_doubts, 0, gm::yellow},
                                    {&textdata::SpeechesT::dream_owl_insults, 2, gm::red}, {&textdata::SpeechesT::dream_horse_wonders, 1, gm::aqua},
                                    {&textdata::SpeechesT::dream_rooster_asks, 0, gm::yellow}};

constexpr DreamSpeech thirdDream[]{{&textdata::SpeechesT::dream_horse_worries, 1, gm::aqua}, {&textdata::SpeechesT::dream_owl_leaves, 2, gm::red},
                                   {&textdata::SpeechesT::dream_rooster_refuses, 0, gm::yellow}, {&textdata::SpeechesT::dream_horse_advises, 1, gm::aqua},
                                   {&textdata::SpeechesT::dream_rooster_predicts, 0, gm::yellow}};

// The player stops in front of the three chairs.
constexpr f32 dreamLine = 148;
constexpr i32 dreamPause = 20;
constexpr i32 skipDelay = 30;

}

xyz::polymorphic<Scene> DreamArt::start(WalkRoomState&) const { return makeScene<DreamScene>(*this); }

void DreamScene::hold(SceneHold& hold, const SceneFacts& facts) const {
  hold.speaker = brightLight(facts.room, facts.state);
  if (stage > 0) hold.locked = hold.looks = true;
}

Turn DreamScene::step(SceneStage at, const SceneWorld& world) {
  if (at == SceneStage::Talks) listen(world);
  return Turn::Open;
}

void DreamScene::listen(const SceneWorld& world) {
  const auto& input = world.input;
  // Holding RMB wakes the player up. It also skips the words of the moment.
  skip = input.secondaryHeld ? skip + 1 : 0;
  if (skip > skipDelay) {
    world.state.story->over = true;
    return;
  }
  if (stage == 0) {
    if (world.player.position.y >= dreamLine) return;
    stage = 1;
  }
  if (world.talk.talking() || wait-- > 0) return;
  wait = dreamPause;
  const auto index = static_cast<usize>(stage) - 1;
  const std::span<const DreamSpeech> speeches = world.room.id == RoomId::SecondDream ? std::span(secondDream) :
                                                world.room.id == RoomId::ThirdDream ? std::span(thirdDream) : std::span(dream);
  if (index >= speeches.size()) {
    world.state.story->over = true;
    return;
  }
  const auto& speech = speeches[index];
  for (const auto& light : world.room.lights) aimLight(world.room, world.state, light.color, light.color == speech.light ? 1.0F : 0.0F);
  world.talk.say(world.player, {(*texts().speeches).*speech.pages, Face::Dream, speech.face});
  ++stage;
}

}
