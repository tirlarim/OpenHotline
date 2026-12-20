#pragma once

#include "DizzyView.hpp"
#include "GmxScene.hpp"

#include <types/types.h>

#include <glm/vec2.hpp>

#include <algorithm>
#include <optional>
#include <vector>

namespace oh {

enum class CursorAction : u8;

// What the player cannot do, and what others cannot do to him.
struct PlayerHold {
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
  // The biker has his cleaver in his hand, or has put it away. Otherwise, the room decides.
  std::optional<bool> armed;

  // A step does not turn him to the cursor, because the scene turns him itself.
  bool turned = false;
  // The same for a frame between two steps.
  bool keepsFacing = false;

  // The slowest pace counts.
  void slowTo(f32 speed) { pace = std::min(pace.value_or(speed), speed); }
};

// Where the view goes.
struct CameraHold {
  // Nothing moves the camera, not even a scene that shows somebody else.
  bool stops = false;
  // The view has left the player and stands still.
  bool stands = false;
  // It comes back to him, also while somebody speaks.
  bool returns = false;
  // It rests at the player and does not look ahead.
  bool centered = false;
  // The same without easing.
  bool fixed = false;
  // It goes to the speaker, also between his words.
  bool showsSpeaker = false;
  // Where that is.
  std::optional<glm::vec2> speaker;
  // It goes to this place, whoever speaks.
  std::optional<glm::vec2> subject;
};

// What the picture shows and what it hides.
struct PictureHold {
  bool hidesCrosshair = false;
  // What a click would do here.
  std::optional<CursorAction> cursor;
  // The interface of the story, without the points.
  bool storyHud = false;
  // Nothing but the sign to restart appears after the death of the player.
  bool quietHud = false;
  // No sign shows the player the way out.
  bool hidesWay = false;
  // The arrows show the way out, also where nobody fights.
  bool showsWay = false;
  // The knives of the biker have a sign although nobody counts points.
  bool showsArms = false;
  // The black bars stay between the words of two people.
  bool showsBars = false;
  // The black bars stay while noise covers the view.
  bool keepsBars = false;

  // Oscar sees like everybody else.
  bool lit = false;
  // The pale sky of the hospital shines behind the room.
  bool paleSky = false;
  // Somebody who is no enemy glows here in the dark.
  std::optional<glm::vec2> glow;
  // Nothing is left of the player.
  bool gone = false;
  // The player walks on other legs. They outlive the step.
  const std::vector<SpriteDraw>* legs = nullptr;
  // The player sees everything twice.
  std::optional<DizzyView> vision;
};

// What the scenes of the room take from the player at this moment, and what they want from the view and the picture. Every
// scene sets its own part in one function beside its code, and WalkSession::sceneHold asks all of them. Flags with different
// meanings stay apart, even if the same scenes set them today.
struct SceneHold {
  PlayerHold player;
  CameraHold camera;
  PictureHold picture;
};

}
