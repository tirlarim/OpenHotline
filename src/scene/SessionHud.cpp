#include "WalkSession.hpp"

#include "PlayerCombat.hpp"
#include "Texts.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>

namespace oh {

std::string_view WalkSession::hint() const {
  // Only the first chapter explains the controls.
  if (room_->id == RoomId::Other || inBuilding(room_->id) || state_.story || dead() || objectiveDone()) return {};
  const auto knockedOut = [](const EnemyState& enemy) { return enemy.active && enemy.knockedOut && !enemy.executing; };
  if (std::ranges::any_of(state_.enemies, knockedOut)) return texts().hud->hint_execute;
  if (!player_.inventory.unarmed()) {
    return room_->id == RoomId::StationDownstairs ? texts().hud->hint_throw : texts().hud->hint_aim;
  }
  const bool weapons = std::ranges::any_of(state_.weapons, [](const WeaponDrop& weapon) { return weapon.speed == 0; });
  return weapons ? texts().hud->hint_take : texts().hud->hint_aim;
}

CursorAction WalkSession::cursorAction() const {
  if (dead() || executing() || player_.shield) return CursorAction::None;
  const auto shape = collisionShape(room_->playerMask, player_.position);
  for (const auto& enemy : state_.enemies) {
    if (!enemy.active || !enemy.knockedOut) continue;
    const auto& mask = room_->enemyAssets.art(enemy.sprite()).mask;
    if (overlaps(shape, collisionShape(mask, enemy.position, enemy.direction))) return CursorAction::Execute;
  }
  // The biker leaves the weapons of others alone. In the source the crosshair offers them to him.
  if (room_->rider) return CursorAction::None;
  if (reachesLastGun()) return CursorAction::PickUp;
  if (hallHoldsPlayer()) return CursorAction::None;
  if (offersClub() && overlaps(shape, room_->golfBag->bounds)) return CursorAction::PickUp;
  const auto near = [&](const WeaponDrop& weapon) { return weapon.speed == 0 && glm::distance(player_.position, weapon.position) < 32; };
  return std::ranges::any_of(state_.weapons, near) ? CursorAction::PickUp : CursorAction::None;
}

void WalkSession::stepHud() {
  gloom_ = seesDarkness() ? std::min(1.0F, gloom_ + 0.05F) : 0.0F;
  stepOutcome();
  const auto hold = sceneHold();
  hud_.step({.score = score_.points(), .enemies = remainingEnemies() > 0, .dead = dead(), .done = objectiveDone() && !hold.hidesWay, .quiet = hold.quietHud, .story = hold.storyHud, .hint = hint(),
             .ammo = isGun(player_.inventory.weapon) && !player_.shield ? std::optional(std::pair(player_.inventory.ammo, capacity(player_, player_.inventory.weapon))) : std::nullopt,
             .knives = room_->rider ? std::optional(player_.inventory.knives) : std::nullopt,
             .armed = hold.showsArms && riderArmed() && !talking() && !missionDone()});
}

void WalkSession::appendPopupDraws(std::vector<SpriteDraw>& draws) const {
  hud_.appendPopups(draws, room_->hudArt, viewAmount_);
}

void WalkSession::startNoise(i32 steps) {
  if (!noisy()) state_.sounds.push_back(Sound::Noise);
  state_.noise = std::max(state_.noise, steps);
}

// objEffectorHouse with its variable brus. It paints the black bars again, but not the words.
void WalkSession::appendNoise(std::vector<SpriteDraw>& draws, glm::vec2 viewSize) const {
  if (!noisy()) return;
  appendTiles(draws, room_->noise[static_cast<usize>(state_.effects.ticks / 2) % room_->noise.size()], viewSize);
  if (state_.van || (state_.coma && !conversation_)) Conversation::appendBars(draws, viewSize, Conversation::closedBars);
  else if (conversation_) Conversation::appendBars(draws, viewSize, conversation_->bars());
}

void WalkSession::appendTiles(std::vector<SpriteDraw>& draws, const SpriteDraw& picture, glm::vec2 viewSize) {
  const glm::vec2 size{picture.source.width, picture.source.height};
  for (f32 y = 0; y < viewSize.y; y += size.y) {
    for (f32 x = 0; x < viewSize.x; x += size.x) {
      auto& tile = draws.emplace_back(picture);
      // Only the part inside of the view.
      const auto part = glm::min(size, glm::ceil(viewSize) - glm::vec2(x, y));
      tile.source = {0, 0, static_cast<i32>(part.x), static_cast<i32>(part.y)};
      tile.position = {x, y};
    }
  }
}

void WalkSession::appendBannerDraws(std::vector<SpriteDraw>& draws, glm::vec2 viewSize) const {
  hud_.appendBanner(draws, room_->hudArt, viewSize);
}

void WalkSession::appendHudDraws(std::vector<SpriteDraw>& draws, glm::vec2 viewSize, std::optional<glm::vec2> cursor) const {
  if (dizzyView()) appendDizzyDraws(draws, viewSize);
  hud_.appendOverlay(draws, room_->hudArt, viewSize, *settings_);
  if (!gloom()) appendBannerDraws(draws, viewSize);
  if (menu_) menu_->append(draws, room_->hudArt, viewSize);
  // The bars stay between the words of the two men.
  if (ritualHoldsPlayer()) Conversation::appendBars(draws, viewSize, Conversation::closedBars);
  if (conversation_) conversation_->append(draws, room_->hudArt, viewSize, *settings_, panelColor());
  if (interrogation_) {
    // The mouse chooses a question, so the crosshair is where the mouse is.
    interrogation_->append(draws, room_->hudArt, viewSize, *settings_);
    if (cursor) hud_.appendCursor(draws, room_->hudArt, viewSize * 0.5F + *cursor, CursorAction::None, false);
    return;
  }
  if (cursor && showsCrosshair()) {
    const auto target = lockedPlace(player_, state_);
    const auto place = target ? *target :
                       dead() && view_.crosshair ? *view_.crosshair : player_.position + cursorOffset(view_, *cursor);
    hud_.appendCursor(draws, room_->hudArt, view_.camera.toView(place, viewSize), cursorAction(), target.has_value());
  }
  appendNoise(draws, viewSize);
}

}
