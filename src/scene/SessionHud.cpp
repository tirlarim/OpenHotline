#include "WalkSession.hpp"

#include <glm/geometric.hpp>

#include <algorithm>

namespace openhotline {

bool WalkSession::stageClear() const {
  if (state_.train) return state_.train->cleared;
  if (state_.alley) return alleyCleared();
  // The lower floor is clear only after the briefcase is taken, which shows its own banner.
  return room_->id != RoomId::StationEntrance || remainingEnemies() == 0;
}

bool WalkSession::objectiveDone() const {
  if (room_->dumpster) return alleyCleared();
  return state_.train ? state_.train->cleared : inventory_.briefcase;
}

std::string_view WalkSession::hint() const {
  if (room_->id == RoomId::Other || dead() || objectiveDone()) return {};
  const auto knockedOut = [](const EnemyState& enemy) { return enemy.active && enemy.knockedOut && !enemy.executing; };
  if (std::ranges::any_of(state_.enemies, knockedOut)) return "[SPACE] FOR GROUND KILLS";
  if (!inventory_.unarmed()) {
    return room_->id == RoomId::StationDownstairs ? "[RIGHT MOUSE] TO THROW WEAPON" : "[SHIFT] TO AIM";
  }
  const bool weapons = std::ranges::any_of(state_.weapons, [](const WeaponDrop& weapon) { return weapon.speed == 0; });
  return weapons ? "[RIGHT MOUSE] TO TAKE WEAPON" : "[SHIFT] TO AIM";
}

CursorAction WalkSession::cursorAction() const {
  if (dead() || executing()) return CursorAction::None;
  const auto shape = collisionShape(room_->playerMask, position_);
  for (const auto& enemy : state_.enemies) {
    if (!enemy.active || !enemy.knockedOut) continue;
    const auto& mask = room_->enemyAssets.art(enemy.sprite()).mask;
    if (overlaps(shape, collisionShape(mask, enemy.position, enemy.direction))) return CursorAction::Execute;
  }
  const auto near = [&](const WeaponDrop& weapon) { return weapon.speed == 0 && glm::distance(position_, weapon.position) < 32; };
  return std::ranges::any_of(state_.weapons, near) ? CursorAction::PickUp : CursorAction::None;
}

void WalkSession::stepHud() {
  const bool clear = stageClear();
  if (clear && !wasClear_) {
    if (room_->dumpster) hud_.showChapterClear();
    else hud_.showStageClear();
  }
  wasClear_ = clear;
  hud_.step({.score = score_.points(), .enemies = remainingEnemies() > 0, .dead = dead(), .done = objectiveDone(), .hint = hint()});
}

void WalkSession::appendPopupDraws(std::vector<SpriteDraw>& draws) const {
  hud_.appendPopups(draws, room_->hudArt, viewAmount_);
}

void WalkSession::appendHudDraws(std::vector<SpriteDraw>& draws, glm::vec2 viewSize, std::optional<glm::vec2> cursor) const {
  hud_.appendOverlay(draws, room_->hudArt, viewSize);
  if (cursor) hud_.appendCursor(draws, room_->hudArt, viewSize * 0.5F + *cursor, cursorAction());
}

}
