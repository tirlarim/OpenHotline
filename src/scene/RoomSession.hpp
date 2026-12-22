#pragma once
#include "DateTitle.hpp"
#include "Mission.hpp"
#include "Player.hpp"
#include "PlayerPose.hpp"
#include "PlayerView.hpp"
#include "Room.hpp"
#include "Results.hpp"
#include "Scene.hpp"
#include "Settings.hpp"
#include "Talk.hpp"
#include "PlayerInput.hpp"
#include "WornMask.hpp"
#include <types/types.h>

namespace oh {

struct Ground;
struct PlayerWorld;

class RoomSession;

// Watches the steps of every session. Only the tests have one: scripts/compare_simulation.py finds out whether two versions
// of the game play the same, and LayerTests.cpp looks at what is drawn.
class StepProbe {
public:
  virtual ~StepProbe() = default;
  // May change the input, so the same tests reach more moments.
  virtual void before(RoomSession& session, PlayerInput& input) = 0;
  virtual void after(const RoomSession& session) = 0;
};

class RoomSession {
public:
  static inline StepProbe* stepProbe = nullptr;

  RoomSession(const Room& room, glm::vec2 spawn, std::optional<RoomState> saved = std::nullopt,
              PlayerInventory inventory = {}, f32 facing = 0, MissionScore score = {}, u32 seed = RoomState::fixedSeed);

  void step(const PlayerInput& input);

  // A copy for drawing between two steps. An amount of 0 shows the previous step and 1 shows this one.
  // Only positions and angles blend; animation frames change on whole steps, as in GMX.
  RoomSession between(const RoomSession& previous, f32 amount) const;
  // Turns the player towards the cursor. Drawing uses it to show the aim without waiting for the next step.
  void aimAt(glm::vec2 look);
  bool carReady() const { return oh::carReady(*room_, state_, player_.inventory, talk_.conversation.has_value()); }
  const CarState& car() const { return car_; }
  usize remainingEnemies() const { return oh::remainingEnemies(state_); }
  // All enemies of this stage are defeated.
  bool stageClear() const;
  bool stairsOpen() const { return oh::stairsOpen(*room_, state_); }
  // The index of the open stairs that the player stands on.
  std::optional<usize> stairsContact() const;
  // Walks the player out of the room. He has no say, so still carries only what the screen is.
  void stepStairs(const PlayerInput& still = {});
  // The player begins to leave by the stairs.
  void takeStairs(usize index) {
    state_.stairsUsed = true;
    stairway_ = index;
  }
  // The player has come in from another floor.
  void arrive() { stepScenesAt(SceneStage::Arrival, {}); }
  // The player is on his way through the hatch.
  bool climbs() const { return progressOf(state_).climbsTo; }
  // The elevator that takes him to the other floor.
  const Elevator* ride() const { return ride_ ? &room_->elevators[*ride_] : nullptr; }
  // Nobody is left who keeps the player on this floor, and he does not have to come back.
  bool floorDone() const;
  // A metal detector of this floor rings.
  bool ringing() const { return progressOf(state_).alarm; }
  // The old man is dead and the photograph has flown away. The credits follow.
  bool storyEnds() const { return progressOf(state_).credits; }
  // The stairs that he takes.
  const Stairway& stairway() const { return room_->stairs.at(stairway_); }
  bool missionDone() const { return oh::missionDone(state_); }
  // The bullets that the player has survived since he put on his mask. They go with him to another floor.
  i32 wounds() const { return player_.wounds; }
  void setWounds(i32 wounds) { player_.wounds = wounds; }
  // An explosion drowns the music for a while, and the janitors make it quiet.
  f32 musicVolume() const;
  // Opens the way to the car after everybody upstairs is dead.
  void finishMission() { state_.missionDone = true; }
  // The same with the banner and the sound.
  void completeMission() { oh::completeMission(state_, hud_); }
  // Nothing is left to do on this floor, so the arrows do not lead there.
  void forgetFloor(RoomId floor) { state_.clearedFloors.push_back(floor); }
  void appendRoomDraws(std::vector<SpriteDraw>& draws, bool leaving) const;

