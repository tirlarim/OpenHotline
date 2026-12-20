#pragma once

#include "Conversation.hpp"
#include "Interrogation.hpp"
#include "PlayerPose.hpp"
#include "WalkRoom.hpp"
#include "Results.hpp"
#include "SceneHold.hpp"
#include "Settings.hpp"

#include <types/types.h>

#include <glm/mat2x2.hpp>

namespace oh {

struct WalkInput {
  glm::vec2 movement{0, 0};
  std::optional<glm::vec2> look;
  bool lookFurther = false;
  bool attackHeld = false;
  bool attackPressed = false;
  bool secondaryPressed = false;
  bool secondaryHeld = false;
  bool secondaryReleased = false;
  bool executePressed = false;
  // Locks the aim on the enemy under the cursor, or releases it.
  bool lockPressed = false;
  // The size of the view, for the lines in it that the mouse can choose.
  glm::vec2 view{480, 270};
};

struct FollowCamera {
  glm::vec2 center;
  f32 angle = 0;

  // From the room to the view. As in GameMaker, the picture turns counterclockwise for a positive angle.
  glm::mat2 rotation() const;
};

class WalkSession;

// Watches the steps of every session. Only scripts/compare_simulation.py has one, to find out whether two versions of the
// game play the same.
class StepProbe {
public:
  virtual ~StepProbe() = default;
  // May change the input, so the same tests reach more moments.
  virtual void before(WalkSession& session, WalkInput& input) = 0;
  virtual void after(const WalkSession& session) = 0;
};

class WalkSession {
public:
  static inline StepProbe* stepProbe = nullptr;

  WalkSession(const WalkRoom& room, glm::vec2 spawn, std::optional<WalkRoomState> saved = std::nullopt,
              PlayerInventory inventory = {}, f32 facing = 0, MissionScore score = {}, u32 seed = WalkRoomState::fixedSeed);

  void step(const WalkInput& input);

  // A copy for drawing between two steps. An amount of 0 shows the previous step and 1 shows this one.
  // Only positions and angles blend; animation frames change on whole steps, as in GMX.
  WalkSession between(const WalkSession& previous, f32 amount) const;
  // Turns the player towards the cursor. Drawing uses it to show the aim without waiting for the next step.
  void aimAt(glm::vec2 look);
  bool carReady() const;
  const CarState& car() const { return car_; }
  usize remainingEnemies() const { return remainingEnemies(state_); }
  static usize remainingEnemies(const WalkRoomState& state);
  // All enemies of this stage are defeated.
  bool stageClear() const;
  bool stairsOpen() const;
  // The index of the open stairs that the player stands on.
  std::optional<usize> stairsContact() const;
  void stepStairs();
  // The player begins to leave by the stairs.
  void takeStairs(usize index) {
    state_.stairsUsed = true;
    stairway_ = index;
  }
  // The player is on his way through the hatch.
  bool climbs() const;
  // The elevator that takes him to the other floor.
  const Elevator* ride() const { return ride_ ? &room_->elevators[*ride_] : nullptr; }
  // Nobody is left who keeps the player on this floor, and he does not have to come back.
  bool floorDone() const;
  // The van stands in the entrance, and its driver is alive.
  bool besieged() const { return state_.van && !state_.van->over; }
  // The biker sits at his computer and has not seen the player.
  bool bikerWaits() const { return state_.biker && state_.biker->phase == BikerPhase::Computer; }
  // The first player has come for the biker.
  bool intruderCame() const { return state_.phoneRaid && state_.phoneRaid->arrived(); }
  // A metal detector of this floor rings.
  bool ringing() const;
  // The player is outside of the window, where nobody sees him.
  bool onLedge() const { return ledgeWalk_.has_value(); }
  // The old man is dead and the photograph has flown away. The credits follow.
  bool storyEnds() const { return state_.balcony && state_.balcony->over(); }
  // The stairs that he takes.
  const Stairway& stairway() const { return room_->stairs.at(stairway_); }
  void startTrain();
  bool depositingBriefcase() const { return state_.alley && state_.alley->depositing(); }
  bool alleyCleared() const { return state_.alley && remainingEnemies() == 0; }
  bool missionDone() const { return state_.missionDone || alleyCleared(); }
  // The bullets that the player has survived since he put on his mask. They go with him to another floor.
  i32 wounds() const { return wounds_; }
  void setWounds(i32 wounds) { wounds_ = wounds; }
  // The producer rises when the player comes back from the upper floor of his villa.
  void meetProducer();
  // The police wait in the den when the player comes back from its upper floor.
  void surroundDen();
  bool carriesGirl() const;
  // An explosion drowns the music for a while, and the janitors make it quiet.
  f32 musicVolume() const;
  // Opens the way to the car after everybody upstairs is dead.
  void finishMission() { state_.missionDone = true; }
  // The same with the banner and the sound.
  void completeMission();
  // Nothing is left to do on this floor, so the arrows do not lead there.
  void forgetFloor(RoomId floor) { state_.clearedFloors.push_back(floor); }
  void appendRoomDraws(std::vector<SpriteDraw>& draws, bool leaving) const;

