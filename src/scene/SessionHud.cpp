#include "WalkSession.hpp"

#include "Palette.hpp"
#include "Texts.hpp"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>

namespace oh {

bool WalkSession::stageClear() const {
  // A dead player has not won, even if his last throw still kills somebody. scrCheckMissionComplete waits for objPlayer.
  if (state_.story || dead()) return false;
  if (state_.train) return state_.train->cleared;
  if (state_.alley) return alleyCleared();
  // The end of the last fight has a banner of its own.
  if (state_.hall || state_.balcony) return false;
  // On the lower floor of a building this tells the player that the stairs are open. They can be out of sight.
  if (state_.prison && !state_.prison->filesTaken) return false;
  if (inBuilding(room_->id)) {
    return remainingEnemies() == 0 && std::ranges::none_of(state_.bullets, &Bullet::hostile);
  }
  // The lower floor is clear only after the briefcase is taken, which shows its own banner.
  if (room_->id != RoomId::StationEntrance) return true;
  return remainingEnemies() == 0 && !std::ranges::contains(state_.enemies, std::optional(EnemySprite::Crawl), &EnemyState::corpse);
}

bool WalkSession::objectiveDone() const {
  if (state_.story) return false;
  if (room_->dumpster) return alleyCleared();
  if (room_->producer) return carriesGirl();
  if (inBuilding(room_->id)) return missionDone();
  return state_.train ? state_.train->cleared : inventory_.briefcase;
}

std::string_view WalkSession::hint() const {
  // Only the first chapter explains the controls.
  if (room_->id == RoomId::Other || inBuilding(room_->id) || state_.story || dead() || objectiveDone()) return {};
  const auto knockedOut = [](const EnemyState& enemy) { return enemy.active && enemy.knockedOut && !enemy.executing; };
  if (std::ranges::any_of(state_.enemies, knockedOut)) return texts().hud->hint_execute;
  if (!inventory_.unarmed()) {
    return room_->id == RoomId::StationDownstairs ? texts().hud->hint_throw : texts().hud->hint_aim;
  }
  const bool weapons = std::ranges::any_of(state_.weapons, [](const WeaponDrop& weapon) { return weapon.speed == 0; });
  return weapons ? texts().hud->hint_take : texts().hud->hint_aim;
}

CursorAction WalkSession::cursorAction() const {
  if (dead() || executing() || shield_) return CursorAction::None;
  const auto shape = collisionShape(room_->playerMask, position_);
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
  const auto near = [&](const WeaponDrop& weapon) { return weapon.speed == 0 && glm::distance(position_, weapon.position) < 32; };
  return std::ranges::any_of(state_.weapons, near) ? CursorAction::PickUp : CursorAction::None;
}

void WalkSession::wearMask(i32 mask) {
  mask_ = mask;
  masked_ = true;
  maskSlip_.reset();
  wounds_ = 0;
  state_.lethalDoors = mask == donJuanMask;
  state_.tameDogs = mask == tedMask;
  state_.deadlyThrows = mask == jakeMask;
  state_.quietShots = mask == peterMask;
  state_.sureShots = mask == rickMask;
  state_.hardToSpot = mask == louieMask;
  state_.effects.gore = mask == jonesMask;
  if (mask != aubreyMask && mask != charlieMask) return;
  // Aubrey finds only guns, and Charlie only what does not fire. A room that the player has seen before keeps them.
  static constexpr std::array guns{WeaponKind::Rifle, WeaponKind::Shotgun, WeaponKind::DoubleBarrel};
  static constexpr std::array blunt{WeaponKind::Club, WeaponKind::Pipe, WeaponKind::Bat, WeaponKind::Knife};
  const auto choices = mask == aubreyMask ? std::span<const WeaponKind>(guns) : std::span<const WeaponKind>(blunt);
  for (auto& weapon : state_.weapons) {
    if (!weapon.untouched || std::ranges::contains(choices, weapon.kind)) continue;
    weapon.kind = choices[std::uniform_int_distribution<usize>(0, choices.size() - 1)(state_.random)];
    weapon.ammo = magazine(weapon.kind);
  }
}

// objEffectorHouse, which takes over during talks and in the last fights, does not know this mask.
bool WalkSession::seesDarkness() const {
  return masked_ && mask_ == oscarMask && !state_.story && !state_.producer && !state_.van && !state_.telephone.call && !heldByOwner() &&
         !stationHoldsPlayer() && !state_.hall && !state_.balcony && !ritualHoldsPlayer();
}

std::optional<SceneVignette> WalkSession::gloom() const {
  if (!seesDarkness() || gloom_ == 0) return std::nullopt;
  // Only the red light in the middle of the view is left, and it comes and goes.
  const auto wave = 0.6F + 0.4F * gm::cosine(static_cast<f32>(state_.effects.ticks) * 4);
  const auto edge = gm::pack(gm::white * gloom_);
  return SceneVignette{.view = viewVignette.view, .radius = viewVignette.radius, .radiusVariation = viewVignette.radiusVariation,
                       .edgeColor = edge, .maxEdgeColor = edge, .centerColor = gm::pack(glm::mix(gm::white, gm::aqua, wave) * gloom_)};
}

void WalkSession::takeStartWeapon() {
  if ((mask_ != dennisMask && mask_ != carlMask && mask_ != richterMask) || !inventory_.unarmed()) return;
  // A night stick gets past the metal detectors of the police.
  inventory_.weapon = mask_ == carlMask ? WeaponKind::Drill : mask_ == richterMask ? WeaponKind::SilencedUzi :
                      room_->id == RoomId::PoliceEntrance ? WeaponKind::NightStick : WeaponKind::Knife;
  inventory_.ammo = magazine(inventory_.weapon);
}

const std::vector<SpriteDraw>& WalkSession::maskCovers() const {
  const auto& covers = room_->maskSlipCovers[static_cast<usize>(mask_)];
  return covers.empty() ? room_->maskSlipCovers[richardMask] : covers;
}

void WalkSession::chooseMask(UnlockedMasks unlocked, i32 selected) {
  menu_.emplace(unlocked, selected);
  // Nothing from before the menu stays on the screen, such as the title of the chapter.
  hud_ = Hud(score_.points());
  masked_ = false;
}

void WalkSession::stepMask(const WalkInput& input) {
  if (maskSlip_) {
    *maskSlip_ += 0.15F;
    if (*maskSlip_ >= static_cast<f32>(room_->maskSlip.size())) wearMask(mask_);
  }
  if (!menu_) return;
  if (const auto mask = menu_->step(input.movement.y, input.attackPressed || input.executePressed)) {
    mask_ = *mask;
    maskSlip_ = 0.0F;
  }
  if (menu_->finished()) menu_.reset();
}

void WalkSession::completeMission() {
  finishMission();
  state_.sounds.push_back(Sound::MissionClear);
  hud_.showChapterClear();
}

void WalkSession::stepHud() {
  gloom_ = seesDarkness() ? std::min(1.0F, gloom_ + 0.05F) : 0.0F;
  const bool clear = stageClear();
  // Nobody counts any more when the mission is done, also when the van comes after that.
  if (clear && !wasClear_ && !state_.missionDone && !state_.van) {
    if (onUpperFloor(room_->id) || onOnlyFloor(room_->id) || state_.prison) completeMission();
    else if (room_->dumpster) hud_.showChapterClear();
    // The way into the office opens without a word.
    else if (!state_.owner) hud_.showStageClear();
  }
  wasClear_ = clear;
  // Nobody sends the player to the car while the men at the pentagram speak. The sign rises again after that.
  hud_.step({.score = score_.points(), .enemies = remainingEnemies() > 0, .dead = dead(), .done = objectiveDone() && !ritualHoldsPlayer(), .quiet = state_.murder.has_value(), .story = state_.story.has_value() || state_.producer.has_value() || state_.van.has_value() || heldByOwner() || state_.hall.has_value() || state_.balcony.has_value() || room_->id == RoomId::PhoneRaidOffice, .hint = hint(),
             .ammo = isGun(inventory_.weapon) && !shield_ ? std::optional(std::pair(inventory_.ammo, capacity(inventory_.weapon))) : std::nullopt,
             .knives = room_->rider ? std::optional(inventory_.knives) : std::nullopt,
             .armed = room_->id == RoomId::PhoneRaidOffice && riderArmed() && !talking() && !missionDone()});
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
  if (cursor && showsCrosshair() && !(state_.balcony && state_.balcony->holdsPlayer())) {
    const auto target = lockedPlace();
    const auto place = target ? *target :
                       dead() && crosshair_ ? *crosshair_ : position_ + cursorOffset(*cursor);
    hud_.appendCursor(draws, room_->hudArt, viewPosition(place, viewSize), cursorAction(), target.has_value());
  }
  appendNoise(draws, viewSize);
}

}
