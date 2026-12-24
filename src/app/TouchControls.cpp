#include "TouchControls.hpp"
#include "scene/Hud.hpp"
#include "scene/Player.hpp"
#include "scene/Text.hpp"
#include "storage/Storage.hpp"
#include <glm/geometric.hpp>
#include <algorithm>
#include <cmath>
#include <span>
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
// A gun that fires at the rim of its stick starts there and goes on until the finger is this far back. The gap keeps a
// finger that trembles at the rim from firing shot after shot.
constexpr f32 rimFire = 0.9F;
constexpr f32 rimHold = 0.7F;
// A tap is short and stays where it landed.
constexpr u64 tapSteps = 15;
constexpr f32 tapSlack = 4;
// A finger on a line of a menu may slide this far and still choose it when it leaves.
constexpr f32 menuSlack = 12;
// On a page that follows the finger, one that has slid further than this drags it. That is about as far as the lists of
// the system let a finger slide before they move.
constexpr f32 dragSlack = 4;
// A finger that pointed in a talk points for two more steps, so the step that reads its click still sees it.
constexpr u64 pointerSteps = 2;
// The pause button in a fight is a faint shape, so it does not draw the eye. A touch shows it for three seconds.
constexpr u32 hiddenAlpha = 26;
constexpr u64 pauseShowSteps = 180;
// The controls of a fight come back half a second after a talk or a cut scene, so they do not flash between two lines.
constexpr u64 calmSteps = 30;
// A tap tries again only this long after the death. The thumbs are still on the screen when the player dies, and one of
// them often taps the attack button once more: that tap must not start the room again before he has seen what happened.
constexpr u64 restartSteps = 30;
constexpr i32 escapeCode = 41;

// The frames of sprTouchRing and sprTouchDisc, and those of sprTouchIcon. scripts/draw_touch_controls.py draws them.
enum Ring : usize { Large, Small, Tiny, Knob };
enum Icon : usize { Take, Throw, Finish, Pause, Fist, Back, Put, Phone, Talk, Open, Use };

Icon iconOf(UseAction action) {
  switch (action) {
    case UseAction::Take: return Take;
    case UseAction::Put: return Put;
    case UseAction::Phone: return Phone;
    case UseAction::Talk: return Talk;
    case UseAction::Open: return Open;
    case UseAction::Use: return Use;
  }
  return Use;
}
constexpr i32 ringSize = 48;
constexpr i32 iconSize = 17;

// The shape of a weapon on the attack button fills about this box. The pictures on the floor run from 8 to 44 pixels across,
// so a small one grows by whole pixels, and only the cue shrinks.
constexpr glm::vec2 weaponBox{28, 20};
constexpr f32 widestWeapon = 34;

f32 weaponScale(glm::vec2 size) {
  if (size.x <= 0 || size.y <= 0) return 1;
  if (size.x > widestWeapon) return widestWeapon / size.x;
  return std::max(1.0F, std::floor(std::min(weaponBox.x / size.x, weaponBox.y / size.y)));
}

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
void appendKnob(std::vector<SpriteDraw>& draws, glm::vec2 middle, glm::vec2 pull, u32 fill = lit) {
  const auto length = glm::length(pull);
  if (length > stickRadius) pull *= stickRadius / length;
  appendRing(draws, Knob, middle + pull, white, fill);
}

// The finger on the attack button only aims at first, and the shot comes later.
bool aimsFirst(const TouchFacts& facts) { return facts.gun && facts.gunFire != GunFire::OnTouch; }

}

