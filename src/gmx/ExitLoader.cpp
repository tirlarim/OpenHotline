#include "ExitLoader.hpp"
#include "errors/RuntimeError.hpp"
#include <glm/trigonometric.hpp>
#include <cmath>
#include <utility>

namespace oh::gmx {
namespace {

bool placeStairs(RoomInstance& instance, const RoomDraft& draft) {
  if (instance.name != "objTransitioner" && instance.name != "objTeleporter") return false;
  const auto* stairs = instance.placement.stair_direction();
  // Stairs of a room without gameplay rules lead nowhere.
  if (!stairs) return true;
  const glm::vec2 direction{stairs->x(), stairs->y()};
  auto destination = destinationPath(draft.directory, instance.placement);
  if (std::abs(direction.x) + std::abs(direction.y) != 1 || destination.empty()) {
    throw RuntimeError("Invalid stair direction or destination");
  }
  const auto arrival = instance.draw.position - direction * 22.0F;
  const auto* shift = instance.placement.stair_shift();
  // The frames of the arrow point right, up, left and down.
  draft.resources.setSprite(instance.draw, "sprGoArrow", direction.x > 0 ? 0 : direction.y < 0 ? 1 : direction.x < 0 ? 2 : 3);
  auto& stairway = draft.room.stairs.emplace_back(std::move(destination), arrival, direction, draft.resources.sprite(instance.mask).mask,
                                                  shift ? glm::vec2(shift->x(), shift->y()) : glm::vec2(0), instance.draw, draft.resources.animation("sprArrowGray", instance.draw.depth));
  for (auto& frame : stairway.usedArrow) {
    frame.position = instance.draw.position;
    frame.rotation = direction.x != 0 ? direction.x * 90 : direction.y > 0 ? 0 : 180;
  }
  return true;
}

bool placeElevator(const RoomInstance& instance, const RoomDraft& draft) {
  if (instance.name != "objElevator" && instance.name != "objHospitalElevator") return false;
  const auto& draw = instance.draw;
  const auto* shift = instance.placement.stair_shift();
  auto destination = destinationPath(draft.directory, instance.placement);
  // The last elevators of the hospital and of the game only let the player out.
  if (!shift && !destination.empty()) throw RuntimeError("An elevator needs a shift");
  const auto part = [&](CollisionBox box) { return placedMask(box, draw); };
  Elevator elevator{.floor = draft.placed(instance, "sprElevatorFloor", draw.depth).front(), .cabin = draft.placed(instance, instance.sprite, draw.depth),
                    .inside = part(draft.resources.sprite("sprElevatorFloor").mask), .gate = part({-32, -32, 40, -26}),
                    .destination = std::move(destination), .shift = shift ? glm::vec2(shift->x(), shift->y()) : glm::vec2(0),
                    .arrow = draft.resources.animation("sprArrow", draw.depth).front()};
  elevator.arrow.position = draw.position;
  elevator.arrow.rotation = draw.rotation;
  // sprElevator has a thin wall around the floor, with the door in the middle of its upper side.
  for (const auto& wall : {part({-40, -32, -32, 40}), part({40, -32, 48, 40}), part({-40, 33, 48, 40}), elevator.gate}) draft.room.obstacles.push_back(wall);
  draft.room.elevators.push_back(std::move(elevator));
  return true;
}

bool placeCar(const RoomInstance& instance, const RoomDraft& draft) {
  if (instance.name != "objPlayerCarEnter") return false;
  if (draft.room.car) throw RuntimeError("The Metro walk-through supports one car per room");
  const auto& draw = instance.draw;
  const auto& bottomObject = draft.resources.object("objCarBottom");
  auto bottom = draw;
  bottom.depth = bottomObject.depth;
  draft.resources.addDepth(bottom.depth);
  draft.resources.setSprite(bottom, bottomObject.sprite, 0);
  auto frames = draft.resources.animation(instance.sprite, draw.depth);
  if (frames.size() != 13) throw RuntimeError("Missing GMX car frames");
  for (auto& frame : frames) {
    frame.position = draw.position;
    frame.rotation = draw.rotation;
    frame.scale = draw.scale;
    frame.color = draw.color;
  }
  auto destination = destinationPath(draft.directory, instance.placement);
  if (destination.empty() && draft.room.id != RoomId::Other) throw RuntimeError("A car needs a destination");
  const auto radians = glm::radians(draw.rotation);
  const glm::vec2 boardingDirection{std::round(std::sin(radians)), std::round(std::cos(radians))};
  draft.room.car = Car{std::move(bottom), std::move(frames), placedMask(draft.resources.sprite(instance.sprite).mask, draw),
                       std::move(destination), boardingDirection};
  // sprCarMask leaves out the place of the open door.
  constexpr CollisionBox doorway{-7, -23, 20, 16};
  const CollisionBox whole = draft.resources.sprite(instance.mask).mask;
  draft.room.car->doorway = placedMask(doorway, draw);
  for (const auto& part : {CollisionBox{whole.left, whole.top, doorway.left, whole.bottom}, CollisionBox{doorway.right, whole.top, whole.right, whole.bottom},
                           CollisionBox{doorway.left, doorway.bottom, doorway.right, whole.bottom}, doorway}) {
    draft.room.obstacles.push_back(placedMask(part, draw));
    draft.room.lowObstacles.push_back(placedMask(part, draw));
    draft.addCarBody(part, draw);
  }
  return true;
}

bool placeMotorcycle(const RoomInstance& instance, const RoomDraft& draft) {
  if (!withBiker(draft.room.id) || instance.name != "objMCBike") return false;
  const auto& draw = instance.draw;
  auto destination = destinationPath(draft.directory, instance.placement);
  if (destination.empty()) throw RuntimeError("A motorcycle needs a destination");
  draft.room.bike = Bike{draft.placed(instance, instance.sprite, draw.depth).front(), draft.resources.animation("sprMCGetOnBike", draw.depth), draft.maskBounds(instance), std::move(destination)};
  draft.room.obstacles.push_back(draft.room.bike->bounds);
  draft.room.lowObstacles.push_back(draft.room.bike->bounds);
  return true;
}

}

bool placeExit(RoomInstance& instance, const RoomDraft& draft) {
  return placeStairs(instance, draft) || placeElevator(instance, draft) || placeCar(instance, draft) || placeMotorcycle(instance, draft);
}

}