  const Room& room() const { return *room_; }
  glm::vec2 position() const { return player_.position; }
  f32 facing() const { return player_.facing; }
  const FollowCamera& camera() const { return view_.camera; }
  // The place of the crosshair from the player while the mouse is in the middle of the view.
  glm::vec2 cursorLean() const { return view_.cursorLean; }
  const Hud& hud() const { return hud_; }
  // The index of the enemy that the player aims at without the mouse. The targets of the scenes follow after the last enemy.
  std::optional<usize> lockedEnemy() const { return player_.lock; }
  // The same for the enemy that an attack without a pointer goes to.
  std::optional<usize> assistedEnemy() const { return view_.assist; }
  // What a click or Space would do here.
  CursorAction cursorAction() const;
  // What the attack button does here where it does not hit, such as answering a telephone.
  std::optional<UseAction> useAction() const;
  // The second button takes something here that is no weapon: the briefcase, a letter or a mask.
  bool takesFind() const;
  // Space snaps the neck of a wounded man who crawls here. The crosshair of the source does not show it.
  bool reachesCrawler() const;
  const RoomState& state() const { return state_; }
  const MissionScore& score() const { return score_; }
  const std::vector<DoorState>& doors() const { return state_.doors; }
  bool dead() const { return player_.death.has_value(); }
  bool invulnerable() const { return player_.invulnerable; }
  void setInvulnerable(bool value) { player_.invulnerable = value; }
  PlayerInventory inventory() const { return player_.inventory; }
  i32 reload() const { return player_.reload; }
  bool attacking() const { return player_.attacking; }
  bool executing() const { return player_.execution.has_value(); }
  bool shielded() const { return player_.shield.has_value(); }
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
  void showDate() { date_.show(); }
  // The fade that belongs to the date, from 0 to 1.
  std::optional<f32> dateFade() const { return date_.fade(); }
  // The hints and the tutorial name the keys of these settings, which must outlive the session.
  void showKeys(const Settings& settings) { settings_ = &settings; }
  // Text over everything, even over the fade.
  void appendDateDraws(std::vector<SpriteDraw>& draws, glm::vec2 viewSize) const { date_.append(draws, room_->id, room_->hudArt.title, viewSize); }

  // Leaves the room without its hidden letter, because the player has it already.
  void removeLetter() { state_.letterTaken = true; }
  // The same for the mask that the player has found already.
  void removeHiddenMasks(const UnlockedMasks& found) { state_.masksTaken |= found; }

