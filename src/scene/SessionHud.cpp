#include "RoomSession.hpp"
#include "Film.hpp"
#include "PlayerCombat.hpp"
#include "Texts.hpp"
#include <glm/geometric.hpp>
#include <algorithm>

namespace oh {

std::string_view RoomSession::hint() const {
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

CursorAction RoomSession::cursorAction() const {
  if (dead() || executing() || player_.shield) return CursorAction::None;
  const auto shape = collisionShape(room_->playerMask, player_.position);
  for (const auto& enemy : state_.enemies) {
    if (!enemy.active || !enemy.knockedOut) continue;
    const auto& mask = room_->enemyAssets.art(enemy.sprite()).mask;
    if (overlaps(shape, collisionShape(mask, enemy.position, enemy.direction))) return CursorAction::Execute;
  }
  // The biker leaves the weapons of others alone. In the source the crosshair offers them to him.
  if (room_->rider) return CursorAction::None;
  if (const auto action = sceneHold().picture.cursor) return *action;
  const auto near = [&](const WeaponDrop& weapon) { return weapon.speed == 0 && glm::distance(player_.position, weapon.position) < 32; };
  return std::ranges::any_of(state_.weapons, near) ? CursorAction::PickUp : CursorAction::None;
}

std::optional<UseAction> RoomSession::useAction() const {
  if (dead() || executing() || player_.shield) return std::nullopt;
  return sceneHold().picture.use;
}

bool RoomSession::heldByScene() const {
  return sceneHold().player.control != PlayerControl::Full;
}

bool RoomSession::calm() const {
  return (peaceful(room_->id) && !riderArmed()) || sceneHold().player.noCombat;
}

bool RoomSession::takesFind() const {
  if (dead() || executing() || player_.shield) return false;
  if (state_.briefcase && !player_.inventory.briefcase &&
      overlaps(collisionShape(room_->briefcaseArt->mask, state_.briefcase->position, state_.briefcase->angle), collisionShape(room_->playerMask, player_.position))) {
    return true;
  }
  return reachesHiddenLetter(player_, *room_, state_) || reachedHiddenMask(player_, *room_, state_);
}

bool RoomSession::reachesCrawler() const {
  // The same test as snapNeckOfCrawler. The biker kills nobody who crawls.
  if (dead() || executing() || player_.shield || room_->rider) return false;
  return std::ranges::any_of(state_.enemies, [&](const EnemyState& enemy) {
    return enemy.active && !enemy.executing && enemy.corpse == EnemySprite::Crawl && glm::distance(player_.position, enemy.position) < 12;
  });
}

void RoomSession::stepHud() {
  gloom_ = seesDarkness() ? std::min(1.0F, gloom_ + 0.05F) : 0.0F;
  stepOutcome();
  const auto hold = sceneHold();
  hud_.step({.score = score_.points(), .enemies = remainingEnemies() > 0, .dead = dead(), .done = objectiveDone() && !hold.picture.hidesWay, .quiet = hold.picture.quietHud, .story = hold.picture.storyHud, .hint = hint(),
             .ammo = isGun(player_.inventory.weapon) && !player_.shield ? std::optional(std::pair(player_.inventory.ammo, capacity(player_, player_.inventory.weapon))) : std::nullopt,
             .knives = room_->rider ? std::optional(player_.inventory.knives) : std::nullopt,
             .armed = hold.picture.showsArms && riderArmed() && !talking() && !missionDone(), .touch = touch_, .pad = pad_});
}

void RoomSession::appendPopupDraws(std::vector<SpriteDraw>& draws) const {
  hud_.appendPopups(draws, room_->hudArt, viewAmount_);
}

// objEffectorHouse with its variable brus. It paints the black bars again, but not the words.
void RoomSession::appendNoise(std::vector<SpriteDraw>& draws, glm::vec2 viewSize) const {
  if (!noisy()) return;
  appendTiles(draws, room_->hudArt.noise[static_cast<usize>(state_.effects.ticks / 2) % room_->hudArt.noise.size()], viewSize);
  if (sceneHold().picture.keepsBars) Conversation::appendBars(draws, viewSize, Conversation::closedBars);
  else if (talk_.conversation) Conversation::appendBars(draws, viewSize, talk_.conversation->bars());
}

void RoomSession::appendBannerDraws(std::vector<SpriteDraw>& draws, glm::vec2 viewSize) const {
  hud_.appendBanner(draws, room_->hudArt, viewSize);
}

void RoomSession::appendHudDraws(std::vector<SpriteDraw>& draws, glm::vec2 viewSize, std::optional<glm::vec2> cursor) const {
  for (const auto& scene : state_.scenes) scene->drawOver(draws, sceneFacts(), viewSize);
  hud_.appendOverlay(draws, room_->hudArt, viewSize, *settings_);
  if (!gloom()) appendBannerDraws(draws, viewSize);
  if (menu_) menu_->append(draws, room_->hudArt, viewSize, viewAmount_);
  // The bars stay between the words of the two men.
  if (sceneHold().picture.showsBars) Conversation::appendBars(draws, viewSize, Conversation::closedBars);
  if (talk_.conversation) talk_.conversation->append(draws, room_->hudArt, viewSize, *settings_, panelColor(), pad_);
  if (talk_.interrogation) {
    // The mouse chooses a question, so the crosshair is where the mouse is.
    talk_.interrogation->append(draws, room_->hudArt, viewSize, *settings_);
    if (cursor) hud_.appendCursor(draws, room_->hudArt, viewSize * 0.5F + *cursor, CursorAction::None, false);
    return;
  }
  if (cursor && showsCrosshair()) {
    const auto target = lockedPlace(player_, state_);
    const auto place = target ? *target :
                       dead() && view_.crosshair ? *view_.crosshair : player_.position + cursorOffset(view_, *cursor);
    // scrLockInEffectStep only shows the hold in a fight: not after death, and not while objEffectorHouse counts.
    const bool holds = target && !dead() && !sceneHold().picture.lit;
    hud_.appendCursor(draws, room_->hudArt, view_.camera.toView(place, viewSize), cursorAction(), holds);
  } else if (!cursor && view_.assist && showsCrosshair() && !dead()) {
    // Without a pointer the crosshair lies on whoever the next attack goes to. The buttons of the screen say what else he can do.
    if (const auto place = targetPlace(state_, *view_.assist)) {
      hud_.appendCursor(draws, room_->hudArt, view_.camera.toView(*place, viewSize), CursorAction::None, false);
    }
  }
  appendNoise(draws, viewSize);
}

}