  const WalkRoom& room() const { return *room_; }
  glm::vec2 position() const { return position_; }
  f32 facing() const { return facing_; }
  const FollowCamera& camera() const { return camera_; }
  // The place of the crosshair from the player while the mouse is in the middle of the view.
  glm::vec2 cursorLean() const { return cursorLean_; }
  const Hud& hud() const { return hud_; }
  // The index of the enemy that the player aims at without the mouse. In the hall of the mansion, it is the index of a hallTarget.
  std::optional<usize> lockedEnemy() const { return lock_; }
  // What a click or Space would do here.
  CursorAction cursorAction() const;
  const WalkRoomState& state() const { return state_; }
  const MissionScore& score() const { return score_; }
  const std::vector<DoorState>& doors() const { return state_.doors; }
  bool dead() const { return death_.has_value(); }
  bool invulnerable() const { return invulnerable_; }
  void setInvulnerable(bool value) { invulnerable_ = value; }
  PlayerInventory inventory() const { return inventory_; }
  i32 reload() const { return reload_; }
  bool attacking() const { return attacking_; }
  bool executing() const { return execution_.has_value(); }
  bool shielded() const { return shield_.has_value(); }
  void appendPlayerDraws(std::vector<SpriteDraw>& draws) const;
  void appendEnemyDraws(std::vector<SpriteDraw>& draws) const;
  // Points that float in the room, over everything else.
  void appendPopupDraws(std::vector<SpriteDraw>& draws) const;
  // The interface, with the origin in the top-left corner of the view. The cursor is relative to the center.
  void appendHudDraws(std::vector<SpriteDraw>& draws, glm::vec2 viewSize, std::optional<glm::vec2> cursor) const;
  // Oscar sees almost nothing. This circle takes the light out of the whole picture, and a banner lies over it.
  std::optional<SceneVignette> gloom() const;
  void appendBannerDraws(std::vector<SpriteDraw>& draws, glm::vec2 viewSize) const;
  void showTitle(std::string_view title) { hud_.showTitle(title); }
  // Shows the date on a black screen. The room appears behind it later.
  void showDate() { dateSteps_ = 0; }
  // The fade that belongs to the date, from 0 to 1.
  std::optional<f32> dateFade() const;
  // The hints and the tutorial name the keys of these settings, which must outlive the session.
  void showKeys(const Settings& settings) { settings_ = &settings; }
  // Text over everything, even over the fade.
  void appendDateDraws(std::vector<SpriteDraw>& draws, glm::vec2 viewSize) const;

  // Leaves the room without its hidden letter, because the player has it already.
  void removeLetter() { state_.letterTaken = true; }
  // The same for the mask that the player has found already.
  void removeHiddenMasks(const UnlockedMasks& found) { state_.masksTaken |= found; }

