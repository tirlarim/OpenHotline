#include "Ritual.hpp"

#include "Decoration.hpp"
#include "Effects.hpp"
#include "Hud.hpp"
#include "Mission.hpp"
#include "Player.hpp"
#include "PlayerMovement.hpp"
#include "Talk.hpp"
#include "Texts.hpp"
#include "WalkRoom.hpp"

namespace oh {
namespace {

constexpr i32 pause = 20;
// One of them breathes out this many steps after he has put the cigarette down. He looks to the left in his picture.
constexpr i32 breath = 100;

}

xyz::polymorphic<Scene> RitualArt::start(WalkRoomState&) const { return makeScene<RitualScene>(*this); }

void RitualScene::hold(SceneHold& hold, const SceneFacts&) const {
  hold.camera.speaker = art_->victim;
  if (!ritual.holdsPlayer()) return;
  hold.player.limitTo(PlayerControl::Look);
  hold.picture.lit = hold.picture.showsBars = true;
  hold.camera.showsSpeaker = hold.picture.hidesCrosshair = true;
  // Nobody sends the player to the car while the men at the pentagram speak. The sign rises again after that.
  hold.picture.hidesWay = true;
}

void RitualScene::report(Progress& progress, const WalkRoomState&) const {
  // The player hears the two men to the end, and their picture leaves the view. In the source he can drive away below the banner.
  if (!ritual.over()) progress.carReady = false;
  progress.hearsOut = true;
}

Turn RitualScene::step(SceneStage stage, const SceneWorld& world) {
  if (stage == SceneStage::Talks) speak(world);
  return Turn::Open;
}

void RitualScene::speak(const SceneWorld& world) {
  for (const auto& decoration : world.room.decorations) {
    if (!decoration.smokes) continue;
    const auto cycle = static_cast<i32>(decoration.pause + static_cast<f32>(decoration.frames.size()) / decoration.frameSpeed);
    const auto& smoker = decoration.frames.front();
    if (world.state.effects.ticks > cycle && world.state.effects.ticks % cycle == breath) exhaleSmoke(world.state.effects, smoker.position, smoker.rotation - 180);
  }

  const auto& words = *texts().speeches;
  const auto follow = [&](const Speech& speech, RitualPhase next) {
    if (world.talk.talking() || --ritual.wait >= 0) return;
    world.talk.say(world.player, speech);
    ritual.phase = next;
    ritual.wait = pause;
  };
  switch (ritual.phase) {
    case RitualPhase::Waiting:
      // The player lets go of his hostage first, and the banner leaves the screen.
      if (!missionDone(world.state) || !world.hud.bannerText().empty() || world.player.execution || world.player.shield) break;
      world.player.velocity = {0, 0};
      world.player.attacking = false;
      world.player.secondaryHold = 0;
      world.player.lock.reset();
      follow({words.brandon_chants, Face::Brandon}, RitualPhase::Chant);
      break;
    case RitualPhase::Chant: follow({words.wiley_asks, Face::Wiley}, RitualPhase::Question); break;
    case RitualPhase::Question: follow({words.brandon_scolds, Face::Brandon}, RitualPhase::Scolding); break;
    case RitualPhase::Scolding:
      if (world.talk.talking()) break;
      ritual.phase = RitualPhase::Over;
      returnFromScene(world.player, world.players().ground());
      break;
    case RitualPhase::Over: break;
  }
}

}
