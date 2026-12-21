#include "TouchControls.hpp"
#include "scene/Hud.hpp"
#include "scene/Player.hpp"
#include "scene/Text.hpp"
#include "storage/Storage.hpp"
#include <glm/geometric.hpp>
#include <algorithm>
#include <cmath>
#include <string>

namespace oh {
namespace {

// In GMX pixels. An iPad shows 480 of them across, so the large ring is a tenth of its width.
constexpr f32 stickRadius = 24;
constexpr f32 buttonRadius = 16;
constexpr f32 backRadius = 10;
// A finger is wider than it looks, so a touch a little outside of a ring still counts.
constexpr f32 slack = 1.25F;
// A smaller push of a stick does nothing. A larger one walks at full speed, as the keys do.
constexpr f32 walkDead = 0.22F;
constexpr f32 aimDead = 0.24F;
// A menu takes a clear push, because each one moves a line.
constexpr f32 menuPush = 0.5F;
// The stick of the look moves the view from here on.
constexpr f32 farLook = 0.8F;
// How far the crosshair stands from the player: in the middle of a stick and at its rim.
constexpr f32 nearAim = 48;
constexpr f32 farAim = 96;
// An aim stays for three quarters of a second after its finger, so a tap on the attack button still goes there.
constexpr u64 aimSteps = 45;
// A gun that fires as the finger leaves goes on for a sixth of a second, like a short press of the mouse button: one shot
// of most guns and a short burst of the fast ones.
constexpr u64 fireSteps = 8;
// A tap is short and stays where it landed.
constexpr u64 tapSteps = 15;
constexpr f32 tapSlack = 4;
constexpr i32 escapeCode = 41;

// The frames of sprTouchRing and sprTouchDisc, and those of sprTouchIcon. scripts/draw_touch_controls.py draws them.
enum Ring : usize { Large, Small, Tiny, Knob };
enum Icon : usize { Take, Throw, Finish, Pause, Fist, Back };
constexpr i32 ringSize = 48;
constexpr i32 iconSize = 17;

// Colors are 0xAABBGGRR.
constexpr u32 white = 0xffffffff;
constexpr u32 faint = 0x59ffffff;
constexpr u32 dark = 0x6e000000;
// The fuchsia of the interface: a button that is down, and one that matters now.
constexpr u32 lit = 0x968c3cff;
constexpr u32 fuchsia = 0xff8c3cff;

// A shadow one pixel down and to the right keeps the white lines apart from a bright floor.
u32 shadowOf(u32 color) { return ((color >> 24) * 150 / 255) << 24; }

SpriteDraw picture(std::string_view name, usize frame, i32 size, glm::vec2 place, u32 color) {
  const auto middle = static_cast<f32>(size / 2);
  return {.texture = std::string(name) + "_" + std::to_string(frame), .source = {0, 0, size, size},
          .position = glm::floor(place), .origin = {middle, middle}, .color = color};
}

// A ring of one pixel. The inside is checkered, so the room shows through it.
void appendRing(std::vector<SpriteDraw>& draws, Ring ring, glm::vec2 place, u32 line, std::optional<u32> fill) {
  if (fill) draws.push_back(picture("sprTouchDisc", ring, ringSize, place, *fill));
  draws.push_back(picture("sprTouchRing", ring, ringSize, place + glm::vec2(1, 1), shadowOf(line)));
  draws.push_back(picture("sprTouchRing", ring, ringSize, place, line));
}

void appendIcon(std::vector<SpriteDraw>& draws, Icon icon, glm::vec2 place, u32 color) {
  draws.push_back(picture("sprTouchIcon", icon, iconSize, place + glm::vec2(1, 1), shadowOf(color)));
  draws.push_back(picture("sprTouchIcon", icon, iconSize, place, color));
}

// The knob follows the finger to the rim of its stick.
void appendKnob(std::vector<SpriteDraw>& draws, glm::vec2 middle, glm::vec2 pull) {
  const auto length = glm::length(pull);
  if (length > stickRadius) pull *= stickRadius / length;
  appendRing(draws, Knob, middle + pull, white, lit);
}

}

TouchFacts touchFacts(const GameLoop& loop) {
  TouchFacts facts;
  facts.fireOnRelease = loop.settings().fireOnRelease;
  facts.step = loop.steps();
  if (const auto* menu = loop.menu()) {
    const auto* title = menu->title();
    facts.back = !menu->splash() && !(title && title->menu() == TitleScreen::Menu::Main);
    return facts;
  }
  if (const auto* pause = loop.pause()) {
    facts.stage = pause->puzzle() ? TouchStage::Puzzle : TouchStage::Pause;
    return facts;
  }
  const auto& run = loop.run();
  facts.stage = TouchStage::Scene;
  if (run.showsScene()) return facts;
  const auto& player = run.player();
  facts.stage = player.dead() ? TouchStage::Dead : player.talking() || player.choosingMask() ? TouchStage::Talk : TouchStage::Fight;
  if (facts.stage != TouchStage::Fight) return facts;

  const auto weapon = player.inventory().weapon;
  facts.gun = isGun(weapon);
  facts.armed = weapon != WeaponKind::None;
  const auto action = player.cursorAction();
  facts.takes = action == CursorAction::PickUp;
  facts.finishes = action == CursorAction::Execute;
  // The values of the weapons are the frames of their pictures on the floor.
  const auto& pictures = run.room().enemyAssets.weapons;
  if (const auto frame = static_cast<usize>(weapon); facts.armed && frame < pictures.size()) facts.weapon = pictures[frame];
  appendText(facts.rounds, run.room().hudArt.score, player.hud().rounds(), {.anchor = {0, 0}, .alignment = {1, 0.5F}}, white);
  return facts;
}

glm::vec2 TouchControls::center(Button button) const {
  switch (button) {
    case Button::Attack: return view_ - glm::vec2(44, 74);
    case Button::Secondary: return view_ - glm::vec2(102, 48);
    case Button::Finish: return view_ - glm::vec2(34, 132);
    case Button::Back: return {20, 20};
  }
  return {0, 0};
}

bool TouchControls::hits(Button button, glm::vec2 place) const {
  const auto radius = button == Button::Attack ? stickRadius : button == Button::Back ? backRadius : buttonRadius;
  return glm::distance(place, center(button)) <= radius * slack;
}

TouchControls::Stick TouchControls::stick(Role role) const {
  const auto& held = finger(role);
  if (!held) return {};
  const auto pull = held->place - held->origin;
  const auto length = glm::length(pull);
  const auto push = std::min(1.0F, length / stickRadius);
  if (push < (role == Role::Walk ? walkDead : aimDead)) return {.push = push};
  return {pull / length, push};
}

bool TouchControls::rests(const Finger& finger) {
  // A finger that has rested long enough has dropped the weapon. It keeps resting until it leaves, or the game would take
  // its leaving for a throw.
  return !finger.dragged || finger.dragStep - finger.downStep >= static_cast<u64>(Player::dropHoldSteps);
}

void TouchControls::keepAim(const Stick& stick, const TouchFacts& facts) {
  if (!stick.aim) return;
  keptAim_ = *stick.aim;
  keptPush_ = stick.push;
  aimUntil_ = facts.step + aimSteps;
}

bool TouchControls::take(Role role, u64 id, glm::vec2 place, const TouchFacts& facts) {
  auto& held = finger(role);
  if (held) return false;
  held = Finger{.id = id, .origin = place, .place = place, .downStep = facts.step};
  return true;
}

void TouchControls::deactivate() {
  active_ = false;
  fingers_ = {};
  aimUntil_ = fireUntil_ = 0;
}

std::vector<TouchControls::Asked> TouchControls::touch(u64 id, Phase phase, glm::vec2 place, const TouchFacts& facts) {
  active_ = true;
  std::vector<Asked> asked;
  const auto stage = facts.stage;
  const bool fights = stage == TouchStage::Fight;
  if (phase == Phase::Down) {
    if (facts.back && hits(Button::Back, place)) return {{Press::Back}};
    if (stage == TouchStage::Dead) return {{Press::Restart}};
    if (stage == TouchStage::Scene) return {{Press::Attack}};
    if (stage == TouchStage::Puzzle) {
      if (take(Role::Pointer, id, place, facts)) asked.push_back({Press::Attack});
    } else if (fights && hits(Button::Attack, place)) {
      // A gun that waits for the finger to leave only aims now.
      if (take(Role::Attack, id, place, facts) && !(facts.gun && facts.fireOnRelease)) asked.push_back({Press::Attack});
    } else if (fights && hits(Button::Secondary, place)) {
      if (take(Role::Secondary, id, place, facts)) asked.push_back({Press::Secondary});
    } else if (fights && hits(Button::Finish, place)) {
      asked.push_back({Press::Finish});
    } else if (inWalkZone(place)) {
      take(Role::Walk, id, place, facts);
    } else if (fights) {
      take(Role::Look, id, place, facts);
    } else {
      asked.push_back({Press::Attack});
    }
    return asked;
  }

  for (usize index = 0; index < fingers_.size(); ++index) {
    auto& held = fingers_[index];
    if (!held || held->id != id) continue;
    const auto role = static_cast<Role>(index);
    held->place = place;
    const auto pull = stick(role);
    if (pull.aim && !held->dragged) {
      held->dragged = true;
      held->dragStep = facts.step;
    }
    if (phase == Phase::Move) return asked;
    const auto finger = *held;
    held.reset();
    if (phase == Phase::Cancel) return asked;
    // A finger that went out and came back to the middle has changed its mind.
    const bool calledOff = finger.dragged && !pull.aim;
    const bool tap = facts.step - finger.downStep <= tapSteps && !finger.dragged && glm::distance(finger.place, finger.origin) < tapSlack;
    switch (role) {
      case Role::Attack:
        keepAim(pull, facts);
        if (fights && facts.gun && facts.fireOnRelease && !calledOff) {
          asked.push_back({Press::Attack});
          fireUntil_ = facts.step + fireSteps;
        }
        break;
      case Role::Secondary:
        keepAim(pull, facts);
        if (fights && !calledOff) asked.push_back({Press::SecondaryRelease});
        break;
      case Role::Look:
        keepAim(pull, facts);
        [[fallthrough]];
      case Role::Walk:
        // In a fight a tap picks an enemy. Everywhere else it confirms, like a finger beside the stick.
        if (tap) asked.push_back(fights ? Asked{Press::Lock, finger.place - view_ * 0.5F} : Asked{Press::Attack});
        break;
      case Role::Pointer:
      case Role::Count: break;
    }
    return asked;
  }
  return asked;
}

void TouchControls::touch(u64 finger, Phase phase, glm::vec2 place, const TouchFacts& facts, GameLoop& loop) {
  for (const auto& [press, at] : touch(finger, phase, place, facts)) {
    switch (press) {
      case Press::Attack: loop.press(GameLoop::Button::Left); break;
      case Press::Secondary: loop.press(GameLoop::Button::Right); break;
      case Press::SecondaryRelease: loop.release(GameLoop::Button::Right); break;
      case Press::Finish: loop.press(loop.settings().key(Control::Execute)); break;
      case Press::Back: loop.press(keyFor(escapeCode)); break;
      case Press::Restart: loop.press(loop.settings().key(Control::Restart)); break;
      case Press::Lock: loop.tap(at); break;
    }
  }
}

void TouchControls::apply(PlayerInput& input, const TouchFacts& facts) const {
  input.assist = true;
  const bool fights = facts.stage == TouchStage::Fight;
  if (const auto walk = stick(Role::Walk); walk.aim) {
    if (fights) {
      input.movement = *walk.aim;
    } else if (walk.push >= menuPush) {
      // A menu moves by one line for each push, so a slanted push must not change the value of the line as well.
      const bool sideways = std::abs(walk.aim->x) > std::abs(walk.aim->y);
      input.movement = sideways ? glm::vec2(std::copysign(1.0F, walk.aim->x), 0) : glm::vec2(0, std::copysign(1.0F, walk.aim->y));
    }
  }
  if (const auto& pointer = finger(Role::Pointer)) {
    input.look = pointer->place - view_ * 0.5F;
    input.attackHeld = true;
  }
  if (!fights) return;

  // The stick of the attack leads, then that of the throw, then the look, and last the aim that a finger has left behind.
  auto aim = stick(Role::Attack);
  if (!aim.aim) aim = stick(Role::Secondary);
  const auto look = stick(Role::Look);
  if (!aim.aim) aim = look;
  if (!aim.aim && facts.step < aimUntil_) aim = {keptAim_, keptPush_};
  if (aim.aim) input.look = *aim.aim * glm::mix(nearAim, farAim, aim.push);
  if (look.aim && look.push >= farLook) input.lookFurther = true;

  const bool waits = facts.gun && facts.fireOnRelease;
  if ((finger(Role::Attack) && !waits) || facts.step < fireUntil_) input.attackHeld = true;
  if (const auto& secondary = finger(Role::Secondary); secondary && rests(*secondary)) input.secondaryHeld = true;
}

void TouchControls::append(std::vector<SpriteDraw>& draws, const TouchFacts& facts) const {
  if (!active_) return;
  const auto stage = facts.stage;
  const bool menu = stage == TouchStage::Menu || stage == TouchStage::Pause || stage == TouchStage::Puzzle;
  if (facts.back) {
    appendRing(draws, Tiny, center(Button::Back), white, dark);
    appendIcon(draws, menu ? Back : Pause, center(Button::Back), white);
  }
  if (stage == TouchStage::Dead || stage == TouchStage::Scene || stage == TouchStage::Puzzle) return;

  // The stick begins under the finger that walks. Until then a pale ring shows where a left thumb may land.
  if (const auto& walk = finger(Role::Walk)) {
    appendRing(draws, Large, walk->origin, white, dark);
    appendKnob(draws, walk->origin, walk->place - walk->origin);
  } else {
    appendRing(draws, Large, {56, view_.y - 74}, faint, std::nullopt);
  }
  if (stage != TouchStage::Fight) return;

  const auto& secondary = finger(Role::Secondary);
  const bool useful = facts.takes || facts.armed;
  const auto second = center(Button::Secondary);
  appendRing(draws, Small, second, useful ? white : faint, secondary ? lit : dark);
  appendIcon(draws, facts.takes || !facts.armed ? Take : Throw, second, useful ? white : faint);
  if (secondary && secondary->dragged) appendKnob(draws, second, secondary->place - secondary->origin);

  const auto& attack = finger(Role::Attack);
  const auto first = center(Button::Attack);
  const bool calledOff = attack && attack->dragged && !stick(Role::Attack).aim;
  appendRing(draws, Large, first, white, attack && !calledOff ? lit : dark);
  if (facts.weapon) {
    // Only the shape of the weapon, in white like the icons, and as it lies on the floor.
    auto weapon = *facts.weapon;
    weapon.rotation = 0;
    weapon.scale = {1, 1};
    weapon.white = true;
    for (const auto& [shift, color] : {std::pair(glm::vec2(1, 1), shadowOf(white)), std::pair(glm::vec2(0, 0), white)}) {
      weapon.position = first + shift;
      weapon.color = color;
      draws.push_back(weapon);
    }
  } else {
    appendIcon(draws, Fist, first, white);
  }
  if (attack && attack->dragged) appendKnob(draws, first, attack->place - attack->origin);
  // The game counts the rounds in the bottom-left corner, where the thumb walks. Here they stand below the buttons.
  for (const auto& [shift, color] : {std::pair(glm::vec2(1, 1), fuchsia), std::pair(glm::vec2(0, 0), white)}) {
    for (auto letter : facts.rounds) {
      letter.position = view_ - glm::vec2(8, 14) + shift;
      letter.color = color;
      draws.push_back(std::move(letter));
    }
  }

  // Space does more than the crosshair of the game announces, such as a cut throat. So the button is always there, and it
  // lights up for somebody on the floor.
  const auto third = center(Button::Finish);
  appendRing(draws, Small, third, facts.finishes ? white : faint, facts.finishes ? std::optional(lit) : std::nullopt);
  appendIcon(draws, Finish, third, facts.finishes ? white : faint);

  if (const auto& look = finger(Role::Look); look && look->dragged) {
    appendRing(draws, Small, look->origin, faint, std::nullopt);
    appendKnob(draws, look->origin, look->place - look->origin);
  }
}

}
