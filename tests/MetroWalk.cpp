#include "scene/WalkSession.hpp"

#include <glm/geometric.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <stdexcept>

namespace {

using namespace openhotline;

void require(bool result, const char* message) {
  if (!result) throw std::runtime_error(message);
}

void walk(WalkSession& player, glm::vec2 direction, int steps) {
  for (int i = 0; i < steps; ++i) player.step({direction});
}

bool overlaps(const WalkRoom& room, glm::vec2 player) {
  const auto& mask = room.playerMask;
  for (const auto& solid : room.obstacles) {
    if (player.x + mask.left < solid.right && player.x + mask.right > solid.left &&
        player.y + mask.top < solid.bottom && player.y + mask.bottom > solid.top) return true;
  }
  return false;
}

std::size_t doorAt(const WalkRoom& room, glm::vec2 hinge) {
  for (std::size_t index = 0; index < room.doors.size(); ++index) {
    if (room.doors[index].draw.position == hinge) return index;
  }
  throw std::runtime_error("Missing GMX door at its Create event position");
}

void checkSwing(const DoorDefinition& door, CollisionBox playerMask,
                glm::vec2 contact, float expectedSpeed) {
  DoorState state;
  state.contactPlayer(door, contact, playerMask);
  require(state.swingSpeed == expectedSpeed, "Door collision selects the wrong swing direction");
  state.step(door, {});
  require(state.angle == expectedSpeed, "Door does not rotate by its GMX swing speed");
  const auto decay = std::copysign(0.25F, expectedSpeed);
  require(state.swingSpeed == expectedSpeed - decay, "Door has incorrect angular damping");
  for (int frame = 1; frame < static_cast<int>(std::abs(expectedSpeed) * 4); ++frame) state.step(door, {});
  const auto steps = std::abs(expectedSpeed) * 4;
  const auto finalAngle = std::copysign(steps * (std::abs(expectedSpeed) + 0.25F) / 2, expectedSpeed);
  require(state.swingSpeed == 0 && state.angle == finalAngle, "Door did not settle at its GMX resting angle");
}

void checkOpenDoors(const WalkRoom& room) {
  require(room.doors.size() == 3, "The entrance should have three doors");
  require(std::ranges::none_of(room.doors, [](const auto& door) { return door.solid; }),
          "The entrance doors should be non-solid");

  const auto first = doorAt(room, {288, 357});
  const auto bathroom = doorAt(room, {256, 197});
  const auto stall = doorAt(room, {309, 96});
  const auto& horizontal = room.doors[bathroom];
  const auto& vertical = room.doors[stall];

  checkSwing(horizontal, room.playerMask, {272, 205}, 7);
  checkSwing(horizontal, room.playerMask, {272, 189}, -7);
  checkSwing(vertical, room.playerMask, {301, 112}, 8);
  checkSwing(vertical, room.playerMask, {317, 112}, -8);

  // A rotated rectangle must leave the empty corner of its enclosing AABB free.
  DoorState rotated{45, 0};
  rotated.contactPlayer(horizontal, {280, 195}, room.playerMask);
  require(rotated.swingSpeed == 0, "Door collision used its enclosing AABB");
  rotated.contactPlayer(horizontal, {270, 182}, room.playerMask);
  require(rotated.swingSpeed != 0, "Door collision missed its rotated leaf");

  // Both bounce branches and the near-closed snap in the GMX Step event.
  DoorState limit{134, 7};
  limit.step(horizontal, {});
  require(limit.angle == 135 && limit.swingSpeed == -6.75F, "Door failed to rebound from +135 degrees");
  limit = {-134, -7};
  limit.step(horizontal, {});
  require(limit.angle == -135 && limit.swingSpeed == 6.75F, "Door failed to rebound from -135 degrees");
  const std::array furniture{CollisionBox{284, 192, 290, 195}};
  DoorState rebound{0, 7};
  rebound.step(horizontal, furniture);
  require(rebound.angle == 0 && rebound.swingSpeed == -3.25F, "Door failed to rebound from furniture");
  rebound.step(horizontal, {});
  require(rebound.angle == 0 && rebound.swingSpeed == 0, "Door did not snap closed near its resting angle");

  WalkSession fromOutside(room, {304, 395});
  walk(fromOutside, {0, -1}, 28);
  require(fromOutside.position().y < 340 && fromOutside.doors()[first].angle > 0,
          "The player did not open the entrance door and pass through it");
  WalkSession fromInside(room, {304, 320});
  walk(fromInside, {0, 1}, 28);
  require(fromInside.position().y > 375 && fromInside.doors()[first].angle < 0,
          "The entrance door did not swing when approached from the other side");

  WalkSession nearJamb(room, {291, 395});
  walk(nearJamb, {0, -1}, 40);
  require(nearJamb.position().x > 295 && nearJamb.position().y < 340,
          "The player could not slide around the door jamb");
  require(!overlaps(room, nearJamb.position()), "The player slid into a solid wall");

  WalkSession throughStall(room, {280, 112});
  walk(throughStall, {1, 0}, 20);
  require(throughStall.position().x > 315 && throughStall.doors()[stall].angle > 0,
          "The vertical door did not open when the player walked through it");

  require(room.persistent, "The entrance GMX room should be persistent");
  WalkSession restored(room, room.spawn, fromOutside.doors());
  require(restored.doors()[first].angle == fromOutside.doors()[first].angle &&
          restored.doors()[first].swingSpeed == fromOutside.doors()[first].swingSpeed,
          "Door state was lost on returning to the room");
}

void checkLockedDoor(const WalkRoom& room, glm::vec2 hinge, glm::vec2 spawn, glm::vec2 direction,
                     glm::vec2 expectedPosition) {
  const auto index = doorAt(room, hinge);
  require(room.doors[index].solid, "The door solid=1 creation override was ignored");
  require(!overlaps(room, spawn), "Locked-door test starts inside a solid");
  WalkSession player(room, spawn);
  walk(player, direction, 60);
  require(glm::distance(player.position(), expectedPosition) < 0.01F, "The player passed through a locked door");
  require(player.doors()[index].angle == room.doors[index].draw.rotation && player.doors()[index].swingSpeed == 0,
          "A locked door swung when contacted");
}

}