  void wearMask(i32 mask);
  void removeMask() { masked_ = false; }
  // Dennis starts the mission with a knife, and Carl with a drill.
  void takeStartWeapon();
  // Takes the mask off and opens the menu. The player can move again when it has closed.
  void chooseMask(UnlockedMasks unlocked, i32 selected);
  bool choosingMask() const { return menu_.has_value(); }
  const std::optional<MaskMenu>& maskMenu() const { return menu_; }
  i32 mask() const { return mask_; }
  bool masked() const { return masked_; }
  // The story of this room has ended, and the next one begins.
  bool storyOver() const { return state_.story && state_.story->over; }
  // The lights of a dark room, from the top-left corner of the view. A bright room has none.
  std::vector<ViewLight> viewLights(glm::vec2 viewSize) const;
  std::vector<ViewBeam> viewBeams(glm::vec2 viewSize) const;
  // Somebody speaks to the player, who can only look around.
  // What the bosses have said so far, and whether they leave it out from now on.
  const BossTalks& heardTalks() const { return heardTalks_; }
  void rememberTalks(const BossTalks& heard, bool skip);
  // Ends the words of a boss that a checkpoint has kept.
  void cutBossTalk();
  bool talking() const { return interrogation_ || (conversation_ && conversation_->talking()); }
  const std::optional<Conversation>& conversation() const { return conversation_; }
  // The last talk of the biker.
  const std::optional<Interrogation>& interrogation() const { return interrogation_; }
  // The player has put the letters of the secret sentence together, so the biker knows the password of the janitors.
  void tellPassword(bool known) { knowsPassword_ = known; }
  bool vomiting() const { return vomitFrame_.has_value(); }
  // The murderer has shot the player. The story goes on in a dream, and the key to restart begins it.
  bool murdered() const;
  void fallAsleep();
  Fallen fallen() const;
  // The body lies at the same place in the dream.
  void layDown(const Fallen& body);
  // Somebody has found the patient and has said what he thinks of that.
  bool caught() const;
  // The player goes on from here after that. He gets a moment to hide.
  bool reachedCheckpoint() const;
  void forgive();
  // The patient sees everything twice.
  std::optional<DizzyView> dizzyView() const;
  // How much of the picture fades in one step at the end of the story of this room.
  i32 fadeSpeed() const;
  // Noise covers the view, as on a broken television.
  bool noisy() const { return state_.noise > 0; }
  // Fills the view behind the room.
  void appendBackgroundDraws(std::vector<SpriteDraw>& draws, glm::vec2 viewSize) const;

private:
  // Which pictures show the player now. Nothing here draws.
  PlayerPose playerPose() const;
  // Empty when no scene shows him in its own way.
  std::optional<PlayerPose> scenePose() const;
  PlayerPose executionPose() const;
  // The body and the mask on it, whose place depends on the frame of this animation.
  void addMasked(PlayerPose& pose, const SpriteDraw& body, MaskPose maskPose, usize frame, f32 side = 1) const;
  void addStandingLegs(PlayerPose& pose) const;
  void addSickness(PlayerPose& pose) const;
  void addGown(PlayerPose& pose) const;
  void addWalk(PlayerPose& pose) const;
  const std::vector<SpriteDraw>& attackFrames() const;
  const std::vector<SpriteDraw>& walkFrames() const;
  MaskPose attackMaskPose() const;
  // How to draw any pose. Nothing here chooses it.
  void appendPose(std::vector<SpriteDraw>& draws, const PlayerPose& pose) const;
  void appendDecorationDraws(std::vector<SpriteDraw>& draws) const;
  void appendLight(std::vector<SpriteDraw>& draws, glm::vec2 position, i32 depth, usize source, f32 flash = 0) const;
  // What the player does in this step, after the scenes have taken their part.
  struct Control {
    WalkInput input;
    // The movement, not longer than one.
    glm::vec2 direction;
    bool locked;
    bool onlyLooks;
    // Somebody spoke when this step began.
    bool listening;
  };
  // The stages of a step, in their order. It repeats the order of the events of the source.
  void stepWorld(const WalkInput& input);
  // The bullets, the water and the doors.
  void stepGunfire();
  // Returns true when the player is on his way out by car or motorcycle.
  bool stepDeparture();
  void stepSurroundings();
  // Whatever goes on without the player, also when he is dead.
  void stepFixtures();
  void stepAfterDeath();
  // The talks and the scenes that lock the player before he moves.
  void stepScenes(const WalkInput& input);
  Control takeControl(const WalkInput& requested, bool listening);
  void stepWalk(const Control& control);
  void turnPlayer(const Control& control);
  void stepActions(const Control& control);
  // Returns false when one of them has killed the player.
  bool stepOpponents();
  // Returns false while a scene has the view, so the player cannot leave.
  bool stepCamera(const Control& control);
  // How far the player looks with the mask that he wears.
  f32 viewReach() const;
  // What all scenes of this room take from the player now. It changes within a step, so ask again after a scene has moved on.
  SceneHold sceneHold() const;
  void maskMenuHolds(SceneHold& hold) const;
  void dateHolds(SceneHold& hold) const;
  void trainHolds(SceneHold& hold) const;
  // The briefcase at the dumpster, and the sickness after the fight.
  void alleyHolds(SceneHold& hold) const;
  // The player can look around but not act at the end of a story.
  void storyHolds(SceneHold& hold) const;
  // The murder and the dream after it.
  void homecomingHolds(SceneHold& hold) const;
  void wardrobeHolds(SceneHold& hold) const;
  void hospitalHolds(SceneHold& hold) const;
  void producerHolds(SceneHold& hold) const;
  void bikerHolds(SceneHold& hold) const;
  void vanHolds(SceneHold& hold) const;
  void ownerHolds(SceneHold& hold) const;
  void stationHolds(SceneHold& hold) const;
  void hallHolds(SceneHold& hold) const;
  void balconyHolds(SceneHold& hold) const;
  // The helmet, the bar and the hideout.
  void riderHolds(SceneHold& hold) const;
  void phoneRaidHolds(SceneHold& hold) const;
  // The cleaner, the terminal and the two janitors.
  void janitorsHold(SceneHold& hold) const;
  void ritualHolds(SceneHold& hold) const;
  void telephoneHolds(SceneHold& hold) const;
  void ledgeHolds(SceneHold& hold) const;
  void hatchHolds(SceneHold& hold) const;
  void carHolds(SceneHold& hold) const;
  // Ends the mission or the stage when everybody is dead.
  void stepOutcome();
  void stepHud();
  void stepMask(const WalkInput& input);
  bool seesDarkness() const;
  void stepLock(const WalkInput& input);
  // The vector from the player to whatever he aims at, if there is a target or a cursor.
  std::optional<glm::vec2> aimOffset(std::optional<glm::vec2> look) const;
  // Converts a position in the room to the view, with the origin in its top-left corner.
  glm::vec2 viewPosition(glm::vec2 position, glm::vec2 viewSize) const;
  void stepConversation(const WalkInput& input);
  void say(const Speech& speech);
  // Says nothing if the player has heard it and does not want to hear it again.
  void sayAsBoss(BossTalk talk, const Speech& speech);
  void stepStory(const WalkInput& input);
  void stepTutorial();
  void stepDream(const WalkInput& input);
  void stepHome(const WalkInput& input);
  void stepShop(const WalkInput& input);
  bool giftReady() const;
  void meetDogOwner();
  void meetKitchenCorpse();
  void passDeadTable();
  void appendDeadTableDraws(std::vector<SpriteDraw>& draws) const;
  void appendShopDraws(std::vector<SpriteDraw>& draws) const;
  // objPlayerMouseHouse reaches twelve pixels ahead with either mouse button.
  CollisionShape reach() const;
  std::optional<EnemyHit> stepProducer();
  void stepGirl();
  void stepBomb();
  // Returns true while the player opens the manhole or climbs.
  bool stepHatch();
  bool hatchReady() const;
  void startClimb();
  void stepSewer(const WalkInput& input);
  bool elevatorsRun() const;
  void stepElevators();
  void appendElevatorDraws(std::vector<SpriteDraw>& draws) const;
  bool openWindow();
  // Returns true while the player is outside of the window.
  bool stepLedge(const WalkInput& input);
  SpriteDraw ledgePose() const;
  void appendLedgePlayer(std::vector<SpriteDraw>& draws) const;
  void meetJanitor();
  void quietJanitor();
  void openAxeCase();
  void appendHotelDraws(std::vector<SpriteDraw>& draws) const;
  // The view of somebody who does not aim.
  void centerCamera();
  void appendHatchDraws(std::vector<SpriteDraw>& draws) const;
  void explode();
  void dieOfBlast();
  void appendBombDraws(std::vector<SpriteDraw>& draws) const;
  // Returns true when the fight with the producer is over. The player only walks then.
  bool takeGirl(const WalkInput& input);
  void finishProducer();
  bool finishesProducer() const;
  void stepTelephone();
  bool answerTelephone(const WalkInput& input);
  void appendTelephoneDraws(std::vector<SpriteDraw>& draws) const;
  // The biker and his cleaver. Each of them can hit the player.
  std::optional<EnemyHit> stepBiker();
  std::optional<EnemyHit> fightBiker();
  bool stepCleaver();
  void tossCleaver();
  void strikeBiker();
  void resumeBikerFight();
  bool finishesBiker() const;
  // The player is the biker himself.
  bool riderArmed() const;
  void stepRider(const WalkInput& input);
  void tossKnife();
  bool knifeHits(const RiderKnife& knife);
  void stepKnives();
  bool bikeReady() const;
  void stepBike();
  void stepBikeRide();
  void stepHelmet();
  void stepBar();
  void stepHideout();
  // The janitors of the last chapter.
  bool janitorsHoldPlayer() const;
  bool offersTerminal() const;
  void stepJanitors(const WalkInput& input);
  void stepCleaner();
  bool followCleaner();
  void stepTerminal(const WalkInput& input);
  void stepHideoutTalk(const WalkInput& input);
  void strikeJanitors();
  void appendJanitorDraws(std::vector<SpriteDraw>& draws) const;
  bool appendBusyRider(std::vector<SpriteDraw>& draws) const;
  void stepBanners();
  // The telephone company, its people and the first player.
  void stepPhoneRaid(const WalkInput& input);
  void stepOfficeWorkers();
  std::optional<EnemyHit> stepIntruder();
  void chaseBiker(Intruder& intruder);
  void beatIntruder(f32 away);
  void killOfficeWorker(OfficeWorker& person, f32 direction, bool stabbed);
  bool knifeHitsOffice(const RiderKnife& knife);
  void putCleaverAway();
  // The scene decides where he looks.
  bool raidTurnsPlayer() const;
  bool followIntruder();
  void appendPhoneRaidDraws(std::vector<SpriteDraw>& draws) const;
  void appendIntruderDraws(std::vector<SpriteDraw>& draws) const;
  void appendRaidRider(std::vector<SpriteDraw>& draws) const;
  // The men at the pentagram speak when nobody else is left.
  void stepRitual();
  bool ritualHoldsPlayer() const { return state_.ritual && state_.ritual->holdsPlayer(); }
  void appendRiderDraws(std::vector<SpriteDraw>& draws) const;
  void appendRiderSceneDraws(std::vector<SpriteDraw>& draws) const;
  // The van comes for a player who is on his way to the car.
  void stepVan();
  void driveVan();
  void stepAsideOfVan();
  void runOverPlayer();
  void defendVan();
  void stepFires();
  void surrenderVan();
  void finishDriver();
  bool vanHoldsPlayer() const;
  bool hiddenByVan() const { return state_.van && state_.van->hidesPlayer(); }
  void appendVanDraws(std::vector<SpriteDraw>& draws) const;
  // The man who runs the mafia club speaks to the player, falls and dies.
  void stepClubOwner();
  void openOffice();
  void finishOwner();
  bool finishesOwner() const;
  void appendClubOwnerDraws(std::vector<SpriteDraw>& draws) const;
  // The police station.
  void stepStation();
  void stepDetectors();
  void stepSpeechOfChief();
  void stepPrisoner();
  bool takeKeys();
  bool unlockCell();
  bool stranglesPrisoner() const;
  void appendStationDraws(std::vector<SpriteDraw>& draws) const;
  // The flat after the hospital.
  bool wearsGown() const;
  void stepWardrobe(const WalkInput& input, bool acts);
  void appendWardrobeDraws(std::vector<SpriteDraw>& draws) const;
  void appendFireDraws(std::vector<SpriteDraw>& draws) const;
  // The fights and the scenes in the mansion.
  struct ScriptedStep {
    glm::vec2 move{0, 0};
    f32 stride = 0;
  };
  bool hallHoldsPlayer() const;
  bool safeInMansion() const;
  std::optional<ScriptedStep> mansionStep();
  std::optional<ScriptedStep> balconyStep();
  void stepHall(const WalkInput& input);
  void stepPanthers();
  void dieOfPanther(Panther& panther);
  void stepBodyguard();
  void throwGuardKnife();
  void stepThrownKnives();
  void chokeBodyguard();
  void crawlBodyguard();
  void beatBodyguard(bool pressed);
  void stepLastBoss();
  void endLastBoss();
  void slideRevolver(Revolver& gun) const;
  // The panthers, the bodyguard and the boss, in this order. Empty when the player cannot aim at this one any more.
  std::optional<glm::vec2> hallTarget(usize index) const;
  usize hallTargets() const { return state_.hall->panthers.size() + 2; }
  std::optional<glm::vec2> lockedPlace() const;
  bool reachesLastGun() const;
  bool takeLastGun(const WalkInput& input);
  bool clearInHall(glm::vec2 from, glm::vec2 to) const;
  std::optional<glm::vec2> standNear(glm::vec2 place, f32 reach) const;
  void returnHallWeapons();
  void letGoForScene();
  void returnFromScene(i32 reload = 20);
  bool hiddenInHall() const { return state_.hall && state_.hall->hidesPlayer(); }
  void appendHallDraws(std::vector<SpriteDraw>& draws) const;
  void stepBalcony();
  void stepPhoto();
  bool followPhoto();
  f32 balconyVolume() const;
  f32 randomAngle();
  void appendBalconyDraws(std::vector<SpriteDraw>& draws) const;
  bool addBalconyPose(PlayerPose& pose) const;
  // Closes or opens all doors of the room.
  void barDoors(bool barred);
  bool takeClub();
  bool offersClub() const;
  void appendBikerDraws(std::vector<SpriteDraw>& draws) const;
  void appendDanceFloorDraws(std::vector<SpriteDraw>& draws) const;
  // The third visit to the store.
  void stepDelusion(bool acts);
  // The murder of the player and his dream after that.
  void stepMurder();
  // The patient in the dream has legs of his own.
  const std::vector<SpriteDraw>& walkingLegs() const;
  void stepComa();
  void appendHomecomingDraws(std::vector<SpriteDraw>& draws) const;
  void appendDreamerDraws(std::vector<SpriteDraw>& draws) const;
  // Nothing but furniture and glass is between the player and somebody at this place.
  bool noticedFrom(glm::vec2 watcher, CollisionBox mask, f32 reach) const;
  // The hospital has rules of its own for the player, the staff and the view.
  // Returns false in every other room.
  bool stepHospital(const WalkInput& input);
  void stepVision();
  void stepStaff();
  void walkDizzily(glm::vec2 direction);
  void reachOut();
  void stepUnlocking();
  void stepOutside(const WalkInput& input);
  void stepHospitalElevators();
  void stepExit();
  void stepBedsideTalk(const WalkInput& input);
  void stepDizzyCamera(const WalkInput& input);
  glm::vec2 framedCenter() const;
  void frameSpeaker(glm::vec2 speaker);
  bool patientTurns() const;
  bool showsCrosshair() const;
  void appendHospitalDraws(std::vector<SpriteDraw>& draws) const;
  void appendPatientDraws(std::vector<SpriteDraw>& draws) const;
  void appendDizzyDraws(std::vector<SpriteDraw>& draws, glm::vec2 viewSize) const;
  // One step of the date on the black screen. Returns true while nothing else happens.
  bool waitForDate();
  void appendDelusionDraws(std::vector<SpriteDraw>& draws) const;
  // Noise covers the view for some steps. The sound ends with it.
  void startNoise(i32 steps);
  void appendNoise(std::vector<SpriteDraw>& draws, glm::vec2 viewSize) const;
  // Covers the view with copies of a picture.
  static void appendTiles(std::vector<SpriteDraw>& draws, const SpriteDraw& picture, glm::vec2 viewSize);
  // The circles of the spotlights.
  void appendSpots(std::vector<ViewLight>& lights, glm::vec2 viewSize) const;
  void stepRaid();
  void stepAssault();
  void kickDoorIn();
  void stepSniper();
  // Nobody can kill the police, but a blow sends an officer to the floor for a while.
  void strikeOfficers();
  void appendRaidDraws(std::vector<SpriteDraw>& draws) const;
  void appendProducerDraws(std::vector<SpriteDraw>& draws) const;
  void appendHomeDraws(std::vector<SpriteDraw>& draws) const;
  // Sets the brightness that the lights of this color change to.
  void aimLight(glm::vec3 color, f32 target);
  std::optional<glm::vec2> speakerPosition() const;
  std::optional<glm::vec3> panelColor() const;
  void appendStoryDraws(std::vector<SpriteDraw>& draws) const;
  void stepSickness();
  bool objectiveDone() const;
  std::string_view hint() const;
  // The vector from the player to the crosshair. The mouse position is relative to the center of the view.
  void reachFurther(f32 reach);
  void leanCursor(glm::vec2 lean);
  glm::vec2 cursorOffset(glm::vec2 look) const;
  // These stairs stop the player and the briefcase like walls until everybody is dead.
  std::span<const Stairway> blockedStairs() const;
  // These stairs do not lead to the next thing to do.
  bool wrongWay(const Stairway& stairs) const;
  f32 sweep(f32 distance, bool horizontal) const;
  bool placeFree(glm::vec2 position) const;
  void watchExits();
  bool mayLeave() const { return missionDone() || outsiders_; }
  void moveAxis(bool horizontal, f32 walkSpeed);
  void die(const EnemyHit& hit);
  void dieOfBite(const EnemyHit& hit);
  // The dog follows the body until it lies still, and then it eats.
  void feedDogs();
  // One bullet kills every other time, and the next one always does.
  void takeBullets(const BulletHit& hit);
  void fall(usize sprite, usize frame, f32 direction, f32 speed, f32 scaleY);
  void stepDead();
  void stepCombat(const WalkInput& input);
  void changeWeapon(bool drop);
  void throwKnife(f32 speed, f32 spread);
  // The most shots that a gun has for this player.
  i32 capacity(WeaponKind weapon) const;
  bool takeLetter();
  bool takeMask();
  // The frames of the mask that the player pulls on.
  const std::vector<SpriteDraw>& maskCovers() const;
  // Tony kills with one punch and finishes with one blow.
  bool strongFists() const { return masked_ && mask_ == tonyMask; }
  // Nigel walks to the wrong side.
  bool reversed() const { return masked_ && mask_ == nigelMask; }
  void stepParkedCar();
  void stepCarRide();
  void appendCarDraws(std::vector<SpriteDraw>& draws) const;
  void stepBriefcase();
  void stepDumpster();
  void stepTrain();
  void updateTrain();
  void appendTrainDraws(std::vector<SpriteDraw>& draws) const;
  void pickUpBriefcase();
  void appendBriefcaseDraws(std::vector<SpriteDraw>& draws) const;
  bool tryDepositBriefcase();
  void appendDumpsterDraws(std::vector<SpriteDraw>& draws) const;
  // Knocked-out enemies die by a weapon or by fists. The other two have animations of their own.
  enum class ExecutionStyle : u8 { Finish, Throat, Snap };
  void stepExecution(bool attackPressed);
  // Lets go of the weapon in the hands. It falls to the left for a positive side.
  void letGoOfWeapon(f32 side);
  void beginAmbush(usize target, ExecutionStyle style, glm::vec2 place, f32 facing);
  bool cutThroatOfEnemy();
  bool snapNeckOfCrawler();
  // Returns true when the victim is dead.
  bool stepAmbush();
  void startExecution();
  // Steam rises from every pot of boiling water.
  void steamPots();
  void takeShield(usize enemy);
  const ShieldArt& shieldArt() const;
  void dropShield(EnemySprite sprite, i32 frame, f32 direction, f32 speed);
  void stepShield(const WalkInput& input);
  void moveWithShield(glm::vec2 direction);
  void takeBulletsWithShield(const BulletHit& hit);
  void appendShieldDraws(std::vector<SpriteDraw>& draws) const;

