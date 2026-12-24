#pragma once
#include "scene/Collision.hpp"
#include "scene/GameLoop.hpp"
#include "scene/GmxScene.hpp"
#include "scene/PlayerInput.hpp"
#include "scene/SceneHold.hpp"
#include "scene/Settings.hpp"
#include <types/types.h>
#include <glm/vec2.hpp>
#include <array>
#include <optional>
#include <vector>

namespace oh {

// What the fingers can do now.
enum class TouchStage : u8 {
  // The title and its menus: a tap on a line chooses it. A finger drags the row of chapters, and arrows at the sides turn
  // the other pages.
  Menu,
  // The same in the pause menu.
  Pause,
  // The puzzle of the letters: every finger is its pointer.
  Puzzle,
  // The results and the other pictures between the rooms: a finger anywhere goes on.
  Scene,
  // Somebody speaks, a cut scene holds the player or he chooses a mask: a finger points and clicks like the mouse, or
  // drags the column of masks, and nothing but the pause is on the screen.
  Talk,
  Fight,
  // A finger anywhere tries again.
  Dead
};

// What the controls of the touch screen need to know about the game in a frame.
struct TouchFacts {
  TouchStage stage = TouchStage::Menu;
  // What the player has in his hands.
  bool gun = false;
  bool armed = false;
  // A weapon lies at his feet.
  bool takes = false;
  // Somebody lies at his feet.
  bool finishes = false;
  // Nobody fights here, see RoomSession::calm.
  bool calm = false;
  // The last page of the results offers the mission again.
  bool replays = false;
  // The attack button does this here instead of a blow, and shows it.
  std::optional<UseAction> use;
  // The picture of his weapon, for the attack button, and the part of it that is not transparent, from its origin.
  std::optional<SpriteDraw> weapon;
  CollisionBox weaponBounds{0, 0, 0, 0};
  // The rounds or the knives that he has left, as a text that ends at the origin.
  std::vector<SpriteDraw> rounds;
  // When a gun fires, as the options say.
  GunFire gunFire = GunFire::OnRelease;
  // The steps of the loop so far. An aim outlives its finger by some of them.
  u64 step = 0;
  // Something is open that the player can leave. On the first page of the title the way back would close the game.
  bool back = true;
  // The page turns or changes a value to the sides, such as the pages of the controls or a volume.
  bool arrows = false;
  // The page follows a finger that drags it, such as the row of chapters or the column of masks. Only a finger that has
  // not slid taps there, and only as it leaves.
  bool scrolls = false;
};

TouchFacts touchFacts(const GameLoop& loop);

// The controls of the touch screen: which finger does what, what that means for the player, and the pictures of the
// buttons. Places are in GMX pixels of the view, from its top-left corner, so the buttons are as large as the game draws
// them. Nothing here knows the system, so the tests can move the fingers.
//
// In a menu a tap on a line chooses it, and a finger that slides away before it leaves changes its mind. The row of
// chapters and the column of masks follow a finger that slides. The other pages that turn to the sides have an arrow on
// each side, which holds the direction like a key.
//
// In a fight a finger in the left part of the view walks with a stick that begins under it. The attack button is a stick too: fists and
// blunt weapons hit when the finger lands, and pulling the finger away from where it landed aims by hand. A gun is loud, so
// it fires only when the finger leaves, and a finger that came back to the middle has called the shot off. The options can
// make it fire as the finger lands instead, or while the finger holds the stick at its rim: then a smaller pull only aims,
// and a tap without a pull is still a quick shot. The second
// button takes and throws in the same way, and a finger that rests on it drops the weapon. A finger anywhere else turns the
// player without an attack, and far from where it landed it looks further. A short tap on somebody locks the aim on him.
//
// The middle of a stick stays where the finger landed. A finger that is far outside is at the rim, and only a finger that
// comes back lets go, so the knob on the screen is always what the game reads.
class TouchControls {
public:
  enum class Phase : u8 { Down, Move, Up, Cancel };
  // A tap locks the aim on somebody in a fight and chooses a line in a menu.
  enum class Press : u8 { Attack, Secondary, SecondaryRelease, Finish, Back, Restart, Tap };
  struct Asked {
    Press press;
    // For a tap: its place from the center of the view.
    glm::vec2 place{0, 0};
  };

