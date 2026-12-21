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

// What the attack button does where it does not hit, for the icon on the touch screen: take or put something, answer a
// telephone, speak to somebody, open a door or a window, or use a machine.
enum class UseAction : u8 { Take, Put, Phone, Talk, Open, Use };

// What is left to the player, from everything to nothing.
enum class PlayerControl : u8 {
  Full,
  // He looks around with the mouse.
  Look,
  None
};

// Where the view goes, from the freest way to the strictest one.
enum class CameraMode : u8 {
  // Ahead of the player.
  Ahead,
  // It rests at him.
  Centered,
  // The same without easing.
  Fixed,
  // It has left him and stands still.
  Stands,
  // Nothing moves it, not even a scene that shows somebody else.
  Stops
};

// What the player cannot do, and what others cannot do to him.
struct PlayerHold {
  PlayerControl control = PlayerControl::Full;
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

  // He does not turn to the cursor, because the scene turns him itself.
  bool turned = false;

  // The strictest scene counts.
  void limitTo(PlayerControl limit) { control = std::max(control, limit); }
  // The slowest pace counts.
  void slowTo(f32 speed) { pace = std::min(pace.value_or(speed), speed); }
};

struct CameraHold {
  CameraMode mode = CameraMode::Ahead;
  // The view stays with the biker while somebody speaks. Otherwise, words take it away from him.
  bool staysInTalk = false;
  // It goes to the speaker, also between his words.
  bool showsSpeaker = false;
  // Where that is.
  std::optional<glm::vec2> speaker;
  // It goes to this place, whoever speaks.
  std::optional<glm::vec2> subject;

  // The strictest scene counts.
  void limitTo(CameraMode limit) { mode = std::max(mode, limit); }
};

// What the picture shows and what it hides.
struct PictureHold {
  bool hidesCrosshair = false;
  // What a click would do here.
  std::optional<CursorAction> cursor;
  // The attack button does this here instead of a blow.
  std::optional<UseAction> use;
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
// scene sets its own part in one function beside its code, and RoomSession::sceneHold asks all of them. Flags with different
// meanings stay apart, even if the same scenes set them today.
struct SceneHold {
  PlayerHold player;
  CameraHold camera;
  PictureHold picture;
};

}
