#include "Ritual.hpp"

#include "PlayerMovement.hpp"
#include "Texts.hpp"
#include "WalkSession.hpp"

#include <glm/geometric.hpp>

namespace oh {
namespace {

constexpr i32 pause = 20;
// One of them breathes out this many steps after he has put the cigarette down. He looks to the left in his picture.
constexpr i32 breath = 100;

}

void WalkSession::ritualHolds(SceneHold& hold) const {
  if (state_.ritual) hold.speaker = room_->ritual->victim;
  if (!ritualHoldsPlayer()) return;
  hold.locked = hold.looks = hold.lit = true;
  hold.showsSpeaker = hold.hidesCrosshair = true;
  // Nobody sends the player to the car while the men at the pentagram speak. The sign rises again after that.
  hold.hidesWay = true;
}

void WalkSession::stepRitual() {
  if (!state_.ritual) return;
  for (const auto& decoration : room_->decorations) {
    if (!decoration.smokes) continue;
    const auto cycle = static_cast<i32>(decoration.pause + static_cast<f32>(decoration.frames.size()) / decoration.frameSpeed);
    const auto& smoker = decoration.frames.front();
    if (state_.effects.ticks > cycle && state_.effects.ticks % cycle == breath) exhaleSmoke(state_.effects, smoker.position, smoker.rotation - 180);
  }

  auto& ritual = *state_.ritual;
  const auto& words = *texts().speeches;
  const auto follow = [&](const Speech& speech, RitualPhase next) {
    if (talking() || --ritual.wait >= 0) return;
    talk_.say(player_, speech);
    ritual.phase = next;
    ritual.wait = pause;
  };
  switch (ritual.phase) {
    case RitualPhase::Waiting:
      // The player lets go of his hostage first, and the banner leaves the screen.
      if (!missionDone() || !hud_.bannerText().empty() || executing() || player_.shield) break;
      player_.velocity = {0, 0};
      player_.attacking = false;
      player_.secondaryHold = 0;
      player_.lock.reset();
      follow({words.brandon_chants, Face::Brandon}, RitualPhase::Chant);
      break;
    case RitualPhase::Chant: follow({words.wiley_asks, Face::Wiley}, RitualPhase::Question); break;
    case RitualPhase::Question: follow({words.brandon_scolds, Face::Brandon}, RitualPhase::Scolding); break;
    case RitualPhase::Scolding:
      if (talking()) break;
      ritual.phase = RitualPhase::Over;
      returnFromScene(player_, ground());
      break;
    case RitualPhase::Over: break;
  }
}

}
