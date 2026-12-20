#pragma once

#include <types/types.h>

#include <glm/trigonometric.hpp>
#include <glm/vec3.hpp>

#include <algorithm>
#include <cmath>

// The named colors of GameMaker and the functions that its drawing code animates them with.
namespace oh::gm {

inline constexpr glm::vec3 black{0, 0, 0};
inline constexpr glm::vec3 white{1, 1, 1};
inline constexpr glm::vec3 gray{0.5F, 0.5F, 0.5F};
inline constexpr glm::vec3 darkGray{0.25F, 0.25F, 0.25F};
inline constexpr glm::vec3 lightGray{0.75F, 0.75F, 0.75F};
inline constexpr glm::vec3 red{1, 0, 0};
inline constexpr glm::vec3 orange{1, 160.0F / 255, 64.0F / 255};
inline constexpr glm::vec3 yellow{1, 1, 0};
inline constexpr glm::vec3 lime{0, 1, 0};
inline constexpr glm::vec3 aqua{0, 1, 1};
inline constexpr glm::vec3 blue{0, 0, 1};
inline constexpr glm::vec3 fuchsia{1, 0, 1};
inline constexpr glm::vec3 maroon{0.5F, 0, 0};
inline constexpr glm::vec3 purple{0.5F, 0, 0.5F};
inline constexpr glm::vec3 navy{0, 0, 0.5F};
inline constexpr glm::vec3 teal{0, 0.5F, 0.5F};

inline f32 sine(f32 degrees) { return std::sin(glm::radians(degrees)); }
inline f32 cosine(f32 degrees) { return std::cos(glm::radians(degrees)); }

// make_color_hsv with full brightness. One turn of the hue is 1.
inline glm::vec3 hue(f32 turn, f32 saturation = 1) {
  const auto channel = [&](f32 shift) {
    const auto pure = std::clamp(std::abs(std::fmod(turn + shift, 1.0F) * 6 - 3) - 1, 0.0F, 1.0F);
    return 1 + (pure - 1) * saturation;
  };
  return {channel(1), channel(2.0F / 3), channel(1.0F / 3)};
}

// Packs a color for SpriteDraw.
inline u32 pack(glm::vec3 rgb, f32 alpha = 1) {
  const auto channel = [](f32 value) { return static_cast<u32>(std::lround(std::clamp(value, 0.0F, 1.0F) * 255)); };
  return channel(rgb.r) | (channel(rgb.g) << 8) | (channel(rgb.b) << 16) | (channel(alpha) << 24);
}

}