  // The size of the view. The buttons stand in its corners.
  void resize(glm::vec2 view) { view_ = view; }
  glm::vec2 view() const { return view_; }
  // A finger lands, moves or leaves. Returns what it asks the game for, in this order.
  std::vector<Asked> touch(u64 finger, Phase phase, glm::vec2 place, const TouchFacts& facts);
  // The same, and the game hears it.
  void touch(u64 finger, Phase phase, glm::vec2 place, const TouchFacts& facts, GameLoop& loop);
  // The player last touched the screen, rather than a mouse or the keys.
  bool active() const { return active_; }
  // What the game shows in this frame. The controls of a fight wait for a calm moment after a talk or a cut scene.
  void follow(const TouchFacts& facts);
  // A mouse or a key takes over until the next touch. No finger stays down behind it.
  void deactivate();
  // Walking, aiming and the buttons that are down.
  void apply(PlayerInput& input, const TouchFacts& facts) const;
  // The pictures of the controls. Nothing while a mouse or the keys play.
  void append(std::vector<SpriteDraw>& draws, const TouchFacts& facts) const;

  enum class Button : u8 { Attack, Secondary, Finish, Back, Previous, Next };
  // The middle of a button in the view.
  glm::vec2 center(Button button) const;

private:
  enum class Role : u8 { Walk, Look, Attack, Secondary, Pointer, Arrow, Count };

  struct Finger {
    u64 id = 0;
    glm::vec2 origin{0, 0};
    glm::vec2 place{0, 0};
    u64 downStep = 0;
    // It has left the middle of its stick at least once, and when.
    bool dragged = false;
    u64 dragStep = 0;
    // The attack button used something as the finger landed, so it does not fire again when the finger leaves.
    bool used = false;
    // It holds the stick of a gun at the rim, and the gun fires.
    bool firing = false;
    // Where the finger began to drag a page that follows it.
    glm::vec2 grab{0, 0};
  };

  struct Stick {
    // Empty in the middle.
    std::optional<glm::vec2> aim;
    // From the middle to the rim, 0 to 1.
    f32 push = 0;
  };

  const std::optional<Finger>& finger(Role role) const { return fingers_[static_cast<usize>(role)]; }
  std::optional<Finger>& finger(Role role) { return fingers_[static_cast<usize>(role)]; }
  bool take(Role role, u64 id, glm::vec2 place, const TouchFacts& facts);
  bool hits(Button button, glm::vec2 place) const;
  bool inWalkZone(glm::vec2 place) const { return place.x < view_.x * 0.42F; }
  std::vector<Asked> touchMenu(u64 id, Phase phase, glm::vec2 place, const TouchFacts& facts);
  Stick stick(Role role) const;
  // The finger rests on the second button. The game counts the steps and drops the weapon.
  static bool rests(const Finger& finger);
  // The finger of a stick has left: its aim stays for a moment.
  void keepAim(const Stick& stick, const TouchFacts& facts);

  glm::vec2 view_{480, 270};
  // An iPad usually has nothing but the touch screen, so the controls are there from the start.
  bool active_ = true;
  std::array<std::optional<Finger>, static_cast<usize>(Role::Count)> fingers_;
  glm::vec2 keptAim_{0, 0};
  f32 keptPush_ = 0;
  u64 aimUntil_ = 0;
  // A gun that fires when the finger leaves goes on for these steps, like a short press of the mouse button.
  u64 fireUntil_ = 0;
  // The controls of a fight stay hidden until this step.
  u64 calmUntil_ = 0;
  // The pause button stays faint in a room until a finger touches it. Then it shows itself until this step.
  u64 pauseShownUntil_ = 0;
  // A finger that pointed in a talk still points until the game has read its click.
  glm::vec2 keptPointer_{0, 0};
  u64 pointerUntil_ = 0;
  // The player is dead since this step.
  bool dead_ = false;
  u64 deadSince_ = 0;
};

}