  struct Execution {
    usize target;
    f32 frame;
    f32 hurt = 0;
    i32 targetHurt = 0;
    i32 punches = 0;
    glm::vec2 previousPosition;
    ExecutionStyle style = ExecutionStyle::Finish;
    // The weapon that Willem takes from the victim.
    PlayerInventory loot = {};
    // How the biker does it.
    WeaponKind blow = WeaponKind::None;
  };

  // An enemy whom the player holds in front of himself.
  struct Shield {
    usize enemy;
    i32 strength;
    f32 stride = 0;
    // The frames of a shot and of breaking his neck.
    std::optional<f32> shot;
    std::optional<f32> snap;
    // Steps until the dead body falls.
    std::optional<i32> fallDelay;
    bool blasted = false;
    i32 lastBullets = 0;
  };

  struct Climb {
    // He turns to the ladder, waits for a moment and climbs.
    f32 angle;
    i32 wait = 5;
    f32 frame = 0;
  };

  struct LedgeWalk {
    enum class Phase : u8 { Out, Along, Over };
    Phase phase = Phase::Out;
    f32 frame = 0;
  };

  struct Death {
    usize sprite;
    usize frame;
    f32 direction;
    f32 speed;
    f32 scaleY;
    bool shot = false;
    // Flames cover him.
    bool burning = false;
  };