  void wearMask(i32 mask) { oh::wearMask(player_, state_, mask); }
  void removeMask() { player_.masked = false; }
  void takeStartWeapon() { oh::takeStartWeapon(player_, *room_); }
  // Takes the mask off and opens the menu. The player can move again when it has closed.
  void chooseMask(UnlockedMasks unlocked, i32 selected);
  bool choosingMask() const { return menu_.has_value(); }
  const std::optional<MaskMenu>& maskMenu() const { return menu_; }
  i32 mask() const { return player_.mask; }
  bool masked() const { return player_.masked; }
  // The story of this room has ended, and the next one begins.
  bool storyOver() const { return state_.story && state_.story->over; }
  // The lights of a dark room, from the top-left corner of the view. A bright room has none.
  std::vector<ViewLight> viewLights(glm::vec2 viewSize) const;
  std::vector<ViewBeam> viewBeams(glm::vec2 viewSize) const;
  // Which bosses have spoken so far, and whether noise takes the place of their words from now on.
  const Openings& heardOpenings() const { return talk_.heard; }
  void rememberOpenings(const Openings& heard, bool rewinds) {
    talk_.heard = heard;
    talk_.rewindsHeard = rewinds;
  }
  void rewindOpening() { talk_.rewindOpening(); }
  bool rewinding() const { return talk_.rewinding(); }
  // Somebody speaks to the player, who can only look around.
  bool talking() const { return talk_.talking(); }
  // A scene has taken the player out of the hands of the player for a while, such as a cut scene.
  bool heldByScene() const;
  const std::optional<Conversation>& conversation() const { return talk_.conversation; }
  // The last talk of the biker.
  const std::optional<Interrogation>& interrogation() const { return talk_.interrogation; }
  // The player has put the letters of the secret sentence together, so the biker knows the password of the janitors.
  void tellPassword(bool known) { player_.knowsPassword = known; }
  bool vomiting() const { return player_.vomitFrame.has_value(); }
  // The dead player wants to try again. Returns true if the story goes on in another way.
  bool refusesRetry() { return stepScenesAt(SceneStage::Retry, {}); }
  Fallen fallen() const;
  // The body lies at the same place in the dream.
  void layDown(const Fallen& body) { state_.fallen = body; }
  // Somebody sends the player back to the last checkpoint.
  bool caught() const { return progressOf(state_).sendsBack && !talking(); }
  // A retry begins here.
  bool reachedCheckpoint() const { return state_.checkpoint; }
  // The player has come back to a checkpoint. He gets a moment to hide, and the date does not appear again.
  void forgive();
  // The player sees everything twice.
  std::optional<DizzyView> dizzyView() const { return sceneHold().picture.vision; }
  // How much of the picture fades in one step at the end of the story of this room.
  i32 fadeSpeed() const { return progressOf(state_).fadeSpeed.value_or(5); }
  // Noise covers the view, as on a broken television.
  bool noisy() const { return state_.noisy() || rewinding(); }
  // Fills the view behind the room.
  void appendBackgroundDraws(std::vector<SpriteDraw>& draws, glm::vec2 viewSize) const;

private:
  // Which pictures show the player now. Nothing here draws.
  PlayerPose playerPose() const;
  PlayerPose executionPose() const;
  void addWalk(PlayerPose& pose) const;
  const std::vector<SpriteDraw>& attackFrames() const;
  const std::vector<SpriteDraw>& walkFrames() const;
  MaskPose attackMaskPose() const;
  // How to draw any pose. Nothing here chooses it.
  void appendPose(std::vector<SpriteDraw>& draws, const PlayerPose& pose) const;
  void appendDecorationDraws(std::vector<SpriteDraw>& draws) const;
  // What the player does in this step, after the scenes have taken their part.
  struct Control {
    PlayerInput input;
    // The movement, not longer than one.
    glm::vec2 direction;
    bool locked;
    bool onlyLooks;
    // Somebody spoke when this step began.
    bool listening;
  };
  // The stages of a step, in their order. It repeats the order of the events of the source.
  void stepWorld(const PlayerInput& input);
  // The bullets, the water and the doors.
  void stepGunfire();
  // Returns true when the player is on his way out by car or motorcycle.
  bool stepDeparture();
  // Returns true when a scene has taken the rest of the step.
  bool stepSurroundings(const PlayerInput& input);
  // Whatever goes on without the player, also when he is dead. Returns true when a scene has taken the rest of the step.
  bool stepFixtures(const PlayerInput& input);
  void stepAfterDeath(const PlayerInput& input);
  // The talks and the scenes that lock the player before he moves.
  void stepScenes(const PlayerInput& input);
  Control takeControl(const PlayerInput& requested, bool listening);
  void stepWalk(const Control& control);
  void turnPlayer(const Control& control);
  void stepActions(const Control& control);
  void stepCombat(const PlayerInput& input);
  // Returns true when the press belongs to something in the room.
  bool useRoom(const PlayerInput& input);
  // Returns false when one of them has killed the player.
  bool stepOpponents(const PlayerInput& input);
  // Returns false while a scene has the view, so the player cannot leave.
  bool stepCamera(const Control& control);
  // What all scenes of this room take from the player now. It changes within a step, so ask again after a scene has moved on.
  SceneHold sceneHold() const;
  // The surroundings of the player for his rules.
  Ground ground() const;
  PlayerWorld world();
  SceneFacts sceneFacts() const;
  SceneWorld sceneWorld(const PlayerInput& input);
  // Gives every scene of the room its turn. Returns true when one of them has taken the rest of the step.
  bool stepScenesAt(SceneStage stage, const PlayerInput& input);
  void maskMenuHolds(SceneHold& hold) const;
  void dateHolds(SceneHold& hold) const;
  // The player can look around but not act at the end of a story.
  void storyHolds(SceneHold& hold) const;
  // The biker puts on his helmet.
  void riderHolds(SceneHold& hold) const;
  void carHolds(SceneHold& hold) const;
  // Ends the mission or the stage when everybody is dead.
  void stepOutcome();
  void stepHud();
  void stepMask(const PlayerInput& input);
  bool seesDarkness() const;
  void stepLights();
  bool elevatorsRun() const;
  void stepElevators();
  void appendElevatorDraws(std::vector<SpriteDraw>& draws) const;
  // The player is the biker himself.
  bool riderArmed() const;
  void stepRider(const PlayerInput& input);
  void stepKnives();
  bool bikeReady() const;
  void stepBike();
  void stepBikeRide();
  void stepHelmet();
  void stepBanners();
  void appendRiderDraws(std::vector<SpriteDraw>& draws) const;
  void appendRiderSceneDraws(std::vector<SpriteDraw>& draws) const;
  void appendDanceFloorDraws(std::vector<SpriteDraw>& draws) const;
  bool showsCrosshair() const;
  void appendNoise(std::vector<SpriteDraw>& draws, glm::vec2 viewSize) const;
  // The circles of the spotlights.
  void appendSpots(std::vector<ViewLight>& lights, glm::vec2 viewSize) const;
  std::optional<glm::vec3> panelColor() const;
  bool objectiveDone() const;
  std::string_view hint() const;
  // These stairs do not lead to the next thing to do.
  bool wrongWay(const Stairway& stairs) const;
  void stepParkedCar();
  void stepCarRide();
  void appendCarDraws(std::vector<SpriteDraw>& draws) const;
  void stepBriefcase();
  void pickUpBriefcase();
  void appendBriefcaseDraws(std::vector<SpriteDraw>& draws) const;
  void appendShieldDraws(std::vector<SpriteDraw>& draws) const;

  const Room* room_;
  RoomState state_;
  Player player_;
  PlayerView view_;
  MissionScore score_;
  Hud hud_;
  bool wasClear_ = false;
  std::optional<MaskMenu> menu_;
  Talk talk_;
  usize stairway_ = 0;
  // How dark it is for Oscar. Night falls when he puts on his mask, and a new floor is dark at once.
  f32 gloom_ = 1;
  // The last step came from a touch screen.
  bool touch_ = false;
  bool pad_ = false;
  // The share of the last step that this copy shows.
  f32 viewAmount_ = 1;
  CarState car_;
  f32 arrowPhase_ = 0;
  DateTitle date_;
  static const Settings& defaultSettings();
  const Settings* settings_ = &defaultSettings();
  std::optional<usize> ride_;
  // Of this step.
  std::optional<EnemyHit> blow_;
  std::optional<ScriptedStep> script_;
  // The biker at home, and the frame in which he puts on his helmet.
  bool bareheaded_ = false;
  std::optional<f32> helmetFrame_;
  MountState mount_;
};

}
