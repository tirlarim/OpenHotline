#include "WalkRun.hpp"

#include <glm/common.hpp>

#include <algorithm>
#include <utility>

namespace oh {
namespace {

// Without a shop the next chapter follows the results at once.
bool visitsShop(RoomId room) {
  return chapterInfo(chapterOf(room)).shop != RoomId::Other;
}

}

WalkRun::WalkRun(std::filesystem::path path, GameProgress progress, std::optional<u32> seed)
    : luck_(seed ? std::optional<std::mt19937>(*seed) : std::nullopt), missionPath_(std::move(path)), path_(missionPath_), room_(loadWalkRoom(path_)),
      player_(room_, room_.spawn, std::nullopt, room_.spawnInventory, 0, {}, nextSeed()), retry_(player_), progress_(progress) {
  applyProgress(player_);
  retry_ = player_;
  showTitle();
}

u32 WalkRun::nextSeed() {
  return luck_ ? static_cast<u32>((*luck_)()) : WalkRoomState::fixedSeed;
}

void WalkRun::applyProgress(WalkSession& session) const {
  session.tellPassword(progress_.puzzleSolved);
  // The biker has a helmet. His visits do not touch the mask of the profile.
  if (withBiker(room_.id)) {
    if (room_.hiddenMask && progress_.masks.test(static_cast<usize>(room_.hiddenMask->mask))) session.removeHiddenMask();
    return;
  }
  // The tutorial has no choice of masks, and nobody wears one in his own dream.
  session.wearMask(room_.id == RoomId::Tutorial ? richardMask : progress_.mask);
  if (peaceful(room_.id) && room_.id != RoomId::Sewer) session.removeMask();
  if (fallen_) session.layDown(*fallen_);
  if (room_.token && progress_.letters.test(room_.token->letter)) session.removeLetter();
  if (room_.hiddenMask && progress_.masks.test(static_cast<usize>(room_.hiddenMask->mask))) session.removeHiddenMask();
}

void WalkRun::startWithMaskMenu() {
  maskMenu_ = true;
  beginMission();
}

void WalkRun::beginMission() {
  // This day begins in the hall. The source has its date as well but never shows it.
  if (atHome(room_.id) || room_.id == RoomId::HospitalFloor || room_.id == RoomId::FourteenthHomeHall) player_.showDate();
  // Nobody wears a mask in the hospital, and the biker has none.
  if (!maskMenu_ || withBiker(room_.id) || room_.id != chapterInfo(chapterOf(room_.id)).mission || peaceful(room_.id)) {
    showTitle();
    return;
  }
  player_.chooseMask(progress_.masks, progress_.mask);
}

void WalkRun::showTitle() {
  // The text appears over the first steps of the chapter and not again on a retry.
  const auto chapter = chapterOf(room_.id);
  if (room_.id == chapterInfo(chapter).mission) player_.showTitle(chapterText(chapter).street);
}

bool WalkRun::step(const WalkInput& input) {
  if (!results_) previous_ = player_;
  previousFade_ = fade_;
  previousResultsLeaving_ = resultsLeaving_;
  // A retry and a new floor replace the player, but he remembers what he has heard.
  player_.rememberTalks(heardTalks_, settings_.skipBossTalk);
  const bool reload = advance(input);
  if (reload) cutView();
  return reload;
}

WalkSession WalkRun::view(f32 amount, std::optional<glm::vec2> look) const {
  auto session = player_.between(previous_ ? *previous_ : player_, amount);
  if (look && !leaving_) session.aimAt(*look);
  session.showKeys(settings_);
  return session;
}

f32 WalkRun::fade(f32 amount) const {
  return glm::mix(static_cast<f32>(previousFade_), static_cast<f32>(fade_), amount) / fadeLimit;
}

f32 WalkRun::roomFade(f32 amount) const {
  return leaving_ || player_.car().phase == CarPhase::Departing || player_.storyOver() || player_.caught() || player_.storyEnds() ? -fade(amount) : fade(amount);
}

f32 WalkRun::resultsFade(f32 amount) const {
  // The sign changes at the cut between two pages.
  const auto value = fade(resultsLeaving_ == previousResultsLeaving_ ? amount : 1);
  return resultsLeaving_ ? -value : value;
}

GmxScene WalkRun::scene(f32 amount, f32 visibleWidth) const {
  if (credits_) return credits_->scene(amount, visibleWidth);
  if (partTitle_) return partTitle_->scene(amount, visibleWidth);
  if (chapterTitle_) return chapterTitle_->scene(amount, visibleWidth);
  if (drive_) return drive_->scene(amount, visibleWidth);
  if (walkHome_) return walkHome_->scene(amount, visibleWidth);
  if (rewind_) return rewind_->scene(amount, visibleWidth);
  if (lastRide_) return lastRide_->scene(amount, visibleWidth);
  return results_->scene(resultsFade(amount), amount, visibleWidth, settings_);
}

std::span<const Sound> WalkRun::sounds() const {
  static constexpr Sound typewriter[]{Sound::Typewriter};
  if (partTitle_) return partTitle_->typed() ? std::span(typewriter) : std::span<const Sound>{};
  static constexpr Sound splash[]{Sound::Splash};
  if (results_) return results_->splashes() ? std::span(splash) : std::span<const Sound>{};
  static constexpr Sound tape[]{Sound::Rewind};
  if (rewind_) return rewind_->starts() ? std::span(tape) : std::span<const Sound>{};
  if (chapterTitle_ || drive_ || walkHome_ || credits_ || lastRide_) return {};
  return player_.state().sounds;
}

std::optional<Music> WalkRun::music() const {
  if (partTitle_) return std::nullopt;
  if (credits_) return Music::ElectricDreams;
  if (chapterTitle_) return chapterInfo(chapterTitle_->chapter()).music;
  if (drive_) return Music::Daisuke;
  if (walkHome_) return Music::TurfIntro;
  if (rewind_) return rewind_->stopped() ? std::optional(Music::ItsSafeNow) : std::nullopt;
  if (lastRide_) return Music::ANewMorning;
  if (results_ && results_->onlyMasks()) return std::nullopt;
  if (results_) return results_->page() == ResultsPage::Complete && visitsShop(room_.id) ? Music::Daisuke : Music::Miami2;
  switch (room_.id) {
    case RoomId::StationEntrance:
    case RoomId::StationDownstairs: return chapterInfo(Chapter::Metro).music;
    case RoomId::Alley: return player_.state().alley && !player_.alleyCleared() ? Music::Release : Music::Static;
    case RoomId::Tutorial: return Music::Static;
    case RoomId::Dream:
    case RoomId::SecondDream:
    case RoomId::ThirdDream: return Music::SilverLights;
    case RoomId::Apartment:
    case RoomId::ApartmentHall:
    case RoomId::SecondHome:
    case RoomId::SecondHomeHall:
    case RoomId::ThirdHome:
    case RoomId::ThirdHomeHall:
    case RoomId::FourthHome:
    case RoomId::FourthHomeHall:
    case RoomId::FifthHome:
    case RoomId::FifthHomeHall:
    case RoomId::SixthHome:
    case RoomId::SixthHomeHall:
    case RoomId::SeventhHome:
    case RoomId::SeventhHomeHall:
    case RoomId::EighthHome:
    case RoomId::EighthHomeHall:
    case RoomId::NinthHome:
    case RoomId::NinthHomeHall:
    case RoomId::TenthHome:
    case RoomId::TenthHomeHall:
    case RoomId::EleventhHome:
    case RoomId::EleventhHomeHall:
    case RoomId::TwelfthHome:
    case RoomId::TwelfthHomeHall:
    case RoomId::FifteenthHome:
    case RoomId::FifteenthHomeHall: return Music::DeepCover;
    case RoomId::HomecomingHall:
    case RoomId::Homecoming:
    // The same track leads from the hospital to this morning.
    case RoomId::FourteenthHome:
    case RoomId::FourteenthHomeHall: return Music::TurfIntro;
    case RoomId::Coma: return Music::SilverLights;
    case RoomId::HospitalTalk:
    case RoomId::HospitalFloor:
    case RoomId::HospitalEntrance: return chapterInfo(Chapter::Trauma).music;
    case RoomId::Store:
    case RoomId::PizzaShop:
    case RoomId::VideoStore:
    case RoomId::Bar:
    case RoomId::SecondStore:
    case RoomId::SecondPizzaShop:
    case RoomId::SecondVideoStore:
    case RoomId::SecondBar:
    case RoomId::ThirdStore:
    case RoomId::ThirdPizzaShop:
    case RoomId::ThirdVideoStore:
    case RoomId::ThirdBar: return Music::Daisuke;
    case RoomId::CondoFloor1:
    case RoomId::CondoFloor2:
    case RoomId::CondoFloor3:
    case RoomId::CondoFloor4: return chapterInfo(Chapter::Neighbors).music;
    case RoomId::PhoneCompanyEntrance: return Music::Static;
    case RoomId::PhoneCompanyOffice: {
      const auto& biker = player_.state().biker;
      return biker && biker->phase != BikerPhase::Computer && biker->phase != BikerPhase::Dead ? Music::Release : Music::Static;
    }
    case RoomId::Sewer: return Music::Static;
    case RoomId::BuildingEntrance:
    case RoomId::BuildingFloor:
    case RoomId::ClinicEntrance:
    case RoomId::ClinicFloor:
    case RoomId::VillaFloor:
    case RoomId::BombHouseEntrance:
    case RoomId::BombHouseFloor:
    case RoomId::HouseEntrance:
    case RoomId::HouseFloor:
    case RoomId::HotelEntrance:
    case RoomId::HotelSuite:
    case RoomId::ClubEntrance:
    case RoomId::ClubBasement:
    case RoomId::ClubUpstairs:
    case RoomId::SaunaEntrance:
    case RoomId::SaunaLeft:
    case RoomId::SaunaRight:
    case RoomId::SaunaUpstairs:
    case RoomId::OfficeFloor2:
    case RoomId::OfficeFloor3:
    case RoomId::PoliceEntrance:
    case RoomId::PoliceFloor2:
    case RoomId::PoliceFloor3:
    case RoomId::MafiaClubEntrance:
    case RoomId::MafiaClubFloor2:
    case RoomId::MafiaClubFloor3:
    case RoomId::MansionEntrance: return player_.missionDone() ? Music::Static : chapterInfo(chapterOf(room_.id)).music;
    case RoomId::MansionHall: return player_.state().hall->shotHimself ? Music::Static : chapterInfo(Chapter::Showdown).music;
    case RoomId::MansionBalcony: {
      const auto& balcony = *player_.state().balcony;
      return balcony.phase > BalconyPhase::Railing || (balcony.phase == BalconyPhase::Railing && balcony.wait == 0) ? Music::ElectricDreams : Music::Static;
    }
    case RoomId::BikerBar:
    case RoomId::BikerHome:
    case RoomId::BikerHomeHall:
    case RoomId::SecondBikerHome:
    case RoomId::SecondBikerHomeHall:
    case RoomId::ThirdBikerHome:
    case RoomId::ThirdBikerHomeHall: return Music::ItsSafeNow;
    case RoomId::NoodleShop:
    case RoomId::ArcadeEntrance:
    case RoomId::ArcadeFloor:
    case RoomId::PhoneRaidEntrance:
    case RoomId::JanitorsHouse:
    case RoomId::Hideout:
    case RoomId::BowlingAlley:
    case RoomId::GameExpo: return player_.missionDone() ? Music::Static : chapterInfo(chapterOf(room_.id)).music;
    case RoomId::PhoneRaidOffice: return player_.missionDone() ? Music::Static : player_.intruderCame() ? Music::Release : chapterInfo(Chapter::PrankCall).music;
    case RoomId::DenEntrance:
    case RoomId::DenFloor: return player_.missionDone() ? Music::Release : chapterInfo(Chapter::Crackdown).music;
    case RoomId::OfficeEntrance: {
      const auto& van = player_.state().van;
      if (van) return van->fights() ? Music::Release : Music::Static;
      return player_.missionDone() ? Music::Static : chapterInfo(Chapter::Deadline).music;
    }
    case RoomId::VillaEntrance: {
      if (!player_.missionDone()) return chapterInfo(Chapter::Decadence).music;
      const auto& producer = player_.state().producer;
      return producer && producer->phase != ProducerPhase::Arrival ? Music::Release : Music::Static;
    }
    case RoomId::Score:
    case RoomId::Startup:
    case RoomId::ScoreDetails:
    case RoomId::MaskUnlock:
    case RoomId::WeaponUnlock:
    case RoomId::Other: return std::nullopt;
  }
  return std::nullopt;
}

f32 WalkRun::musicVolume() const {
  if (credits_) return credits_->volume();
  if (lastRide_) return lastRide_->volume();
  if (partTitle_ || chapterTitle_ || walkHome_ || rewind_) return 1;
  if (drive_) return drive_->volume();
  // The same track goes on from the results to the shop and on the way home.
  const bool complete = results_ && results_->page() == ResultsPage::Complete;
  const bool visits = visitsShop(room_.id);
  if (results_ ? complete && visits : inShop(room_.id)) return 1;
  const auto volume = results_ ? 1.0F : player_.musicVolume();
  const bool changes = results_ ? resultsLeaving_ && (complete || (visits && results_->followingPage() == ResultsPage::Complete))
                                : player_.car().phase == CarPhase::Departing || (player_.storyOver() && !inHospital(room_.id));
  return changes ? (1 - fade()) * volume : volume;
}

f32 WalkRun::sirenVolume() const {
  if (showsScene() || !inDen(room_.id)) return 0;
  const auto sounds = [](const WalkRoomState& state) { return state.raid && state.raid->siren; };
  if (!sounds(player_.state()) && std::ranges::none_of(savedRooms_, [&](const auto& saved) { return sounds(saved.second); })) return 0;
  return player_.car().phase == CarPhase::Departing ? 1 - fade() : 1;
}

void WalkRun::cutView() {
  previous_.reset();
  previousFade_ = fade_;
  previousResultsLeaving_ = resultsLeaving_;
}

bool WalkRun::advance(const WalkInput& input) {
  if (results_) return stepResults(input);
  if (credits_) {
    credits_->step(input.attackPressed || input.executePressed);
    // The story goes on with the biker.
    return credits_->finished() && openNextChapter();
  }
  if (player_.storyEnds() && !showsScene()) {
    // The music goes on, so this takes longer than any other way out.
    player_.step({});
    fade_ = std::min(fadeLimit, fade_ + 2);
    if (fade_ < fadeLimit) return false;
    showCredits();
    return true;
  }
  if (drive_) {
    drive_->step();
    return drive_->finished() && openNextChapter();
  }
  if (walkHome_) {
    walkHome_->step();
    return walkHome_->finished() && openNextChapter();
  }
  if (partTitle_) {
    partTitle_->step();
    if (!partTitle_->finished()) return false;
    startStory(partTitle_->chapter());
    fade_ = fadeLimit;
    return true;
  }
  if (rewind_) {
    rewind_->step();
    if (!rewind_->finished()) return false;
    enterMission(chapterInfo(Chapter::Safehouse).intro);
    return true;
  }
  if (lastRide_) {
    lastRide_->step(input.attackPressed || input.executePressed);
    return lastRide_->finished() && endLastRide();
  }
  if (chapterTitle_) {
    chapterTitle_->step();
    if (!chapterTitle_->finished()) return false;
    enterMission(chapterInfo(chapterTitle_->chapter()).mission);
    return true;
  }
  if (player_.storyOver()) {
    player_.step({});
    fade_ = std::min(fadeLimit, fade_ + player_.fadeSpeed());
    if (fade_ < fadeLimit) return false;
    endStory();
    return true;
  }
  if (player_.caught()) {
    player_.step({});
    fade_ = std::min(fadeLimit, fade_ + 10);
    if (fade_ == fadeLimit) sendBack();
    return false;
  }
  if (player_.choosingMask()) {
    fade_ = std::max(0, fade_ - 5);
    player_.step(input);
    if (player_.choosingMask()) return false;
    // The mission starts here. A retry keeps the mask and skips the menu.
    progress_.mask = player_.mask();
    player_.takeStartWeapon();
    retry_ = player_;
    retry_.wearMask(progress_.mask);
    showTitle();
    return false;
  }
  if (!player_.dead() && !player_.talking()) ++elapsedSteps_;
  // objEffector decreases amount by 10 on exit and restores it by 5 on entry.
  if (leaving_ || player_.car().phase == CarPhase::Departing) {
    if (leaving_) player_.stepStairs();
    else player_.step({});
    fade_ = std::min(fadeLimit, fade_ + 10);
    if (fade_ < fadeLimit) return false;
    const auto& destination = !leaving_ ? (room_.bike ? room_.bike->destination : room_.car->destination) : player_.climbs() ? room_.hatch->destination :
                              player_.ride() ? player_.ride()->destination : player_.stairway().destination;
    if (roomIdOf(destination) == RoomId::Score) {
      showResults(destination, player_.score().summary(elapsedSteps_), trial_ ? std::optional(progress_) : std::nullopt);
    } else if ((inHomeHall(room_.id) || room_.id == RoomId::BikerBar) && !leaving_) {
      startChapter(chapterOf(room_.id));
    } else if (!leaving_ && !inShop(room_.id) && chapterInfo(chapterOf(room_.id)).maxPoints == 0) {
      leaving_ = false;
      return leaveWithoutResults();
    } else if (inShop(room_.id)) {
      drive_.emplace(loadCityArt(path_.parent_path()));
    } else {
      travel(destination);
    }
    leaving_ = false;
    return true;
  }

  fade_ = std::max(0, fade_ - 5);
  const bool depositing = player_.depositingBriefcase();
  const bool alone = player_.bikerWaits();
  const bool quiet = !player_.state().van;
  const bool undisturbed = !player_.intruderCame();
  player_.step(input);
  heardTalks_ = player_.heardTalks();
  if (const auto date = player_.dateFade()) fade_ = static_cast<i32>(*date * fadeLimit);
  // The profile keeps a letter at once, so a death does not bring it back. Trials leave the profile alone.
  if (!trial_ && room_.token && player_.state().letterTaken) {
    progress_.letters.set(room_.token->letter);
    retry_.removeLetter();
  }
  if (!trial_ && room_.hiddenMask && player_.state().maskTaken) {
    const auto mask = room_.hiddenMask->mask;
    if (!progress_.masks.test(static_cast<usize>(mask))) foundMasks_.push_back(mask);
    progress_.masks.set(static_cast<usize>(mask));
    retry_.removeHiddenMask();
  }
  if (player_.reachedCheckpoint()) {
    retry_ = player_;
    retrySteps_ = elapsedSteps_;
  }
  if (floorsClear() && !player_.missionDone() && !player_.besieged()) player_.completeMission();
  // objHobo replaces the alley-entry checkpoint once the encounter begins.
  if (depositing && !player_.depositingBriefcase()) {
    retry_ = player_;
    retrySteps_ = elapsedSteps_;
  }
  // The biker has seen the player. From here on he starts again in front of him.
  if (alone && !player_.bikerWaits()) {
    retry_ = player_;
    retrySteps_ = elapsedSteps_;
  }
  // objPlayerBoss does the same.
  if (undisturbed && player_.intruderCame()) {
    retry_ = player_;
    retrySteps_ = elapsedSteps_;
  }
  // objVan saves the game when it comes, so a retry repeats only this fight.
  if (quiet && player_.state().van) {
    retry_ = player_;
    retrySteps_ = elapsedSteps_;
  }
  if (player_.climbs() || player_.ride()) {
    leaving_ = true;
  } else if (const auto stairs = player_.stairsContact()) {
    leaving_ = true;
    player_.takeStairs(*stairs);
  }
  return false;
}

bool WalkRun::clearBefore(RoomId floor) const {
  const auto saved = savedRooms_.find(roomPath(path_.parent_path(), floor));
  return saved != savedRooms_.end() && WalkSession::remainingEnemies(saved->second) == 0;
}

bool WalkRun::floorsClear() const {
  const auto floors = chapterInfo(chapterOf(room_.id)).floors;
  return std::ranges::contains(floors, room_.id) && player_.stageClear() &&
         std::ranges::all_of(floors, [&](RoomId floor) { return floor == room_.id || clearBefore(floor); });
}

void WalkRun::endStory() {
  if (room_.id == RoomId::Tutorial) {
    openChapter(Chapter::Metro);
  } else if (room_.id == RoomId::Homecoming) {
    fallen_ = player_.fallen();
    enterMission(RoomId::Coma);
  } else if (room_.id == RoomId::Coma) {
    startChapter(Chapter::Trauma);
  } else if (room_.id == RoomId::HospitalTalk) {
    // A new start of the mission begins with the talk again.
    travel(roomPath(path_.parent_path(), RoomId::HospitalFloor));
    player_.showDate();
  } else if (room_.id == RoomId::HospitalEntrance) {
    leaveHospital();
  } else {
    enterMission(room_.id == RoomId::SecondDream ? RoomId::FifthHome : room_.id == RoomId::ThirdDream ? RoomId::NinthHome : RoomId::Apartment);
  }
}

void WalkRun::leaveHospital() {
  // objHospitalTransition opens the next chapter and gives the best grade for this one. Nobody has counted any points.
  if (!trial_) {
    auto& record = progress_.record(Chapter::Trauma);
    record.cleared = true;
    record.bestGrade = 15;
  }
  closeScenes();
  walkHome_.emplace(loadCityArt(path_.parent_path()));
}

void WalkRun::returnToCheckpoint() {
  player_ = retry_;
  player_.forgive();
  if (settings_.skipBossTalk) player_.cutBossTalk();
  elapsedSteps_ = retrySteps_;
}

void WalkRun::sendBack() {
  returnToCheckpoint();
  cutView();
}

bool WalkRun::leaveWithoutResults() {
  if (room_.id == RoomId::JanitorsHouse) return startLastRide();
  if (!trial_) progress_.record(chapterOf(room_.id)).cleared = true;
  return openNextChapter();
}

bool WalkRun::startLastRide() {
  if (!trial_) {
    // objBikeEnding gives the best grade, and a mask for each of the two ends.
    auto& record = progress_.record(Chapter::Resolution);
    record.cleared = true;
    record.bestGrade = 15;
    const auto reward = player_.inventory().files ? nigelMask : louieMask;
    if (!progress_.masks.test(static_cast<usize>(reward))) foundMasks_.push_back(reward);
    progress_.masks.set(static_cast<usize>(reward));
  }
  closeScenes();
  lastRide_.emplace(loadLastRideArt(path_.parent_path()));
  return true;
}

bool WalkRun::endLastRide() {
  if (foundMasks_.empty()) return openNextChapter();
  closeScenes();
  results_.emplace(std::exchange(foundMasks_, {}), progress_, loadResultsArt(path_.parent_path()));
  fade_ = fadeLimit;
  return true;
}

void WalkRun::solvePuzzle() {
  progress_.puzzleSolved = true;
  player_.tellPassword(true);
  retry_.tellPassword(true);
}

bool WalkRun::openNextChapter() {
  const auto next = static_cast<usize>(chapterOf(room_.id)) + 1;
  finished_ = next >= playableChapters || chapterInfo(chapterOf(room_.id)).bonus || chapterInfo(static_cast<Chapter>(next)).bonus;
  if (!finished_) openChapter(static_cast<Chapter>(next));
  return !finished_;
}

void WalkRun::openChapter(Chapter chapter) {
  if (!chapterInfo(chapter).part) {
    // A chapter without a morning opens with its title.
    if (chapterInfo(chapter).intro == chapterInfo(chapter).mission) startChapter(chapter);
    else enterMission(chapterInfo(chapter).intro);
    return;
  }
  closeScenes();
  partTitle_.emplace(loadPartTitleArt(path_.parent_path()), chapter);
}

void WalkRun::showCredits() {
  closeScenes();
  // This chapter has no results, so nothing else tells that it is done.
  if (!trial_) progress_.record(chapterOf(room_.id)).cleared = true;
  credits_.emplace(loadEndCreditsArt(path_.parent_path()));
}

void WalkRun::leaveCredits() {
  if (credits_) credits_->leave();
  if (lastRide_) lastRide_->leave();
}

void WalkRun::closeScenes() {
  results_.reset();
  resultsLeaving_ = false;
  partTitle_.reset();
  chapterTitle_.reset();
  drive_.reset();
  walkHome_.reset();
  credits_.reset();
  rewind_.reset();
  lastRide_.reset();
  finished_ = false;
}

void WalkRun::startStory(Chapter chapter) {
  if (chapter != Chapter::Safehouse) {
    startMission(roomPath(path_.parent_path(), chapterInfo(chapter).intro));
    return;
  }
  closeScenes();
  rewind_.emplace(loadRewindArt(path_.parent_path()));
}

void WalkRun::startChapter(Chapter chapter) {
  closeScenes();
  foundMasks_.clear();
  heardTalks_.reset();
  chapterTitle_.emplace(loadChapterTitleArt(path_.parent_path()), chapter);
}

void WalkRun::enterMission(RoomId room) {
  startMission(roomPath(path_.parent_path(), room));
  fade_ = fadeLimit;
}

void WalkRun::showResults(const std::filesystem::path& path, MissionResults summary, std::optional<GameProgress> preview) {
  summary.chapter = chapterOf(room_.id);
  summary.foundMasks = std::exchange(foundMasks_, {});
  results_.emplace(std::move(summary), preview.value_or(progress_), preview.has_value(),
                   loadResultsArt(path.parent_path()));
  resultsLeaving_ = false;
}

bool WalkRun::stepResults(const WalkInput& input) {
  if (resultsLeaving_) {
    results_->step(false, false);
    fade_ = std::min(fadeLimit, fade_ + 5);
    if (fade_ == fadeLimit && results_->page() == ResultsPage::Complete) {
      const auto shop = chapterInfo(chapterOf(room_.id)).shop;
      if (shop == RoomId::Other) return openNextChapter();
      enterMission(shop);
      return true;
    }
    if (fade_ == fadeLimit && results_->onlyMasks()) return openNextChapter();
    if (fade_ == fadeLimit) {
      results_->nextPage();
      resultsLeaving_ = false;
      if (results_->page() == ResultsPage::Complete && !results_->preview()) progress_ = results_->progress();
    }
    return false;
  }
  fade_ = std::max(0, fade_ - 10);
  const bool pressed = input.attackPressed || input.executePressed;
  resultsLeaving_ = results_->step(input.attackHeld, pressed && fade_ == 0) ||
                    (results_->page() == ResultsPage::Complete && pressed && fade_ == 0);
  return false;
}

void WalkRun::travel(std::filesystem::path nextPath) {
  auto nextRoom = loadWalkRoom(nextPath);
  const bool climbs = leaving_ && player_.climbs();
  const auto* const ride = leaving_ ? player_.ride() : nullptr;
  const bool walks = leaving_ && !climbs && !ride;
  const auto left = player_.position() + (walks ? player_.stairway().shift : glm::vec2(0));
  const bool returns = std::ranges::any_of(nextRoom.stairs, [&](const Stairway& stairs) { return stairs.destination.filename() == path_.filename(); });
  auto spawn = climbs ? nextRoom.hatch->arrival : ride ? left + ride->shift : nextRoom.arrivalFrom(path_, left);
  if (walks) {
    // Both rooms share the same stairwell lane. Fall back to the landing center if the lane is obstructed.
    const bool vertical = player_.stairway().direction.x == 0;
    // Nothing leads back from the hall of the mansion, so its own place for the player is only the one for a start there.
    const auto landing = !returns ? left : vertical ? glm::vec2(left.x, spawn.y) : glm::vec2(spawn.x, left.y);
    const auto shape = collisionShape(nextRoom.playerMask, landing);
    if (std::ranges::none_of(nextRoom.obstacles, [&](auto box) { return overlaps(shape, box); })) spawn = landing;
  }
  const auto inventory = leaving_ ? player_.inventory() : nextRoom.spawnInventory;
  const auto facing = leaving_ ? player_.facing() : 0;
  const bool done = leaving_ && player_.floorDone();
  const auto wounds = leaving_ ? player_.wounds() : 0;
  // objEffector makes every room persistent when it starts, whatever its file says. Only a car leaves the floors behind.
  if (leaving_) savedRooms_.insert_or_assign(path_, player_.state());
  else savedRooms_.clear();
  path_ = std::move(nextPath);
  room_ = std::move(nextRoom);
  auto saved = savedRooms_.extract(path_);
  player_ = WalkSession(room_, spawn, saved.empty() ? std::nullopt : std::optional(std::move(saved.mapped())),
                        inventory, facing, player_.score(), nextSeed());
  applyProgress(player_);
  if (leaving_) player_.startTrain();
  for (const auto floor : chapterInfo(chapterOf(room_.id)).floors) {
    if (floor != room_.id && clearBefore(floor)) player_.forgetFloor(floor);
  }
  // What is done on one floor is done for the whole building.
  if (done) {
    player_.finishMission();
    if (inEntrance(room_.id)) player_.meetProducer();
    if (inEntrance(room_.id)) player_.surroundDen();
  }
  retry_ = player_;
  retrySteps_ = elapsedSteps_;
  // Only a restart heals him, as in the source.
  player_.setWounds(wounds);
}

void WalkRun::setTrial(WalkSession session) {
  player_ = std::move(session);
  applyProgress(player_);
  retry_ = player_;
  retrySteps_ = elapsedSteps_;
  closeScenes();
  fade_ = 0;
  leaving_ = false;
  trial_ = true;
  cutView();
}

void WalkRun::resetRoom() {
  if (path_ == missionPath_) {
    restartMission();
    return;
  }
  const bool carriedFromAnotherRoom = !multiRoomTrial_ && !room_.briefcaseArt && player_.inventory().briefcase;
  if (multiRoomTrial_) savedRooms_.clear();
  multiRoomTrial_ = false;
  auto inventory = room_.spawnInventory;
  inventory.briefcase |= carriedFromAnotherRoom;
  elapsedSteps_ = 0;
  // The clock and the score restart in the middle of the mission, so the results stay a preview.
  setTrial(WalkSession(room_, room_.spawn, std::nullopt, inventory, 0, {}, nextSeed()));
}

void WalkRun::startMission(std::filesystem::path path) {
  missionPath_ = std::move(path);
  closeScenes();
  restartMission();
}

void WalkRun::restartMission() {
  // A title belongs to a chapter that has not started yet.
  if (chapterTitle_) {
    startChapter(chapterTitle_->chapter());
    return;
  }
  if (partTitle_) {
    openChapter(partTitle_->chapter());
    return;
  }
  if (rewind_) {
    startStory(Chapter::Safehouse);
    return;
  }
  if (path_ != missionPath_) {
    room_ = loadWalkRoom(missionPath_);
    path_ = missionPath_;
  }
  savedRooms_.clear();
  multiRoomTrial_ = false;
  elapsedSteps_ = 0;
  setTrial(WalkSession(room_, room_.spawn, std::nullopt, room_.spawnInventory, 0, {}, nextSeed()));
  trial_ = false;
  beginMission();
}

void WalkRun::retry() {
  if (player_.choosingMask() || partTitle_ || chapterTitle_ || drive_ || walkHome_ || credits_ || rewind_ || lastRide_ || (results_ && results_->onlyMasks()) || player_.storyEnds()) return;
  // The dead player does not get another try. He dreams.
  if (player_.murdered()) {
    player_.fallAsleep();
    return;
  }
  if (results_ && results_->page() == ResultsPage::Complete && !results_->preview()) {
    restartMission();
    return;
  }
  returnToCheckpoint();
  // The results that follow show a new mask again.
  if (results_ && !results_->preview()) foundMasks_ = results_->summary.foundMasks;
  results_.reset();
  fade_ = 0;
  leaving_ = false;
  cutView();
}

}
