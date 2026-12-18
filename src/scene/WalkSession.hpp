#pragma once

#include "WalkRoom.hpp"
#include "Results.hpp"

namespace openhotline {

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
};

struct FollowCamera {
  glm::vec2 center;
  float angle = 0;
};

class WalkSession {
public:
  WalkSession(const WalkRoom& room, glm::vec2 spawn, std::optional<WalkRoomState> saved = std::nullopt,
              PlayerInventory inventory = {}, float facing = 0, MissionScore score = {});

  void step(const WalkInput& input);
  bool carReady() const;
  const CarState& car() const { return car_; }
  std::size_t remainingEnemies() const;
  bool stairsOpen() const;
  bool stairsContact() const;
  void stepStairs();
  void startTrain();
  bool depositingBriefcase() const { return state_.alley && state_.alley->depositing(); }
  bool alleyCleared() const { return state_.alley && remainingEnemies() == 0; }
  void appendRoomDraws(std::vector<SpriteDraw>& draws, bool leaving) const;

  glm::vec2 position() const { return position_; }
  float facing() const { return facing_; }
  const FollowCamera& camera() const { return camera_; }
  const WalkRoomState& state() const { return state_; }
  const MissionScore& score() const { return score_; }
  const std::vector<DoorState>& doors() const { return state_.doors; }
  bool dead() const { return death_.has_value(); }
  bool invulnerable() const { return invulnerable_; }
  void setInvulnerable(bool value) { invulnerable_ = value; }
  PlayerInventory inventory() const { return inventory_; }
  int reload() const { return reload_; }
  bool attacking() const { return attacking_; }
  bool executing() const { return execution_.has_value(); }
  void appendPlayerDraws(std::vector<SpriteDraw>& draws) const;
  void appendEnemyDraws(std::vector<SpriteDraw>& draws) const;

private:
  void stepWorld(const WalkInput& input);
  const CollisionBox* blockedStairs() const;
  float sweep(float distance, bool horizontal) const;
  bool placeFree(glm::vec2 position) const;
  void moveAxis(bool horizontal, float walkSpeed);
  void die(const EnemyHit& hit);
  void stepDead();
  void stepCombat(const WalkInput& input);
  void changeWeapon(bool drop);
  void stepParkedCar();
  void stepCarRide();
  void appendCarDraws(std::vector<SpriteDraw>& draws) const;
  void stepBriefcase();
  void stepTrain();
  void updateTrain();
  void appendTrainDraws(std::vector<SpriteDraw>& draws) const;
  void pickUpBriefcase();
  void appendBriefcaseDraws(std::vector<SpriteDraw>& draws) const;
  bool tryDepositBriefcase();
  void appendDumpsterDraws(std::vector<SpriteDraw>& draws) const;
  void stepExecution(bool attackPressed);
  void startExecution();

  struct Execution {
    std::size_t target;
    float frame;
    float hurt = 0;
    int targetHurt = 0;
    int punches = 0;
    glm::vec2 previousPosition;
  };

  struct Death {
    std::size_t sprite;
    std::size_t frame;
    float direction;
    float speed;
    float scaleY;
  };

  const WalkRoom* room_;
  WalkRoomState state_;
  MissionScore score_;
  glm::vec2 position_;
  glm::vec2 velocity_{0, 0};
  FollowCamera camera_;
  CarState car_;
  float facing_ = 0;
  float strideDirection_ = 0;
  float stride_ = 0;
  float arrowPhase_ = 0;
  std::optional<Death> death_;
  bool invulnerable_ = false;
  PlayerInventory inventory_;
  int reload_ = 0;
  bool attacking_ = false;
  float attackFrame_ = 0;
  float scaleY_ = 1;
  int secondaryHold_ = 0;
  std::optional<Execution> execution_;
};

enum class DoorTrial { EnemyPush, PlayerSlam };

WalkSession makeDoorTrial(const WalkRoom& room, std::size_t doorIndex, DoorTrial trial);

enum class AiTrial { WallChase, MeleeAttack, ReturnToPost, LostTarget };

WalkSession makeAiTrial(const WalkRoom& room, AiTrial trial);

enum class CombatTrial { Strike, Execution, Pickup, Throw };
WalkSession makeCombatTrial(const WalkRoom& room, CombatTrial trial, WeaponKind weapon);

}