  const WalkRoom* room_;
  WalkRoomState state_;
  MissionScore score_;
  Hud hud_;
  bool wasClear_ = false;
  std::optional<MaskMenu> menu_;
  std::optional<Conversation> conversation_;
  std::optional<Interrogation> interrogation_;
  bool knowsPassword_ = false;
  bool bossSpeaks_ = false;
  BossTalks heardTalks_;
  bool skipsHeardTalks_ = false;
  usize stairway_ = 0;
  i32 mask_ = richardMask;
  bool masked_ = true;
  // The animation frame of pulling the mask on.
  std::optional<f32> maskSlip_;
  // How dark it is for Oscar. Night falls when he puts on his mask, and a new floor is dark at once.
  f32 gloom_ = 1;
  // The first murder by hand makes the player sick. Steps until then, and the animation frame after that.
  std::optional<i32> sicknessDelay_;
  std::optional<f32> vomitFrame_;
  // The share of the last step that this copy shows.
  f32 viewAmount_ = 1;
  glm::vec2 position_;
  glm::vec2 velocity_{0, 0};
  FollowCamera camera_;
  CarState car_;
  f32 facing_ = 0;
  f32 strideDirection_ = 0;
  f32 stride_ = 0;
  f32 arrowPhase_ = 0;
  std::optional<i32> dateSteps_;
  std::optional<usize> lock_;
  // Holding Shift moves the crosshair further away.
  f32 cursorReach_ = 1;
  // How far the view rests from the player, if it stays near the middle of the room instead of looking ahead.
  glm::vec2 cursorLean_{0, 0};
  // The view has left the player for a speaker, a train or somebody else.
  bool viewAway_ = false;
  // Its place in the room after the last step. It stays there when the player dies.
  std::optional<glm::vec2> crosshair_;
  static const Settings& defaultSettings();
  const Settings* settings_ = &defaultSettings();
  std::optional<Death> death_;
  // Brightens the light around the player after a shot.
  f32 muzzleLight_ = 0;
  bool invulnerable_ = false;
  // Somebody is still in front of the house.
  bool outsiders_ = false;
  // Single bullets that he has survived since he put on his mask.
  i32 wounds_ = 0;
  static constexpr i32 maxWounds = 2;
  PlayerInventory inventory_;
  i32 reload_ = 0;
  bool attacking_ = false;
  // His hand is empty, but the arm still moves.
  bool throwsKnife_ = false;
  f32 attackFrame_ = 0;
  f32 scaleY_ = 1;
  i32 secondaryHold_ = 0;
  std::optional<Execution> execution_;
  std::optional<Shield> shield_;
  std::optional<Climb> climb_;
  std::optional<LedgeWalk> ledgeWalk_;
  std::optional<usize> ride_;
  // The biker at home, and the frame in which he puts on his helmet.
  bool bareheaded_ = false;
  std::optional<f32> helmetFrame_;
  MountState mount_;
  f32 janitorVolume_ = 1;
};

}
