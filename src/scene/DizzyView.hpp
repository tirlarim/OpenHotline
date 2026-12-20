#pragma once

#include <types/types.h>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <array>

namespace oh {

// What a dizzy player sees twice, for drawing: two copies of the picture in their own colors.
struct DizzyView {
  struct Ghost {
    glm::vec2 offset;
    glm::vec3 color;
  };
  std::array<Ghost, 2> ghosts;
  // From 0.1 for somebody who rests to 1.25, where the headache begins.
  f32 dizziness;
};

}