int main(int argc, char* argv[]) try {
  if (argc != 2) return 1;
  const std::filesystem::path directory(argv[1]);
  const auto entrancePath = directory / "rmTrainstationEntrance.room.gmx";
  if (!std::filesystem::is_regular_file(entrancePath)) return 77;

  const auto entrance = loadWalkRoom(entrancePath);
  checkOpenDoors(entrance);
  require(entrance.view.width == 480 && entrance.view.height == 270, "Incorrect GMX walk camera size");
  require(!overlaps(entrance, entrance.spawn), "Entrance spawn intersects a solid");
  WalkSession player(entrance, entrance.spawn);
  require(player.nearbyExit() && player.nearbyExit()->destination.filename() == "rmAlley.room.gmx",
          "The car does not lead to the alley");

  walk(player, {-1, 0}, 5);
  walk(player, {0, -1}, 110);
  require(std::abs(player.position().y - 208) < 0.01F, "The player crossed the station wall or missed the door");
  require(!overlaps(entrance, player.position()), "The player intersects the station wall");
  const auto before = player.position().x;
  walk(player, {1, -1}, 41);
  require(player.position().x > before + 55, "The player did not slide along the wall");
  require(player.position().y < 198, "The player could not round the corner to the stairs");
  const auto* stairs = player.nearbyExit();
  require(stairs && stairs->destination.filename() == "rmTrainstationDownstairs.room.gmx",
          "The entrance stairs do not reach the lower floor");

  const auto downstairs = loadWalkRoom(stairs->destination);
  require(downstairs.doors.size() == 3, "Incorrect number of downstairs doors");
  require(std::ranges::all_of(downstairs.doors, [](const auto& door) { return door.solid; }),
          "The downstairs door solid overrides were lost");
  checkLockedDoor(downstairs, {485, 128}, {456, 144}, {1, 0}, {475, 144});
  checkLockedDoor(downstairs, {485, 128}, {512, 144}, {-1, 0}, {495, 144});
  const auto landing = downstairs.arrivalFrom(entrancePath);
  require(!overlaps(downstairs, landing), "The lower-floor landing intersects a solid");
  WalkSession lowerPlayer(downstairs, landing);
  require(lowerPlayer.nearbyExit() && lowerPlayer.nearbyExit()->destination.filename() == entrancePath.filename(),
          "The lower-floor stairs do not return to the entrance");

  const auto alleyPath = directory / "rmAlley.room.gmx";
  const auto alley = loadWalkRoom(alleyPath);
  require(alley.doors.size() == 3, "Incorrect number of alley doors");
  require(std::ranges::all_of(alley.doors, [](const auto& door) { return door.solid; }),
          "The alley door solid overrides were lost");
  checkLockedDoor(alley, {128, 261}, {144, 284}, {0, -1}, {144, 271});
  checkLockedDoor(alley, {128, 261}, {144, 237}, {0, 1}, {144, 251});
  require(!overlaps(alley, alley.arrivalFrom(entrancePath)), "Alley arrival intersects a solid");
  require(!overlaps(entrance, entrance.arrivalFrom(alleyPath)), "Station arrival intersects a solid");
  for (int i = 0; i < 100; ++i) player.step({{0, 0}, glm::vec2(80, 0)});
  const auto target = player.position() + 24.0F * glm::normalize(glm::vec2(80, 0));
  require(glm::distance(player.camera().center, target) < 2.0F, "The camera did not settle near its look-ahead target");
  const auto follow = player.camera().center;
  for (int i = 0; i < 100; ++i) player.step({{0, 0}, glm::vec2(80, 0), true});
  require(player.camera().center.x > follow.x + 45, "Shift did not extend the camera look-ahead");
  return 0;
} catch (const std::exception& error) {
  std::fprintf(stderr, "%s\n", error.what());
  return 1;
}
