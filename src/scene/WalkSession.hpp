#pragma once

#include "WalkRoom.hpp"

namespace openhotline {

struct WalkInput {
  glm::vec2 movement{0, 0};
  std::optional<glm::vec2> look;
  bool lookFurther = false;
};

struct FollowCamera {
  glm::vec2 center;
  float angle = 0;
};

struct WalkRoomState {
  std::vector<DoorState> doors;
  std::vector<EnemyState> enemies;
  std::vector<WeaponDrop> weapons;
  std::mt19937 random{0x4d657472U};
};

class WalkSession {
public:
  WalkSession(const WalkRoom& room, glm::vec2 spawn, std::optional<WalkRoomState> saved = std::nullopt);

  void step(const WalkInput& input);
  const RoomExit* nearbyExit() const;

  glm::vec2 position() const { return position_; }
  float facing() const { return facing_; }
  float strideDirection() const { return strideDirection_; }
  std::size_t bodyFrame() const;
  std::size_t legsFrame() const;
  const FollowCamera& camera() const { return camera_; }
  const WalkRoomState& state() const { return state_; }
  const std::vector<DoorState>& doors() const { return state_.doors; }
  bool dead() const { return death_.has_value(); }
  bool invulnerable() const { return invulnerable_; }
  void setInvulnerable(bool value) { invulnerable_ = value; }
  void appendEnemyDraws(std::vector<SpriteDraw>& draws) const;

private:
  float sweep(float distance, bool horizontal) const;
  bool placeFree(glm::vec2 position) const;
  void moveAxis(bool horizontal, float walkSpeed);
  void die(const EnemyHit& hit);
  void stepDead();

  struct Death {
    std::size_t sprite;
    std::size_t frame;
    float direction;
    float speed;
    float scaleY;
  };

  const WalkRoom* room_;
  WalkRoomState state_;
  glm::vec2 position_;
  glm::vec2 velocity_{0, 0};
  FollowCamera camera_;
  float facing_ = 0;
  float strideDirection_ = 0;
  float stride_ = 0;
  std::optional<Death> death_;
  bool invulnerable_ = false;
};

enum class DoorTrial { EnemyPush, PlayerSlam };

WalkSession makeDoorTrial(const WalkRoom& room, std::size_t doorIndex, DoorTrial trial);

enum class AiTrial { WallChase, MeleeAttack, ReturnToPost, LostTarget };

WalkSession makeAiTrial(const WalkRoom& room, AiTrial trial);

}