TouchFacts touchFacts(const GameLoop& loop) {
  TouchFacts facts;
  facts.gunFire = loop.settings().gunFire;
  facts.step = loop.steps();
  if (const auto* menu = loop.menu()) {
    const auto* title = menu->title();
    facts.back = !menu->splash() && !(title && title->menu() == TitleScreen::Menu::Main);
    facts.arrows = menu->controls() || (title && title->menu() == TitleScreen::Menu::Volume);
    // The details of a chapter stay on it.
    facts.scrolls = menu->chapters() && !menu->chapters()->details();
    return facts;
  }
  if (const auto* pause = loop.pause()) {
    facts.stage = pause->puzzle() ? TouchStage::Puzzle : TouchStage::Pause;
    return facts;
  }
  const auto& run = loop.run();
  facts.stage = TouchStage::Scene;
  if (const auto results = run.results()) facts.replays = results->page() == ResultsPage::Complete;
  if (run.showsScene()) return facts;
  const auto& player = run.player();
  const bool watches = player.talking() || player.choosingMask() || player.heldByScene();
  facts.stage = player.dead() ? TouchStage::Dead : watches ? TouchStage::Talk : TouchStage::Fight;
  facts.scrolls = facts.stage == TouchStage::Talk && player.choosingMask();
  if (facts.stage != TouchStage::Fight) return facts;

  facts.calm = player.calm();
  const auto weapon = player.inventory().weapon;
  facts.gun = isGun(weapon);
  facts.armed = weapon != WeaponKind::None;
  const auto action = player.cursorAction();
  facts.takes = action == CursorAction::PickUp || player.takesFind();
  facts.use = player.useAction();
  facts.finishes = action == CursorAction::Execute || player.reachesCrawler();
  // The values of the weapons are the frames of their pictures on the floor.
  const auto& pictures = run.room().enemyAssets.weapons;
  if (const auto frame = static_cast<usize>(weapon); facts.armed && frame < pictures.size()) {
    facts.weapon = pictures[frame];
    facts.weaponBounds = run.room().enemyAssets.weaponHitMasks[weaponSlot(weapon)];
  }
  appendText(facts.rounds, run.room().hudArt.score, player.hud().rounds(), {.anchor = {0, 0}, .alignment = {1, 0.5F}}, white);
  return facts;
}

glm::vec2 TouchControls::center(Button button) const {
  switch (button) {
    case Button::Attack: return view_ - glm::vec2(44, 74);
    case Button::Secondary: return view_ - glm::vec2(102, 48);
    case Button::Finish: return view_ - glm::vec2(34, 132);
    case Button::Back: return {20, 20};
    case Button::Previous: return {24, view_.y * 0.5F};
    case Button::Next: return {view_.x - 24, view_.y * 0.5F};
  }
  return {0, 0};
}

