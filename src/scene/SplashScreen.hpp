#pragma once
#include "GmxScene.hpp"
#include "MenuInput.hpp"
#include "Sound.hpp"
#include <types/types.h>
#include <glm/vec2.hpp>
#include <random>
#include <span>
#include <vector>

namespace oh {

struct SplashArt {
  SpriteDraw publisher;
  // The right and the left half of the face.
  std::vector<SpriteDraw> halves;
  std::vector<SpriteDraw> face;
  std::vector<SpriteDraw> bullet;
  std::vector<SpriteDraw> wave;
  std::vector<SpriteDraw> spray;
  SpriteDraw speaker;
  std::vector<SpriteDraw> name;
  std::vector<SpriteDraw> games;
  std::vector<SpriteDraw> noise;
};

// objDevolver and objSplash: the logos of the publisher and of the studio. GMX shows them when the program starts,
// but not on the way back from a game to the title.
class SplashScreen {
public:
  enum class Logo { Publisher, Studio };

  // A key skips one logo. Returns true after the last one.
  bool step(const MenuInput& input);
  Logo logo() const { return logo_; }
  // What begins to play in this step.
  std::span<const Sound> sounds() const { return sounds_; }
  // Everything that may still play at the end.
  static std::span<const Sound> allSounds();
  void append(std::vector<SpriteDraw>& draws, const SplashArt& art, glm::vec2 view, f32 amount) const;

private:
  bool stepPublisher(bool skips);
  bool stepStudio(bool skips);
  void appendPublisher(std::vector<SpriteDraw>& draws, const SplashArt& art, glm::vec2 view, f32 amount) const;
  void appendStudio(std::vector<SpriteDraw>& draws, const SplashArt& art, glm::vec2 view, f32 amount) const;

  Logo logo_ = Logo::Publisher;
  // Since the logo has appeared.
  i32 steps_ = 0;
  // From 1 for black to 0 for a clear picture. Only the publisher fades.
  f32 fade_ = 1;
  f32 previousFade_ = 1;
  bool leaving_ = false;
  std::vector<Sound> sounds_;
  std::mt19937 random_{std::random_device{}()};
  // The colors of the sky start at a random point of their cycle.
  f32 phase_ = std::uniform_real_distribution<f32>(0, 360)(random_);
  // The face trembles after the blow, from -1 to 1.
  glm::vec2 tremble_{0, 0};
};

}
