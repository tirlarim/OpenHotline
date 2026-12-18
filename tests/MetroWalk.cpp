#include "scene/WalkSession.hpp"

#include <glm/geometric.hpp>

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

}

int main(int argc, char* argv[]) try {
  if (argc != 2) return 1;
  const std::filesystem::path directory(argv[1]);
  const auto entrancePath = directory / "rmTrainstationEntrance.room.gmx";
  if (!std::filesystem::is_regular_file(entrancePath)) return 77;

  const auto entrance = loadWalkRoom(entrancePath);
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
  const auto landing = downstairs.arrivalFrom(entrancePath);
  require(!overlaps(downstairs, landing), "The lower-floor landing intersects a solid");
  WalkSession lowerPlayer(downstairs, landing);
  require(lowerPlayer.nearbyExit() && lowerPlayer.nearbyExit()->destination.filename() == entrancePath.filename(),
          "The lower-floor stairs do not return to the entrance");

  const auto alleyPath = directory / "rmAlley.room.gmx";
  const auto alley = loadWalkRoom(alleyPath);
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
