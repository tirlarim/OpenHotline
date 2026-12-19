#include "CreateEvents.hpp"

#include <cmath>

namespace openhotline::gmx {

CreateLook createLook(std::string_view object, std::mt19937& random) {
  // GML random(n) returns a real number below n.
  const auto below = [&](f32 limit) { return std::uniform_real_distribution<f32>(0, limit)(random); };
  const auto pick = [&](f32 count) { return std::floor(below(count)); };
  if (object == "objBurningTrashcan") {
    const auto frame = below(10);
    return {.frame = frame, .frameSpeed = 0.17F + below(0.06F)};
  }
  if (object == "objTrashcan") return {.frame = 1 + pick(4)};
  if (object == "objTrashbag") {
    const auto rotation = below(360);
    const auto frame = pick(3);
    // Flies circle over every third bag.
    if (std::round(below(3)) == 2) return {.sprite = "sprOpenTrashbag", .frame = frame, .frameSpeed = 0.25F, .rotation = rotation};
    return {.frame = frame, .rotation = rotation};
  }
  if (object == "objPizza") {
    const auto rotation = below(360);
    return {.frame = pick(5), .rotation = rotation};
  }
  if (object == "objClotheslineH" || object == "objClotheslineV") {
    const auto frame = pick(9);
    const bool second = below(2) < 1;
    if (object == "objClotheslineH") return {.sprite = second ? "sprClotheslineH2" : "sprClotheslineH1", .frame = frame, .frameSpeed = 0.1F};
    return {.sprite = second ? "sprClotheslineV2" : "sprClotheslineV1", .frame = frame, .frameSpeed = 0.1F};
  }
  if (object == "objToilet" || object == "objSubwayBench" || object == "objSubwayBenchV") return {.frame = pick(3)};
  if (object == "objHomelessBed") return {.rotation = -5 + below(10)};
  return {};
}

std::optional<glm::vec2> shadowOffset(std::string_view object) {
  if (object == "objClotheslineH" || object == "objClotheslineV" || object == "objUrinalV") return glm::vec2(2, 3);
  if (object == "objWallSoftH") return glm::vec2(0, 3);
  if (object == "objWallSoftV") return glm::vec2(3, 0);
  return std::nullopt;
}

}