bool TouchControls::hits(Button button, glm::vec2 place) const {
  const auto radius = button == Button::Attack ? stickRadius : button == Button::Back ? backRadius : buttonRadius;
  // The arrows of a menu stand at the edges, and a thumb that misses them towards the edge still means them.
  if (button == Button::Previous && place.x < center(button).x && std::abs(place.y - center(button).y) <= radius * slack) return true;
  if (button == Button::Next && place.x > center(button).x && std::abs(place.y - center(button).y) <= radius * slack) return true;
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

void TouchControls::follow(const TouchFacts& facts) {
  const bool dead = facts.stage == TouchStage::Dead;
  if (dead && !dead_) {
    deadSince_ = facts.step;
    finger(Role::Pointer).reset();
  }
  dead_ = dead;
  if (facts.stage == TouchStage::Fight) return;
  calmUntil_ = facts.step + calmSteps;
  // Outside of a fight the menus read only their own fingers, so a finger of the fight would never leave: one that answered
  // the phone on the attack button would hold the attack down in every room after the talk. A finger that still rests
  // there after a talk lands again for the fight.
  for (const auto role : {Role::Walk, Role::Look, Role::Attack, Role::Secondary}) finger(role).reset();
}

void TouchControls::deactivate() {
  active_ = false;
  fingers_ = {};
  aimUntil_ = fireUntil_ = pointerUntil_ = 0;
}

std::vector<TouchControls::Asked> TouchControls::touchMenu(u64 id, Phase phase, glm::vec2 place, const TouchFacts& facts) {
  const bool talks = facts.stage == TouchStage::Talk;
  if (phase == Phase::Down) {
    if (facts.arrows && (hits(Button::Previous, place) || hits(Button::Next, place))) {
      take(Role::Arrow, id, place, facts);
      return {};
    }
    // A talk goes on as the finger lands, like a click of the mouse. A menu waits for the finger to leave, and so does a
    // page that the finger may drag: a finger that lands on a mask to move the column must not put it on.
    if (take(Role::Pointer, id, place, facts) && talks && !facts.scrolls) return {{Press::Attack}};
    return {};
  }
  for (const auto role : {Role::Pointer, Role::Arrow}) {
    auto& held = finger(role);
    if (!held || held->id != id) continue;
    held->place = place;
    // The page moves from where the finger has left the slack, so it does not jump.
    if (role == Role::Pointer && facts.scrolls && !held->dragged && glm::distance(place, held->origin) > dragSlack) {
      held->dragged = true;
      held->dragStep = facts.step;
      held->grab = place;
    }
    if (phase == Phase::Move) return {};
    const auto finger = *held;
    held.reset();
    if (role != Role::Pointer || phase == Phase::Cancel) return {};
    // A finger that has dragged the page taps nothing, even back where it landed.
    if (finger.dragged) return {};
    if (talks && !facts.scrolls) {
      keptPointer_ = place - view_ * 0.5F;
      pointerUntil_ = facts.step + pointerSteps;
      return {};
    }
    if (glm::distance(finger.place, finger.origin) <= menuSlack) return {{Press::Tap, finger.origin - view_ * 0.5F}};
    return {};
  }
  return {};
}

std::vector<TouchControls::Asked> TouchControls::touch(u64 id, Phase phase, glm::vec2 place, const TouchFacts& facts) {
  active_ = true;
  std::vector<Asked> asked;
  const auto stage = facts.stage;
  const bool fights = stage == TouchStage::Fight;
  if (phase == Phase::Down) {
    // The system numbers a finger by the place of its record in memory, and the next finger often gets the same place. A
    // finger that lands has left the screen before, even if the game never heard it leave. Otherwise its old job would
    // live on under the same number and take the leaving of the new finger, which would then hold its job for good: the
    // pointer of a talk, so that no tap went on with any talk.
    for (auto& held : fingers_) {
      if (held && held->id == id) held.reset();
    }
    if (facts.back && hits(Button::Back, place)) {
      pauseShownUntil_ = facts.step + pauseShowSteps;
      return {{Press::Back}};
    }
    // A finger that lands after the death tries again as it leaves, like a tap in a menu.
    if (stage == TouchStage::Dead) {
      if (facts.step >= deadSince_ + restartSteps) take(Role::Pointer, id, place, facts);
      return {};
    }
    if (stage == TouchStage::Scene) return {{Press::Attack}};
  }
  if (stage == TouchStage::Dead) {
    auto& pointer = finger(Role::Pointer);
    if (!pointer || pointer->id != id) return {};
    if (glm::distance(place, pointer->origin) > menuSlack) pointer->dragged = true;
    if (phase == Phase::Move) return {};
    const bool taps = phase == Phase::Up && !pointer->dragged;
    pointer.reset();
    if (taps) return {{Press::Restart}};
    return {};
  }
  if (stage == TouchStage::Menu || stage == TouchStage::Pause || stage == TouchStage::Talk) return touchMenu(id, phase, place, facts);
  if (phase == Phase::Down) {
    if (stage == TouchStage::Puzzle) {
      if (take(Role::Pointer, id, place, facts)) asked.push_back({Press::Attack});
    } else if (fights && hits(Button::Attack, place)) {
      // A gun that waits for the finger to leave or to reach the rim only aims now. Something to use answers at once, as a
      // click would.
      if (take(Role::Attack, id, place, facts) && (facts.use || !aimsFirst(facts))) {
        finger(Role::Attack)->used = facts.use.has_value();
        asked.push_back({Press::Attack});
      }
    } else if (fights && hits(Button::Secondary, place)) {
      if (take(Role::Secondary, id, place, facts)) asked.push_back({Press::Secondary});
    } else if (fights && hits(Button::Finish, place)) {
      asked.push_back({Press::Finish});
    } else if (inWalkZone(place)) {
      take(Role::Walk, id, place, facts);
    } else {
      take(Role::Look, id, place, facts);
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
    if (phase == Phase::Move) {
      const bool atRim = role == Role::Attack && fights && facts.gun && facts.gunFire == GunFire::AtRim && !held->used;
      if (atRim && !held->firing && pull.push >= rimFire) {
        held->firing = true;
        asked.push_back({Press::Attack});
      } else if (held->firing && pull.push < rimHold) {
        held->firing = false;
      }
      return asked;
    }
    const auto finger = *held;
    held.reset();
    if (phase == Phase::Cancel) return asked;
    // A finger that went out and came back to the middle has changed its mind.
    const bool calledOff = finger.dragged && !pull.aim;
    const bool tap = facts.step - finger.downStep <= tapSteps && !finger.dragged && glm::distance(finger.place, finger.origin) < tapSlack;
    switch (role) {
      case Role::Attack:
        keepAim(pull, facts);
        // At the rim the gun has fired already, or the finger has only aimed. A finger that never left the middle is a
        // quick shot there too.
        if (fights && aimsFirst(facts) && !finger.used && (facts.gunFire == GunFire::AtRim ? !finger.dragged : !calledOff)) {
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
        // A tap picks an enemy.
        if (tap && fights) asked.push_back({Press::Tap, finger.place - view_ * 0.5F});
        break;
      case Role::Pointer:
      case Role::Arrow:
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
      case Press::Tap: loop.tap(at); break;
    }
  }
}

void TouchControls::apply(PlayerInput& input, const TouchFacts& facts) const {
  input.assist = true;
  const auto stage = facts.stage;
  // An arrow holds its direction like a key, so a page turns once and a volume runs on.
  if (const auto& arrow = finger(Role::Arrow); arrow && facts.arrows) input.movement = {arrow->origin.x < view_.x * 0.5F ? -1 : 1, 0};
  if (const auto& pointer = finger(Role::Pointer)) {
    // The letters of the puzzle follow a finger that drags them. In a talk it only points, like the mouse. A finger on the
    // column of masks does neither: the player would turn to it behind the menu, and the crosshair would follow it.
    if (stage == TouchStage::Puzzle || (stage == TouchStage::Talk && !facts.scrolls)) input.look = pointer->place - view_ * 0.5F;
    if (stage == TouchStage::Puzzle) input.attackHeld = true;
    if (facts.scrolls && pointer->dragged) input.drag = pointer->place - pointer->grab;
  } else if (stage == TouchStage::Talk && !facts.scrolls && facts.step < pointerUntil_) {
    input.look = keptPointer_;
  }
  if (stage != TouchStage::Fight) return;
  if (const auto walk = stick(Role::Walk); walk.aim) input.movement = *walk.aim;

  // The stick of the attack leads, then that of the throw, then the look, and last the aim that a finger has left behind.
  auto aim = stick(Role::Attack);
  if (!aim.aim) aim = stick(Role::Secondary);
  const auto look = stick(Role::Look);
  if (!aim.aim) aim = look;
  if (!aim.aim && facts.step < aimUntil_) aim = {keptAim_, keptPush_};
  if (aim.aim) input.look = *aim.aim * glm::mix(nearAim, farAim, aim.push);
  if (look.aim && look.push >= farLook) input.lookFurther = true;

  const auto& attack = finger(Role::Attack);
  if ((attack && (!aimsFirst(facts) || attack->firing)) || facts.step < fireUntil_) input.attackHeld = true;
  if (const auto& secondary = finger(Role::Secondary); secondary && rests(*secondary)) input.secondaryHeld = true;
}

void TouchControls::append(std::vector<SpriteDraw>& draws, const TouchFacts& facts) const {
  if (!active_) return;
  const auto stage = facts.stage;
  const bool menu = stage == TouchStage::Menu || stage == TouchStage::Pause || stage == TouchStage::Puzzle;
  if (facts.back) {
    // In a room the pause is a faint shape until a finger touches it. In the menus it is the way back and always clear.
    const bool faded = !menu && facts.step >= pauseShownUntil_;
    const auto alpha = [&](u32 color) { return faded ? (color & 0xffffffU) | (((color >> 24) * hiddenAlpha / 255) << 24) : color; };
    const auto first = draws.size();
    appendRing(draws, Tiny, center(Button::Back), white, dark);
    appendIcon(draws, menu ? Back : Pause, center(Button::Back), white);
    for (auto& draw : std::span(draws).subspan(first)) draw.color = alpha(draw.color);
  }
  if (stage == TouchStage::Menu && facts.arrows) {
    // The arrow that is held lights up. The right one is the left one mirrored.
    const auto& arrow = finger(Role::Arrow);
    for (const auto button : {Button::Previous, Button::Next}) {
      const bool next = button == Button::Next;
      const bool held = arrow && (arrow->origin.x >= view_.x * 0.5F) == next;
      appendRing(draws, Small, center(button), white, held ? lit : dark);
      const auto first = draws.size();
      appendIcon(draws, Back, center(button), white);
      if (next) {
        for (auto& draw : std::span(draws).subspan(first)) draw.scale.x = -1;
      }
    }
  }
  // Menus, talks and cut scenes take taps where they show something, and need nothing more on the screen.
  if (stage != TouchStage::Fight || facts.step < calmUntil_) return;

  // The stick begins under the finger that walks. Until then a pale ring shows where a left thumb may land.
  if (const auto& walk = finger(Role::Walk)) {
    appendRing(draws, Large, walk->origin, white, dark);
    appendKnob(draws, walk->origin, walk->place - walk->origin);
  } else {
    appendRing(draws, Large, {56, view_.y - 74}, faint, std::nullopt);
  }

  const auto& secondary = finger(Role::Secondary);
  const bool useful = facts.takes || facts.armed;
  const auto second = center(Button::Secondary);
  appendRing(draws, Small, second, useful ? white : faint, secondary ? lit : dark);
  appendIcon(draws, facts.takes || !facts.armed ? Take : Throw, second, useful ? white : faint);
  if (secondary && secondary->dragged) appendKnob(draws, second, secondary->place - secondary->origin);

  const auto& attack = finger(Role::Attack);
  const auto first = center(Button::Attack);
  const bool calledOff = attack && attack->dragged && !stick(Role::Attack).aim;
  const bool down = attack && !calledOff;
  // Where the button takes, puts, answers, speaks, opens or uses instead of a blow, it lights up in the fuchsia of the
  // interface, like the finish button for somebody on the floor. So does a gun that fires at the rim, while it fires.
  const bool fires = attack && attack->firing;
  appendRing(draws, Large, first, white, down ? (facts.use || fires ? fuchsia : lit) : facts.use ? lit : dark);
  if (facts.use) {
    appendIcon(draws, iconOf(*facts.use), first, white);
  } else if (facts.weapon) {
    // The weapon in its own colors, as it lies on the floor: a white shape of a knife or a pistol says nothing. Its visible
    // part stands in the middle of the ring and fills it about as much as a fist would its own. The shadow is its shape.
    const auto& bounds = facts.weaponBounds;
    const auto scale = weaponScale({bounds.right - bounds.left, bounds.bottom - bounds.top});
    const glm::vec2 middle{(bounds.left + bounds.right) * 0.5F, (bounds.top + bounds.bottom) * 0.5F};
    auto weapon = *facts.weapon;
    weapon.rotation = 0;
    weapon.scale = glm::vec2(scale);
    weapon.white = false;
    const auto place = glm::floor(first - middle * scale);
    for (const auto& [shift, color] : {std::pair(glm::vec2(1, 1), shadowOf(white)), std::pair(glm::vec2(0, 0), white)}) {
      weapon.position = place + shift;
      weapon.color = color;
      draws.push_back(weapon);
    }
  } else if (!facts.use) {
    appendIcon(draws, Fist, first, white);
  }
  if (attack && attack->dragged) appendKnob(draws, first, attack->place - attack->origin, fires ? fuchsia : lit);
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
