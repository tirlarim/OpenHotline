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

class WalkSession {
public:
  WalkSession(const WalkRoom& room, glm::vec2 spawn, std::vector<DoorState> doors = {});

  void step(const WalkInput& input);
  const RoomExit* nearbyExit() const;

  glm::vec2 position() const { return position_; }
  float facing() const { return facing_; }
  float strideDirection() const { return strideDirection_; }
  std::size_t bodyFrame() const;
  std::size_t legsFrame() const;
  const FollowCamera& camera() const { return camera_; }
  const std::vector<DoorState>& doors() const { return doors_; }

private:
  float sweep(float distance, bool horizontal) const;
  bool placeFree(glm::vec2 position) const;
  void moveAxis(bool horizontal, float walkSpeed);

  const WalkRoom* room_;
  std::vector<DoorState> doors_;
  glm::vec2 position_;
  glm::vec2 velocity_{0, 0};
  FollowCamera camera_;
  float facing_ = 0;
  float strideDirection_ = 0;
  float stride_ = 0;
};

}
