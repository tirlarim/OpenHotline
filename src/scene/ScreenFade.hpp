#pragma once

#include "GmxScene.hpp"

#include <types/types.h>

namespace openhotline {

// The colored fade of objEffector, from 0 for a clear picture to 1 for black. It sweeps in from the left
// when a scene appears and, with a negative value, from the right when it leaves.
// The draw has gradient colors for BlendMode::Subtract.
SpriteDraw screenFade(f32 fade, glm::vec2 size);

}
