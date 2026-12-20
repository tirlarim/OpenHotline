#pragma once

#include <types/types.h>

#include <glm/vec2.hpp>

#include <algorithm>
#include <optional>

namespace oh {

// What the scenes of the room take from the player at this moment. Every scene sets its own flags in one function beside
// its code, and WalkSession::sceneHold asks all of them. Flags with different meanings stay apart, even if the same scenes
// set them today.
struct SceneHold {
  // The player does nothing.
  bool locked = false;
  // A locked player still looks around with the mouse.
  bool looks = false;
  // He does not, whatever another scene allows.
  bool blind = false;
  // He does not walk and does not push doors.
  bool pinned = false;
  // He only walks.
  bool noCombat = false;
  // The fastest that he walks here.
  std::optional<f32> pace;
  // Bullets cannot hurt him.
  bool safe = false;
  // They can, even if the inspector protects him: the story needs his death.
  bool mortal = false;
  // The enemies wait for the end of the scene.
  bool enemiesWait = false;

  // A step does not turn him to the cursor, because the scene turns him itself.
  bool turned = false;
  // The same for a frame between two steps.
  bool keepsFacing = false;

  // Nothing moves the camera, not even a scene that shows somebody else.
  bool cameraStops = false;
  // The view has left the player and stands still.
  bool viewStands = false;
  // It comes back to him, also while somebody speaks.
  bool viewReturns = false;
  // It rests at the player and does not look ahead.
  bool centered = false;
  // The same without easing.
  bool viewFixed = false;
  // It goes to the speaker, also between his words.
  bool showsSpeaker = false;
  // It goes to this place.
  std::optional<glm::vec2> subject;

  bool hidesCrosshair = false;
  // The interface of the story, without the points.
  bool storyHud = false;
  // Nothing but the sign to restart appears after the death of the player.
  bool quietHud = false;
  // No sign sends the player to the car yet.
  bool hidesWay = false;
  // The knives of the biker have a sign although nobody counts points.
  bool showsArms = false;
  // Oscar sees like everybody else.
  bool lit = false;

  // The slowest pace counts.
  void slowTo(f32 speed) { pace = std::min(pace.value_or(speed), speed); }
};

}
