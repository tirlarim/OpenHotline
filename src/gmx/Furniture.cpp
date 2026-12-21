#include "Furniture.hpp"
#include <array>
#include <span>

namespace oh::gmx {
namespace {

// The furniture that takes another place than the opaque pixels of its mask, on purpose.
std::span<const CollisionBox> handMadeParts(std::string_view name) {
  // The way behind the bar is between a post and the counter.
  static constexpr std::array bar{CollisionBox{-89, -3, -84, 13}, CollisionBox{-54, -13, 128, 13}};
  // The machine, the pile and the boxes of the janitors stand along two walls, and their manhole lies between them.
  static constexpr std::array equipment{CollisionBox{0, 32, 6, 48}, CollisionBox{0, 48, 36, 96}, CollisionBox{0, 96, 30, 120}, CollisionBox{0, 120, 69, 140},
                                        CollisionBox{69, 132, 120, 140}, CollisionBox{99, 124, 114, 132}, CollisionBox{90, 20, 105, 28}};
  // The front desk is a ring with two gates, and the other one is open at its lower side. The chairs inside them stop nobody.
  static constexpr std::array frontDesk{CollisionBox{-96, -48, 96, -30}, CollisionBox{-96, -30, -79, -17}, CollisionBox{79, -30, 96, -17},
                                        CollisionBox{-96, 11, -79, 31}, CollisionBox{79, 11, 96, 31}, CollisionBox{-96, 31, 96, 48}};
  static constexpr std::array entryDesk{CollisionBox{-63, -16, 62, 1}, CollisionBox{-63, 1, -46, 21}, CollisionBox{45, 1, 62, 21}};
  if (name == "objPoliceFrontDesk") return frontDesk;
  if (name == "objPoliceEntryDesk") return entryDesk;
  if (name == "objShittyBar") return bar;
  if (name == "objManholeEquipment") return equipment;
  return {};
}

}

std::vector<SolidPart> solidParts(const RoomInstance& instance, const Sprite& maskSprite) {
  const auto mask = maskSprite.mask;
  const auto& draw = instance.draw;
  const auto place = [&](CollisionBox part) {
    const auto placed = collisionShape(part, draw.position, draw.rotation, draw.scale);
    return SolidPart{enclosingBox(placed), turned(placed) ? std::optional(placed) : std::nullopt};
  };
  const auto placeAll = [&](std::span<const CollisionBox> boxes) {
    std::vector<SolidPart> parts;
    for (const auto& box : boxes) parts.push_back(place(box));
    return parts;
  };
  if (const auto halves = handMadeParts(instance.name); !halves.empty()) return placeAll(halves);
  // The tables of the bowling alley. The square ones stand at an angle of 45 degrees, where they are almost round, and a box
  // around them would close the ways between them. The others are as large in every direction that they can look in, so the
  // path behind them stays open.
  if (const bool square = instance.name == "objSquareTable"; square || instance.name == "objLaptopTable") {
    const auto reach = square ? glm::vec2(21) : glm::vec2(11, 24);
    const auto low = draw.position - reach;
    const auto high = draw.position + reach;
    return {{{low.x, low.y, high.x, high.y}, std::nullopt}};
  }
  // Nobody walks around the corners of a parked car, and shots hit its turned body, which the room keeps apart.
  if (isCar(instance.name)) return {{place(mask).bounds, std::nullopt}};
  // GameMaker tests the frame that an object shows. One that plays its frames would change its shape at every step.
  if (instance.frameSpeed != 0 && maskSprite.steady) return maskSprite.steady->empty() ? std::vector{place(mask)} : placeAll(*maskSprite.steady);
  if (maskSprite.shapes.empty()) return {place(mask)};
  const auto& shape = maskSprite.shapes[static_cast<usize>(std::max(instance.frame, 0.0F)) % maskSprite.shapes.size()];
  if (shape.empty()) return {place(mask)};
  return placeAll(shape);
}

bool becomesSolid(std::string_view name) { return name == "objSaunaCurtain" || name == "objEnormousFountain"; }

bool isCar(std::string_view name) { return name == "objCopCar" || name == "objBossCar1" || name == "objBossCar2"; }

}
