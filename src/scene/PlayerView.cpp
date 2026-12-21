#include "PlayerView.hpp"
#include "Angles.hpp"
#include "Palette.hpp"
#include "Room.hpp"
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <algorithm>
#include <cmath>
#include <limits>

namespace oh {

glm::mat2 FollowCamera::rotation() const {
  const auto c = gm::cosine(angle);
  const auto s = gm::sine(angle);
  return {c, -s, s, c};
}

glm::vec2 FollowCamera::toView(glm::vec2 position, glm::vec2 viewSize) const {
  return rotation() * (position - center) + viewSize * 0.5F;
}

void FollowCamera::tilt(glm::vec2 offset) {
  angle = glm::length(offset) * std::sin(2 * std::atan2(offset.y, offset.x)) / 160;
}

glm::vec2 roomCenter(const Room& room) {
  return glm::vec2(room.scenery.camera.width, room.scenery.camera.height) * 0.5F;
}

// The source moves the crosshair at once. It jumped out and came back with the view, and each touch of Shift shook it.
void reachFurther(PlayerView& view, f32 reach) {
  // As fast as the camera, so the two movements cancel each other on the screen.
  view.cursorReach = glm::mix(view.cursorReach, reach, 0.1F);
}

// The source forgets that the view leans to the middle of the room. On one side the crosshair did not reach the edge of the
// picture, and on the other side it left the picture.
void leanCursor(PlayerView& view, glm::vec2 lean) { view.cursorLean = glm::mix(view.cursorLean, lean, 0.1F); }

glm::vec2 cursorOffset(const PlayerView& view, glm::vec2 look) {
  // objEffector adds the distance of the mouse from the middle of the screen to the player, not to the view.
  // The crosshair therefore runs along with him, and neither the lag nor the tilt of the camera changes the aim.
  return look * view.cursorReach + view.cursorLean;
}

// Whoever the scenes add to the enemies.
std::vector<std::optional<glm::vec2>> sceneTargets(const RoomState& state) {
  std::vector<std::optional<glm::vec2>> targets;
  for (const auto& scene : state.scenes) targets.append_range(scene->targets());
  return targets;
}

std::optional<glm::vec2> targetPlace(const RoomState& state, usize index) {
  if (index < state.enemies.size()) return state.enemies[index].position;
  const auto others = sceneTargets(state);
  index -= state.enemies.size();
  return index < others.size() ? others[index] : std::nullopt;
}

std::optional<glm::vec2> lockedPlace(const Player& player, const RoomState& state) {
  return player.lock ? targetPlace(state, *player.lock) : std::nullopt;
}

std::optional<usize> assistTarget(const Player& player, const PlayerView& view, const Room& room, const RoomState& state) {
  // A gun reaches everybody in the view. Hands and a thrown weapon need him nearer.
  const f32 range = isGun(player.inventory.weapon) ? 320.0F : 160.0F;
  const auto ahead = directionVector(player.facing);
  std::optional<usize> best;
  f32 least = std::numeric_limits<f32>::infinity();
  const auto consider = [&](usize index, glm::vec2 place) {
    const auto offset = place - player.position;
    const auto distance = glm::length(offset);
    if (distance > range || !combatLineClear(room, state, player.position, place)) return;
    // Half a pixel for each degree that he has to turn. The target of the last step is ahead by a fifth, so the aim
    // does not jump between two enemies at the same distance.
    const auto turn = distance > 0 ? glm::degrees(std::acos(std::clamp(glm::dot(offset / distance, ahead), -1.0F, 1.0F))) : 0.0F;
    auto cost = distance + 0.5F * turn;
    if (view.assist == index) cost *= 0.8F;
    if (cost >= least) return;
    best = index;
    least = cost;
  };
  for (usize index = 0; index < state.enemies.size(); ++index) {
    if (lockTarget(state.enemies[index])) consider(index, state.enemies[index].position);
  }
  const auto others = sceneTargets(state);
  for (usize index = 0; index < others.size(); ++index) {
    if (others[index]) consider(state.enemies.size() + index, *others[index]);
  }
  return best;
}

std::optional<glm::vec2> aimOffset(const Player& player, const PlayerView& view, const RoomState& state, std::optional<glm::vec2> look) {
  if (const auto target = lockedPlace(player, state)) return *target - player.position;
  return look ? std::optional(cursorOffset(view, *look)) : std::nullopt;
}

void turnTo(Player& player, glm::vec2 aim) {
  if (glm::length(aim) <= 0.5F) return;
  const auto target = directionOf(aim);
  // The body slows every turn.
  player.facing = player.shield ? player.facing + std::clamp(std::remainder(target - player.facing, 360.0F), -6.0F, 6.0F) : target;
}

void stepLock(Player& player, const PlayerView& view, const Room& room, RoomState& state, const PlayerInput& input) {
  if (player.lock && !(*player.lock < state.enemies.size() ? lockTarget(state.enemies[*player.lock]) : lockedPlace(player, state).has_value())) {
    player.lock.reset();
    state.sounds.push_back(Sound::Release);
  }
  if ((!input.lockPressed && !input.tap) || player.shield) return;
  // The player's mask at twice its size makes it easy to catch somebody. The closest enemy in it counts.
  const auto under = [&](glm::vec2 cursor) {
    std::optional<usize> found;
    const auto reach = collisionShape(room.playerMask, cursor, 0, glm::vec2(2));
    f32 nearest = std::numeric_limits<f32>::infinity();
    for (usize index = 0; index < state.enemies.size(); ++index) {
      const auto& enemy = state.enemies[index];
      if (!lockTarget(enemy)) continue;
      const auto distance = glm::distance(enemy.position, cursor);
      const auto& mask = room.enemyAssets.art(enemy.sprite()).mask;
      if (distance >= nearest || !overlaps(reach, collisionShape(mask, enemy.position, enemy.direction, {1, enemy.scaleY}))) continue;
      found = index;
      nearest = distance;
    }
    const auto others = sceneTargets(state);
    for (usize index = 0; index < others.size(); ++index) {
      const auto& target = others[index];
      if (!target || glm::distance(*target, cursor) >= nearest || !overlaps(reach, collisionShape(room.playerMask, *target))) continue;
      found = state.enemies.size() + index;
      nearest = glm::distance(*target, cursor);
    }
    return found;
  };
  if (input.tap) {
    // A finger points at the picture, and the view lags behind the player and leans. So the place comes from the camera,
    // not from him. Fingers tap all the time, and a tap beside everybody changes nothing.
    const auto found = under(view.camera.center + glm::transpose(view.camera.rotation()) * *input.tap);
    if (!found) return;
    const bool same = player.lock == found;
    player.lock = same ? std::nullopt : found;
    state.sounds.push_back(same ? Sound::Release : Sound::Lock);
    return;
  }
  if (player.lock) {
    player.lock.reset();
    state.sounds.push_back(Sound::Release);
    return;
  }
  if (!input.look) return;
  player.lock = under(player.position + cursorOffset(view, *input.look));
  if (player.lock) state.sounds.push_back(Sound::Lock);
}

void follow(PlayerView& view, const Room& room, glm::vec2 place, f32 ease) {
  view.camera.center = glm::mix(view.camera.center, place, ease);
  view.camera.tilt(place - roomCenter(room));
}

void restAt(PlayerView& view, const Room& room, glm::vec2 place) {
  const auto offset = place - roomCenter(room);
  view.camera.center = glm::mix(view.camera.center, place - offset * 0.2F, 0.1F);
  leanCursor(view, offset * -0.2F);
  view.camera.tilt(offset);
}

// objPlayerMouseHouse pans to the visible train or to the speaker, with an 88-pixel horizontal framing offset.
void frameSubject(PlayerView& view, const Room& room, glm::vec2 subject) {
  constexpr glm::vec2 panel{88, 0};
  const auto offset = subject - (roomCenter(room) - panel);
  leanCursor(view, {0, 0});
  view.camera.center = glm::mix(view.camera.center, subject - offset * 0.2F + panel, 0.1F);
  view.camera.tilt(offset);
}

void holdAt(PlayerView& view, const Room& room, glm::vec2 place) {
  const auto offset = place - roomCenter(room);
  view.cursorLean = offset * -0.2F;
  view.camera.center = place + view.cursorLean;
  view.camera.tilt(offset);
}

void lookAhead(PlayerView& view, const Room& room, glm::vec2 place, glm::vec2 ahead) {
  leanCursor(view, {0, 0});
  view.camera.center = glm::mix(view.camera.center, place + ahead, 0.1F);
  view.camera.tilt(place - roomCenter(room));
}

}
