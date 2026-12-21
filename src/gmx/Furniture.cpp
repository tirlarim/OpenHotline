#include "Furniture.hpp"
#include <array>
#include <span>

namespace oh::gmx {
namespace {

// These couches and desks go around a corner, and people stand between their parts. Their square mask would cover that place.
std::span<const CollisionBox> cornerCouch(std::string_view name) {
  static constexpr std::array office{CollisionBox{-32, -32, -8, 32}, CollisionBox{-8, 8, 32, 32}};
  static constexpr std::array black{CollisionBox{-32, -32, 32, -13}, CollisionBox{-32, -32, -13, 32}};
  static constexpr std::array pink{CollisionBox{-32, -32, 32, -13}, CollisionBox{13, -32, 32, 32}};
  // The way behind the bar is between a post and the counter.
  static constexpr std::array bar{CollisionBox{-89, -3, -84, 13}, CollisionBox{-54, -13, 128, 13}};
  // The leather couch of the houses of the mob has a short end at its lower side.
  static constexpr std::array leather{CollisionBox{-24, -32, 0, 32}, CollisionBox{0, 8, 15, 32}};
  static constexpr std::array suite{CollisionBox{-26, -40, -2, 41}, CollisionBox{-2, 19, 25, 41}};
  // The machine, the pile and the boxes of the janitors stand along two walls, and their manhole lies between them.
  static constexpr std::array equipment{CollisionBox{0, 32, 6, 48}, CollisionBox{0, 48, 36, 96}, CollisionBox{0, 96, 30, 120}, CollisionBox{0, 120, 69, 140},
                                        CollisionBox{69, 132, 120, 140}, CollisionBox{99, 124, 114, 132}, CollisionBox{90, 20, 105, 28}};
  // The front desk is a ring with two gates, and the other one is open at its lower side.
  static constexpr std::array frontDesk{CollisionBox{-96, -48, 96, -30}, CollisionBox{-96, -30, -79, -17}, CollisionBox{79, -30, 96, -17},
                                        CollisionBox{-96, 11, -79, 31}, CollisionBox{79, 11, 96, 31}, CollisionBox{-96, 31, 96, 48}};
  static constexpr std::array entryDesk{CollisionBox{-63, -16, 62, 1}, CollisionBox{-63, 1, -46, 21}, CollisionBox{45, 1, 62, 21}};
  if (name == "objPoliceFrontDesk") return frontDesk;
  if (name == "objPoliceEntryDesk") return entryDesk;
  if (name == "objAndersCouch" || name == "objOldCouch") return office;
  if (name == "objHotelSuiteSofa") return suite;
  if (name == "objLeatherCouch") return leather;
  if (name == "objShittyBar") return bar;
  if (name == "objManholeEquipment") return equipment;
  if (name == "objKaraokeCouchBlack") return black;
  if (name == "objKaraokeCouchPink") return pink;
  return {};
}

}

std::vector<CollisionBox> solidParts(const RoomInstance& instance, const CollisionBox& bounds) {
  if (const auto halves = cornerCouch(instance.name); !halves.empty()) {
    std::vector<CollisionBox> parts;
    for (const auto& half : halves) parts.push_back(placedMask(half, instance.draw));
    return parts;
  }
  // The tables of the bowling alley. The square ones stand at an angle of 45 degrees, where they are almost round, and a box
  // around them would close the ways between them. The others are as large in every direction that they can look in, so the
  // path behind them stays open.
  if (const bool square = instance.name == "objSquareTable"; square || instance.name == "objLaptopTable") {
    const auto reach = square ? glm::vec2(21) : glm::vec2(11, 24);
    const auto low = instance.draw.position - reach;
    const auto high = instance.draw.position + reach;
    return {{low.x, low.y, high.x, high.y}};
  }
  return {bounds};
}

bool becomesSolid(std::string_view name) { return name == "objSaunaCurtain" || name == "objEnormousFountain"; }

bool isCar(std::string_view name) { return name == "objCopCar" || name == "objBossCar1" || name == "objBossCar2"; }

}
