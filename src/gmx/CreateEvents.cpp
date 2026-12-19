#include "CreateEvents.hpp"

#include <cmath>

namespace openhotline::gmx {

CreateLook createLook(std::string_view object, glm::vec2 position, std::mt19937& random) {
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
  if (object == "objWindowV" && position.x < 0.5F) return {.sprite = "sprWindowLeft"};
  if (object == "objWindowH" && position.y > 0.5F) return {.sprite = "sprWindowDown"};
  if (object == "objFan") return {.frameSpeed = 0.5F};
  if (object == "objNeonSign") return {.frameSpeed = 1};
  // The arcade machine plays its demo after every few seconds.
  if (object == "objLoneSurvivor") return {.frameSpeed = 0.15F, .pause = 300};
  if (object == "objLamps") return {.frame = pick(5)};
  if (object == "objBeds" || object == "objBigTable") return {.frame = pick(7)};
  if (object == "objPizzaTable") return {.frame = pick(7)};
  if (object == "objPizzaOven") return {.frame = pick(7), .frameSpeed = 0.2F};
  // The pizzas do not move, but their glass is drawn over them like an animation.
  if (object == "objPizzaDisplay") return {.frameSpeed = 0.2F};
  // The guest takes a bite every ten seconds or so.
  if (object == "objOscar") return {.frameSpeed = 0.15F, .pause = 600};
  if (object == "objShelves") return {.frame = pick(4)};
  if (object == "objVinylPlayer") return {.frame = pick(3)};
  if (object == "objVinylRecord") {
    const auto frame = pick(7);
    return {.frame = frame, .rotation = below(360)};
  }
  if (object == "objAquarium") return {.frameSpeed = 0.2F};
  if (object == "objShirts" || object == "objJackets") {
    const auto frame = pick(object == "objShirts" ? 12 : 8);
    return {.frame = frame, .rotation = below(360)};
  }
  if (object == "objHomelessBed") return {.rotation = -5 + below(10)};
  return {};
}

std::optional<glm::vec2> shadowOffset(std::string_view object) {
  if (object == "objClotheslineH" || object == "objClotheslineV" || object == "objUrinalV") return glm::vec2(2, 3);
  if (object == "objPizzaDisplay") return glm::vec2(1, 2);
  if (object == "objTVBlack" || object == "objSpeaker" || object == "objVinylPlayer") return glm::vec2(2, 3);
  if (object == "objWindowH" || object == "objWallSoftH") return glm::vec2(0, 3);
  if (object == "objWallSoftV") return glm::vec2(3, 0);
  return std::nullopt;
}

}
