#pragma once

#include "Collision.hpp"
#include "GmxScene.hpp"

#include <types/types.h>

#include <optional>
#include <vector>

// The morning of Assault. The player comes home from the hospital in a gown, and the police have sealed his flat.
namespace openhotline {

// objPoliceTape between the hall and the living room.
struct PoliceTape {
  SpriteDraw whole;
  SpriteDraw torn;
  // The player tears it. The tape is a part of these pictures.
  std::vector<SpriteDraw> tear;
  CollisionBox bounds{};
};

struct Wardrobe {
  std::vector<SpriteDraw> gown;
  std::vector<SpriteDraw> legs;
  // Only the flat has the rest.
  std::optional<PoliceTape> tape;
  CollisionBox basket{};
  SpriteDraw trousers;
  SpriteDraw jacket;
  CollisionBox jacketBounds{};
  SpriteDraw arrow;

  bool hasClothes() const { return !jacket.texture.empty(); }
};

struct WardrobeState {
  // He walks into the house by himself.
  bool arrived = false;
  std::optional<f32> tearing;
  bool tapeTorn = false;
  // The clothes lie beside the basket.
  bool emptied = false;
  i32 wait = 10;
};

}
