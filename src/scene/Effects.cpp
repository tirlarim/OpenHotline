#include "Effects.hpp"

#include "Angles.hpp"
#include "Enemy.hpp"

#include <algorithm>
#include <cmath>

namespace oh {
namespace {

constexpr f32 stainFrames = 4;

// objTrainshake waits 40 steps, then shakes the view for five seconds with a ramp at both ends.
constexpr i32 trainWait = 40;
constexpr i32 trainDuration = 300;
constexpr i32 trainRamp = 90;
constexpr f32 trainStrength = 5;

// The flash of an electric shocker shrinks from this share of its texture.
constexpr f32 sparkRadius = 2 * 20.0F / lightTextureSize;

struct Dice {
  std::mt19937& random;

  // GML random(n) returns a real number below n.
  f32 below(f32 limit) const { return std::uniform_real_distribution<f32>(0, limit)(random); }
  f32 between(f32 minimum, f32 maximum) const { return minimum + below(maximum - minimum); }
  // repeat (minimum+random(extra)) drops the fraction.
  i32 count(f32 minimum, f32 extra) const { return static_cast<i32>(minimum + below(extra)); }
  glm::vec2 offset(f32 size) const {
    const auto x = below(size);
    return glm::vec2(x, below(size)) - size * 0.5F;
  }
};

// merge_color(c_red, c_maroon, amount)
u32 bloodColor(f32 amount) {
  return 0xff000000U | static_cast<u32>(std::lround(255 - 127 * amount));
}

// make_color_hsv(0,255,255-dark)
u32 brightBlood(f32 dark) {
  return 0xff000000U | static_cast<u32>(std::lround(255 - dark));
}

const std::vector<SpriteDraw>& framesOf(const EffectArt& art, EffectSprite sprite) {
  return art[static_cast<usize>(sprite)];
}

Effect effectAt(EffectSprite sprite, glm::vec2 position) {
  return {.sprite = sprite, .position = position, .previous = position};
}

void addStain(EffectState& effects, glm::vec2 position, f32 scale) {
  const Dice dice{effects.random};
  auto stain = effectAt(EffectSprite::BloodStain, position);
  stain.angle = dice.below(360);
  stain.scale = scale;
  stain.frameSpeed = dice.between(0.2F, 0.25F);
  stain.color = bloodColor(dice.below(0.1F));
  effects.stains.push_back(stain);
}

void addSquirt(EffectState& effects, glm::vec2 position, f32 angle) {
  const Dice dice{effects.random};
  auto squirt = effectAt(dice.below(2) < 1 ? EffectSprite::ShortSquirt : EffectSprite::LongSquirt, position);
  squirt.angle = angle;
  squirt.frameSpeed = dice.between(0.2F, 0.3F);
  squirt.color = bloodColor(dice.below(1));
  effects.particles.push_back(squirt);
}

void addDrop(EffectState& effects, EffectSprite sprite, glm::vec2 position, f32 direction, f32 speed) {
  const Dice dice{effects.random};
  const auto center = position + directionVector(direction) * 8.0F;
  auto drop = effectAt(sprite, center + dice.offset(6));
  drop.direction = directionOf(drop.position - center);
  drop.angle = drop.direction;
  drop.speed = speed;
  drop.friction = 0.2F;
  drop.scale = dice.between(0.8F, 1);
  drop.frame = speed * 2;
  effects.particles.push_back(drop);
}

bool droplet(const Effect& effect) {
  return effect.sprite == EffectSprite::BloodDrop || effect.sprite == EffectSprite::BloodSpray;
}

// Skin, guts and brains slide for a while and then bleed where they lie.
bool bodyPiece(const Effect& effect) {
  return effect.sprite == EffectSprite::Skin || effect.sprite == EffectSprite::Guts || effect.sprite == EffectSprite::Brains ||
         effect.sprite == EffectSprite::BrainChunk;
}

Effect goreDrop(EffectState& effects, glm::vec2 position, f32 direction, f32 speed) {
  const Dice dice{effects.random};
  auto drop = effectAt(EffectSprite::GoreDrop, position);
  drop.direction = drop.angle = direction;
  drop.speed = speed;
  drop.friction = dice.between(0.1F, 0.3F);
  drop.limit = dice.between(0.5F, 2.5F);
  drop.scale = dice.between(0.8F, 1);
  drop.frame = 2 * std::floor(dice.below(5));
  drop.color = brightBlood(dice.below(55));
  return drop;
}

Effect bodyPart(EffectState& effects, EffectSprite sprite, glm::vec2 position, f32 direction, f32 speed) {
  const Dice dice{effects.random};
  auto piece = effectAt(sprite, position);
  piece.direction = piece.angle = direction;
  piece.speed = speed;
  piece.limit = dice.between(6, 28);
  piece.frame = std::floor(dice.below(100));
  if (sprite == EffectSprite::Skin || sprite == EffectSprite::Guts) piece.spin = dice.below(2) < 1 ? -8 : 8;
  else piece.frameSpeed = dice.between(0.1F, 0.2F);
  return piece;
}

bool flaming(const Effect& effect) {
  return effect.sprite == EffectSprite::LargeFlame || effect.sprite == EffectSprite::SmallFlame || effect.sprite == EffectSprite::TinyFlame;
}

bool squirting(const Effect& effect) {
  return effect.sprite == EffectSprite::ShortSquirt || effect.sprite == EffectSprite::LongSquirt;
}

// The end of a jet drips on the floor as the jet shrinks.
void drip(EffectState& effects, const Effect& squirt) {
  const Dice dice{effects.random};
  if (squirt.frame < stainFrames || std::round(dice.below(3)) != 2) return;
  const bool shortJet = squirt.sprite == EffectSprite::ShortSquirt;
  const auto reach = (shortJet ? 38.0F : 64.0F) - (squirt.frame - stainFrames) * (shortJet ? 8.0F : 13.0F);
  const auto position = squirt.position + directionVector(squirt.angle) * reach + dice.offset(4);
  addStain(effects, position, dice.between(0.25F, 1));
}

}

void stepEffects(EffectState& effects, const EffectArt& art) {
  ++effects.ticks;
  effects.flash = std::max(0, effects.flash - 1);

  if (effects.trainSteps >= 0) {
    const auto passed = ++effects.trainSteps - trainWait;
    const auto ramp = std::min(passed, trainDuration - passed);
    if (passed > 0) effects.shake = std::max(effects.shake, trainStrength * std::min(1.0F, static_cast<f32>(ramp) / trainRamp));
    if (passed >= trainDuration) effects.trainSteps = -1;
  }

  // The view eases back to the player by a tenth per step while the shake pushes it away.
  const Dice dice{effects.random};
  effects.previousShakeOffset = effects.shakeOffset;
  effects.shakeOffset *= 0.9F;
  if (effects.shake > 0) {
    effects.shake = std::max(0.0F, effects.shake - 0.5F);
    effects.shakeOffset += dice.offset(effects.shake * 0.66F + 0.0001F);
  } else if (std::abs(effects.shakeOffset.x) + std::abs(effects.shakeOffset.y) < 0.01F) {
    effects.shakeOffset = {0, 0};
  }

  std::vector<glm::vec2> bleeding;
  for (auto& stain : effects.stains) {
    // Pieces and heavy drops keep the picture with which they fell.
    if (bodyPiece(stain) || stain.sprite == EffectSprite::GoreDrop) {
      stain.previous = stain.position;
      continue;
    }
    const auto last = stain.sprite == EffectSprite::BloodStain ? stainFrames :
                      static_cast<f32>(framesOf(art, stain.sprite).size() - 1);
    stain.frame = std::min(last, stain.frame + stain.frameSpeed);
    stain.previous = stain.position;
    if (stain.speed == 0) continue;
    stain.speed = std::max(0.0F, stain.speed - stain.friction);
    stain.position += directionVector(stain.direction) * stain.speed;
    stain.angle += stain.spin * stain.speed;
    if (stain.limit > 0 && stain.speed <= stain.limit) {
      stain.speed = 0;
      stain.frameSpeed = 0.25F;
    }
    if ((stain.sprite == EffectSprite::Limb || stain.sprite == EffectSprite::EmployeePiece || stain.sprite == EffectSprite::Head) && stain.speed == 0) bleeding.push_back(stain.position);
  }
  for (const auto place : bleeding) {
    addBloodPool(effects, place);
    effects.stains.back().scale = 0.5F;
  }

  // Drips and stains append to the stains only, so the particles can be walked in place. New pieces wait until the end.
  std::vector<Effect> torn;
  for (auto& effect : effects.particles) {
    effect.previous = effect.position;
    effect.speed = std::max(0.0F, effect.speed - effect.friction);
    effect.position += directionVector(effect.direction) * effect.speed;
    if (droplet(effect)) {
      effect.frame = effect.speed * 2;
      if (effect.speed == 0) addStain(effects, effect.position, effect.scale);
      continue;
    }
    if (effect.sprite == EffectSprite::GoreDrop) {
      if (effects.ticks % 3 == 0) effect.frame += 2;
      if (effect.speed >= effect.limit) continue;
      ++effect.frame;
      effect.speed = effect.friction = 0;
      effect.color = brightBlood(0);
      effects.stains.push_back(effect);
      continue;
    }
    effect.frame += effect.frameSpeed;
    effect.angle += effect.spin * effect.speed;
    if (bodyPiece(effect)) {
      effect.limit -= effect.speed;
      if (effect.limit > 0) continue;
      effect.speed = effect.frameSpeed = effect.spin = 0;
      effects.stains.push_back(effect);
      const auto drops = effect.sprite == EffectSprite::Brains ? 1 : 8;
      for (i32 index = 0; index < drops; ++index) torn.push_back(goreDrop(effects, effect.position + dice.offset(2), dice.below(360), 0.1F));
      const auto pieces = effect.sprite == EffectSprite::BrainChunk ? dice.count(2, 4) : 0;
      for (i32 index = 0; index < pieces; ++index) {
        torn.push_back(bodyPart(effects, EffectSprite::Brains, effect.position, dice.between(-45, 45), 3));
        torn.back().limit = dice.below(9);
      }
      continue;
    }
    if (effect.sprite == EffectSprite::SparkLight) effect.scale = sparkRadius * (1 - effect.frame / static_cast<f32>(framesOf(art, effect.sprite).size()));
    if (squirting(effect)) drip(effects, effect);
    // merge_color(c_white, c_yellow, amount)
    if (flaming(effect)) {
      const auto amount = dice.below(effect.frame / static_cast<f32>(framesOf(art, effect.sprite).size()) + 0.001F);
      effect.color = 0xff00ffffU | static_cast<u32>(std::lround(255 * (1 - std::min(1.0F, amount)))) << 16;
    }
  }
  std::erase_if(effects.particles, [&](const Effect& effect) {
    return droplet(effect) || bodyPiece(effect) || effect.sprite == EffectSprite::GoreDrop ? effect.speed == 0 : effect.frame >= static_cast<f32>(framesOf(art, effect.sprite).size());
  });
  effects.particles.insert(effects.particles.end(), torn.begin(), torn.end());
}

void shakeCamera(EffectState& effects, f32 strength) {
  effects.shake = strength;
}

void flashBackground(EffectState& effects, i32 steps, bool combo) {
  effects.flash = std::max(effects.flash, steps);
  effects.comboFlash = combo;
}

void startTrainShake(EffectState& effects) {
  effects.trainSteps = 0;
}

bool trainPasses(const EffectState& effects) {
  return effects.trainSteps == trainWait;
}

void spillGore(EffectState& effects, EnemySprite corpse, i32 frame, glm::vec2 position, f32 direction) {
  if (!effects.gore) return;
  const Dice dice{effects.random};
  const auto add = [&](EffectSprite sprite, glm::vec2 place, f32 away, f32 speed, f32 friction) -> Effect& {
    auto& effect = effects.particles.emplace_back(effectAt(sprite, place));
    effect.direction = effect.angle = away;
    effect.speed = speed;
    effect.friction = friction;
    effect.frameSpeed = dice.between(0.4F, 0.5F);
    effect.scale = dice.between(0.8F, 1);
    effect.color = brightBlood(dice.below(55));
    return effect;
  };
  const auto addPieces = [&](EffectSprite sprite, i32 count, glm::vec2 place, f32 away, f32 spread, f32 slowest) {
    for (i32 index = 0; index < count; ++index) {
      effects.particles.push_back(bodyPart(effects, sprite, place, away + dice.between(-spread, spread), dice.between(slowest, slowest + 1)));
    }
  };
  const bool blunt = corpse == EnemySprite::BackBlunt || corpse == EnemySprite::FrontBlunt;
  const bool slashed = corpse == EnemySprite::BackSlashed;
  const bool cut = corpse == EnemySprite::BackCut || slashed;
  const bool shotgun = corpse == EnemySprite::BackShotgun || corpse == EnemySprite::FrontShotgun;
  const bool bullet = corpse == EnemySprite::BackRifle || corpse == EnemySprite::FrontRifle || corpse == EnemySprite::BackHeadshot;
  if (!blunt && !cut && !shotgun && !bullet) return;

  for (i32 index = 0; index < 18; ++index) effects.particles.push_back(goreDrop(effects, position, dice.below(360), dice.between(2, 3)));
  for (i32 index = 0; index < 6; ++index) add(EffectSprite::GoreSmoke, position, dice.below(360), dice.between(2, 3), dice.between(0.2F, 0.3F));
  // The blood flies back to the attacker. After a blunt hit it can go anywhere.
  const auto back = blunt ? dice.below(360) : direction - 180;
  for (i32 index = 0; index < 12; ++index) {
    add(EffectSprite::GoreHit, position + dice.offset(2), back + dice.between(-45, 45), dice.between(1, 3), 0.2F);
  }
  const auto stains = dice.count(2, 3);
  for (i32 index = 0; index < stains; ++index) {
    auto stain = effectAt(EffectSprite::GoreStain, position + dice.offset(14));
    stain.angle = dice.below(360);
    stain.scale = dice.between(0.75F, 1.25F);
    stain.frameSpeed = dice.between(0.2F, 0.3F);
    stain.color = brightBlood(0);
    effects.stains.push_back(stain);
  }

  const auto head = position + 23.0F * directionVector(direction);
  if (blunt && (corpse == EnemySprite::BackBlunt ? frame == 6 || frame == 12 || frame == 14 : frame >= 6 && frame <= 8)) {
    addPieces(EffectSprite::Skin, dice.count(1, 2), head, direction, 10, 1);
    if (dice.below(2) < 1) addPieces(EffectSprite::Brains, 6, head, direction, 10, 2);
    else addPieces(EffectSprite::BrainChunk, dice.count(1, 2), head, direction, 10, 1);
  }
  if (cut) {
    if (slashed ? frame == 1 : frame >= 3 && frame <= 4) addPieces(EffectSprite::Guts, 8, position, back - 40, 20, 1);
    add(EffectSprite::GoreCut, position, back, dice.between(1, 2), dice.between(0.1F, 0.2F));
  }
  if (bullet) {
    add(EffectSprite::BulletWound, position + 8.0F * directionVector(back), back, 0, 0);
    if (corpse == EnemySprite::BackHeadshot) {
      addPieces(EffectSprite::Brains, 6, position, 0, 180, 2);
      addPieces(EffectSprite::Skin, 5, position, 0, 180, 2);
    }
  }
  if (shotgun) {
    const bool fromBehind = corpse == EnemySprite::BackShotgun;
    if (frame == 1 || (frame == 0 && fromBehind)) addPieces(EffectSprite::Guts, 8, position, back - 40, 20, 1);
    if (frame == 2 && fromBehind) addPieces(EffectSprite::Skin, 5, position + 18.0F * directionVector(direction + 20), direction - 90, 20, 1);
    if (frame == 3) {
      addPieces(EffectSprite::Brains, 6, head, direction, 180, 2);
      addPieces(EffectSprite::Skin, 5, head, direction, 20, 1);
    }
  }
}

void sprinkleBlood(EffectState& effects, glm::vec2 position, f32 size) {
  const Dice dice{effects.random};
  addStain(effects, position + dice.offset(size), dice.between(0.25F, 1));
}

void addBloodPool(EffectState& effects, glm::vec2 position) {
  const Dice dice{effects.random};
  auto pool = effectAt(EffectSprite::BloodPool, position);
  pool.frame = 1;
  pool.scale = dice.between(0.8F, 1.2F);
  pool.angle = dice.below(360);
  pool.frameSpeed = dice.between(0.1F, 0.4F);
  pool.color = bloodColor(0.5F);
  effects.stains.push_back(pool);
}

void addBloodCloud(EffectState& effects, glm::vec2 position, f32 direction, f32 speed, f32 angle, f32 scale) {
  const Dice dice{effects.random};
  auto cloud = effectAt(EffectSprite::BloodSmoke, position);
  cloud.direction = direction;
  cloud.speed = speed;
  cloud.friction = 0.15F;
  cloud.angle = angle;
  cloud.scale = scale;
  cloud.frameSpeed = dice.between(0.25F, 0.35F);
  effects.particles.push_back(cloud);
}

void spillBlood(EffectState& effects, glm::vec2 position, f32 direction, BloodAmount amount) {
  const Dice dice{effects.random};
  for (i32 index = 0; index < amount.sprays; ++index) {
    addDrop(effects, EffectSprite::BloodSpray, position, direction, dice.between(2, 6));
  }
  for (i32 index = 0; index < amount.drops; ++index) {
    addDrop(effects, EffectSprite::BloodDrop, position, direction, dice.between(1, 6));
  }
  for (i32 index = 0; index < amount.clouds; ++index) {
    const auto center = position + directionVector(direction) * 16.0F + dice.offset(6);
    const auto away = direction + dice.between(-20, 20);
    const auto speed = dice.between(2, 3);
    addBloodCloud(effects, center, away, speed, away, dice.between(1, 1.2F));
  }
}

void spillBlood(EffectState& effects, glm::vec2 position, f32 direction) {
  const Dice dice{effects.random};
  spillBlood(effects, position, direction, {.drops = dice.count(2, 3)});
}

void squirtBlood(EffectState& effects, glm::vec2 position, f32 direction, f32 spread, i32 drops) {
  const Dice dice{effects.random};
  for (i32 index = 0; index < drops; ++index) {
    addDrop(effects, EffectSprite::BloodDrop, position, direction, dice.between(2, 4));
    auto& drop = effects.particles.back();
    drop.position = drop.previous = position;
    drop.direction = direction + dice.between(-spread, spread);
    drop.angle = dice.below(360);
  }
}

void bluntExecutionHit(EffectState& effects, glm::vec2 position, f32 direction, bool last) {
  const Dice dice{effects.random};
  const auto squirts = dice.count(1, 3);
  for (i32 index = 0; index < squirts; ++index) {
    const auto head = position + directionVector(direction + dice.between(-1, 1)) * 18.0F;
    addSquirt(effects, head, dice.below(360));
  }
  for (i32 index = 0; index < 4; ++index) {
    const auto away = dice.below(360);
    const auto speed = dice.below(2);
    addBloodCloud(effects, position + directionVector(direction) * 18.0F, away, speed, away, dice.between(0.5F, 0.8F));
  }
  for (i32 index = 0; last && index < 4; ++index) {
    const auto center = position + directionVector(direction) * 22.0F + dice.offset(4);
    const auto speed = dice.below(1);
    const auto angle = dice.below(360);
    addBloodCloud(effects, center, directionOf(center - position), speed, angle, dice.between(0.5F, 0.8F));
  }
  shakeCamera(effects, last ? 6 : 4);
}

void pierceBody(EffectState& effects, glm::vec2 wound, i32 squirts) {
  const Dice dice{effects.random};
  const auto count = dice.count(static_cast<f32>(squirts), 3);
  for (i32 index = 0; index < count; ++index) addSquirt(effects, wound + dice.offset(2), dice.below(360));
  for (i32 index = 0; index < 4; ++index) {
    const auto away = dice.below(360);
    const auto speed = dice.below(3);
    addBloodCloud(effects, wound + dice.offset(2), away, speed, away, dice.between(0.5F, 0.8F));
  }
}

void splashBlood(EffectState& effects, glm::vec2 position, i32 drops) {
  const Dice dice{effects.random};
  for (i32 index = 0; index < drops; ++index) {
    addDrop(effects, EffectSprite::BloodSpray, position, dice.below(360), dice.between(2, 6));
  }
}

void addDebris(EffectState& effects, glm::vec2 position, f32 direction, f32 speed, f32 friction) {
  const Dice dice{effects.random};
  auto splinter = effectAt(EffectSprite::Debris, position);
  splinter.frame = std::floor(dice.below(8));
  splinter.direction = direction;
  splinter.speed = speed;
  splinter.friction = friction;
  splinter.angle = dice.below(360);
  splinter.spin = 2 * std::round(dice.between(-1, 1));
  effects.stains.push_back(splinter);
}

void cutThroat(EffectState& effects, glm::vec2 position, f32 direction) {
  const Dice dice{effects.random};
  const auto squirts = dice.count(2, 2);
  for (i32 index = 0; index < squirts; ++index) {
    addSquirt(effects, position + directionVector(direction) * 18.0F + dice.offset(2), direction + dice.between(-110, -90));
  }
}

bool cutOff(EffectState& effects, i32 frame, glm::vec2 position, f32 direction) {
  constexpr std::array places{glm::vec2(22, 18), glm::vec2(12, 8), glm::vec2(16, 12)};
  if (static_cast<usize>(frame) >= places.size()) return false;
  const Dice dice{effects.random};
  auto limb = effectAt(EffectSprite::Limb, position + places[static_cast<usize>(frame)] * directionVector(direction));
  limb.direction = limb.angle = direction + dice.between(-10, 10);
  limb.speed = dice.between(3, 4);
  limb.friction = 0.1F;
  limb.frame = static_cast<f32>(frame);
  limb.spin = dice.below(2) < 1 ? -1 : 1;
  effects.stains.push_back(limb);
  return true;
}

void cutOffEmployee(EffectState& effects, i32 frame, glm::vec2 position, f32 direction, bool mirrored) {
  constexpr i32 pieces = 3;
  if (frame >= pieces) return;
  const Dice dice{effects.random};
  auto piece = effectAt(EffectSprite::EmployeePiece, position);
  // The source leaves every piece turned to the right at first.
  piece.direction = piece.angle = direction + dice.between(-10, 10);
  piece.speed = 2.5F;
  piece.friction = 0.1F;
  piece.frame = static_cast<f32>(frame);
  piece.mirrored = mirrored;
  piece.spin = dice.below(2) < 1 ? -1 : 1;
  effects.stains.push_back(piece);
}

void behead(EffectState& effects, glm::vec2 position) {
  const Dice dice{effects.random};
  const auto neck = position - glm::vec2(4, 0);
  auto head = effectAt(EffectSprite::Head, neck);
  head.speed = 2;
  head.friction = 0.1F;
  head.spin = dice.below(2) < 1 ? -1 : 1;
  effects.stains.push_back(head);
  for (i32 index = 0; index < 10; ++index) addSquirt(effects, neck, dice.below(360));
  splashBlood(effects, neck, 10);
  for (i32 index = 0; index < 5; ++index) {
    const auto away = dice.below(360);
    addBloodCloud(effects, neck + 3.0F * directionVector(away), away, dice.between(2, 3), away, dice.between(1, 1.2F));
  }
}

void breakHelmet(EffectState& effects, glm::vec2 position, f32 direction) {
  const Dice dice{effects.random};
  for (const auto sprite : {EffectSprite::Helmet, EffectSprite::BrokenCleaver}) {
    const bool helmet = sprite == EffectSprite::Helmet;
    auto piece = effectAt(sprite, position);
    piece.direction = direction + dice.between(-20, 20);
    piece.speed = helmet ? dice.between(2, 3) : dice.between(1, 1.5F);
    piece.friction = 0.1F;
    piece.angle = dice.below(360);
    piece.spin = dice.between(-8, 8);
    effects.stains.push_back(piece);
  }
}

void dropSword(EffectState& effects, glm::vec2 position, f32 direction) {
  const Dice dice{effects.random};
  auto sword = effectAt(EffectSprite::Sword, position);
  sword.direction = direction + dice.between(30, 70);
  sword.speed = dice.between(2, 3);
  sword.friction = 0.1F;
  sword.angle = dice.below(360);
  sword.spin = dice.between(-8, 8);
  effects.stains.push_back(sword);
}

void dropHelmet(EffectState& effects, glm::vec2 position, f32 direction) {
  const Dice dice{effects.random};
  auto helmet = effectAt(EffectSprite::RiderHelmet, position + directionVector(direction) * 24.0F);
  helmet.direction = direction + dice.between(-40, 40);
  helmet.speed = dice.between(1.5F, 2.5F);
  helmet.friction = 0.1F;
  helmet.frame = std::floor(dice.below(2));
  helmet.angle = dice.below(360);
  helmet.spin = dice.between(-8, 8);
  effects.stains.push_back(helmet);
}

void dropCap(EffectState& effects, glm::vec2 position) {
  const Dice dice{effects.random};
  auto cap = effectAt(EffectSprite::JanitorCap, position);
  cap.direction = dice.below(360);
  cap.speed = dice.between(2, 3);
  cap.friction = 0.1F;
  cap.angle = dice.below(360);
  cap.spin = dice.between(-8, 8);
  effects.stains.push_back(cap);
}

void bleedFromHead(EffectState& effects, glm::vec2 position, f32 direction) {
  const Dice dice{effects.random};
  const glm::vec2 head{5 * directionVector(direction + 45).x, 4 * directionVector(direction + 35).y};
  for (i32 index = 0; index < 5; ++index) addSquirt(effects, position + head, direction + dice.between(110, 180));
}

void bleedFromThroat(EffectState& effects, glm::vec2 position, f32 direction) {
  const Dice dice{effects.random};
  const auto throat = position + 11.0F * directionVector(direction - 10);
  for (i32 index = 0; index < 5; ++index) addSquirt(effects, throat, direction + dice.between(-120, -60));
  // A typo in the source leaves these clouds without a speed.
  for (i32 index = 0; index < 5; ++index) {
    const auto away = direction + dice.between(-120, -60);
    addBloodCloud(effects, throat, away, dice.between(2, 3), away, 1);
  }
}

void slideMask(EffectState& effects, glm::vec2 position, f32 speed, i32 number) {
  const Dice dice{effects.random};
  auto mask = effectAt(EffectSprite::MaskFront, position);
  mask.speed = speed;
  mask.friction = 0.1F;
  mask.frame = static_cast<f32>(number);
  mask.angle = dice.below(360);
  mask.spin = dice.between(-8, 8);
  effects.stains.push_back(mask);
}

void throwMask(EffectState& effects, glm::vec2 position, i32 number) {
  const Dice dice{effects.random};
  auto mask = effectAt(EffectSprite::MaskBack, position);
  mask.direction = 180 + dice.below(10);
  mask.speed = 3;
  mask.friction = 0.1F;
  mask.frame = static_cast<f32>(number);
  mask.angle = 270;
  mask.spin = dice.between(-8, 8);
  effects.stains.push_back(mask);
}

void dropCrockery(EffectState& effects, bool tray, glm::vec2 position, f32 direction) {
  const Dice dice{effects.random};
  auto thing = effectAt(tray ? EffectSprite::Tray : EffectSprite::Bottle, position);
  thing.direction = thing.angle = direction;
  thing.speed = 2;
  thing.friction = 0.1F;
  thing.spin = dice.below(2) < 1 ? -10 : 10;
  // It breaks below this speed.
  thing.limit = 0.5F;
  effects.stains.push_back(thing);
}

void dropMask(EffectState& effects, glm::vec2 position, f32 direction, i32 number) {
  const Dice dice{effects.random};
  auto mask = effectAt(dice.below(2) < 1 ? EffectSprite::MaskFront : EffectSprite::MaskBack,
                       position + directionVector(direction) * 24.0F);
  mask.direction = direction + dice.between(-40, 40);
  mask.speed = dice.between(1.5F, 2.5F);
  mask.friction = 0.1F;
  // The sprite has one frame for each mask.
  mask.frame = static_cast<f32>(number);
  mask.angle = dice.below(360);
  mask.spin = dice.between(-8, 8);
  effects.stains.push_back(mask);
}

void dropHat(EffectState& effects, bool inspector, glm::vec2 position, f32 direction, std::optional<f32> speed) {
  const Dice dice{effects.random};
  auto hat = effectAt(inspector ? EffectSprite::InspectorHat : EffectSprite::PoliceHat, position);
  hat.direction = speed ? direction : direction + dice.between(-10, 10);
  hat.speed = speed.value_or(dice.between(1, 3));
  hat.friction = 0.1F;
  hat.frame = std::floor(dice.below(2));
  hat.angle = dice.below(360);
  hat.spin = dice.between(-8, 8);
  effects.stains.push_back(hat);
}

void addSparks(EffectState& effects, glm::vec2 position) {
  const Dice dice{effects.random};
  const auto sparks = dice.count(10, 20);
  for (i32 index = 0; index < sparks; ++index) {
    auto spark = effectAt(EffectSprite::Spark, position);
    spark.direction = spark.angle = static_cast<f32>(index) * 360 / static_cast<f32>(sparks);
    // Some of them fly a little faster, so the ring has waves.
    spark.speed = 1.6F + 0.2F * std::cos(glm::radians(spark.direction * static_cast<f32>(sparks) * 0.25F));
    spark.friction = 0.1F;
    spark.frame = 1;
    spark.frameSpeed = dice.between(0.3F, 0.4F);
    effects.particles.push_back(spark);
  }
  const auto dust = dice.count(8, 8);
  for (i32 index = 0; index < dust; ++index) {
    auto spark = effectAt(EffectSprite::SparkDust, position);
    spark.direction = dice.below(360);
    spark.speed = dice.below(0.6F);
    // It flickers through its pictures until the last one.
    spark.frame = std::floor(dice.between(2, 32));
    spark.frameSpeed = 1;
    effects.particles.push_back(spark);
  }
  auto light = effectAt(EffectSprite::SparkLight, position);
  light.scale = sparkRadius;
  light.frameSpeed = 1;
  light.color = 0xffffff80;
  effects.particles.push_back(light);
}

bool sparkling(const Effect& effect) {
  return effect.sprite == EffectSprite::Spark || effect.sprite == EffectSprite::SparkDust || effect.sprite == EffectSprite::SparkLight;
}

void addVomit(EffectState& effects, glm::vec2 position, f32 angle) {
  auto puddle = effectAt(EffectSprite::Vomit, position);
  puddle.angle = angle;
  effects.stains.push_back(puddle);
}

void addSteam(EffectState& effects, glm::vec2 position, f32 speed) {
  const Dice dice{effects.random};
  auto steam = effectAt(EffectSprite::Steam, position);
  steam.angle = dice.below(360);
  steam.direction = steam.angle;
  steam.speed = speed;
  steam.friction = 0.1F;
  steam.frameSpeed = dice.between(0.15F, 0.2F);
  steam.color = 0x40ffffff;
  effects.particles.push_back(steam);
}

void addPuddle(EffectState& effects, glm::vec2 position) {
  const Dice dice{effects.random};
  auto puddle = effectAt(EffectSprite::Puddle, position);
  puddle.frame = std::floor(dice.below(5));
  puddle.color = 0x80ffffff;
  effects.stains.push_back(puddle);
}

void addWaterPool(EffectState& effects, glm::vec2 position) {
  const Dice dice{effects.random};
  auto pool = effectAt(EffectSprite::BloodPool, position);
  pool.frame = 19;
  pool.scale = dice.between(0.8F, 1.2F);
  pool.angle = dice.below(360);
  // Half transparent aqua.
  pool.color = 0x80ffff00;
  effects.stains.push_back(pool);
}

bool chance(EffectState& effects, i32 steps) {
  return Dice{effects.random}.below(static_cast<f32>(steps)) < 1;
}

void ejectShell(EffectState& effects, EffectSprite sprite, glm::vec2 position, f32 direction) {
  const Dice dice{effects.random};
  auto shell = effectAt(sprite, position);
  shell.direction = direction + dice.between(-20, 10);
  shell.speed = dice.between(1, 4);
  shell.friction = 0.1F;
  shell.angle = direction;
  shell.spin = dice.between(-5, 5);
  effects.stains.push_back(shell);
}

void drillBody(EffectState& effects, glm::vec2 wound, f32 direction, bool first) {
  const Dice dice{effects.random};
  if (first) {
    const auto away = direction + dice.between(-110, -70);
    addBloodCloud(effects, wound + dice.offset(2), away, dice.below(3), away, 1);
  }
  if (chance(effects, 5)) addSquirt(effects, wound + dice.offset(2), direction + dice.between(-70, -30));
  if (chance(effects, 3)) addDrop(effects, EffectSprite::BloodDrop, wound, direction + dice.between(-110, -70), dice.below(4));
}

void dropPhone(EffectState& effects, glm::vec2 position) {
  const Dice dice{effects.random};
  auto phone = effectAt(EffectSprite::CellPhone, position);
  phone.direction = dice.below(360);
  phone.speed = 2.5F;
  phone.friction = 0.2F;
  // The source forgets to add the turns up, so its phones all end up straight.
  phone.spin = dice.below(2) < 1 ? -10 : 10;
  effects.stains.push_back(phone);
}

void dropGlasses(EffectState& effects, glm::vec2 position, f32 direction) {
  const Dice dice{effects.random};
  auto glasses = effectAt(EffectSprite::Glasses, position);
  glasses.direction = direction;
  glasses.speed = dice.between(1, 2);
  glasses.friction = 0.1F;
  glasses.angle = dice.below(360);
  glasses.spin = dice.between(-8, 8);
  effects.stains.push_back(glasses);
}

void hitWall(EffectState& effects, glm::vec2 position, f32 direction) {
  const Dice dice{effects.random};
  auto flash = effectAt(EffectSprite::Impact, position);
  flash.angle = direction;
  flash.scale = dice.between(1, 1.1F);
  flash.frameSpeed = dice.between(0.7F, 1);
  effects.particles.push_back(flash);
  auto smoke = effectAt(EffectSprite::Smoke, position);
  smoke.angle = direction;
  smoke.direction = dice.below(360);
  smoke.speed = dice.below(0.5F);
  smoke.frameSpeed = dice.between(0.25F, 0.3F);
  effects.particles.push_back(smoke);
}

void addSmoke(EffectState& effects, glm::vec2 position, f32 angle) {
  auto smoke = effectAt(EffectSprite::Smoke, position);
  smoke.angle = angle;
  smoke.frameSpeed = Dice{effects.random}.between(0.25F, 0.3F);
  effects.particles.push_back(smoke);
}

namespace {

void addShard(EffectState& effects, glm::vec2 position, f32 direction, f32 speed) {
  const Dice dice{effects.random};
  auto shard = effectAt(EffectSprite::Shard, position);
  shard.direction = direction;
  shard.speed = speed;
  shard.friction = 0.1F;
  shard.angle = dice.below(360);
  shard.spin = dice.between(-8, 8);
  shard.frame = std::floor(dice.below(11));
  // Half transparent aqua.
  shard.color = 0x80ffff00;
  effects.stains.push_back(shard);
}

}

void shatterGlass(EffectState& effects, const CollisionBox& panel, glm::vec2 along) {
  const Dice dice{effects.random};
  const bool upright = panel.upright();
  const auto direction = upright ? (along.x > 0 ? 0.0F : 180.0F) : (along.y > 0 ? -90.0F : 90.0F);
  const auto length = upright ? panel.bottom - panel.top : panel.right - panel.left;
  for (f32 place = 0; place < length; place += 1.5F) {
    const auto offset = upright ? glm::vec2(0, place) : glm::vec2(place, 0);
    addShard(effects, glm::vec2(panel.left, panel.top) + offset, direction + dice.between(-8, 8), dice.below(5));
  }
}

void crushGlass(EffectState& effects, const CollisionBox& panel, bool whole, glm::vec2 from) {
  const Dice dice{effects.random};
  constexpr i32 pieces = 16;
  const bool upright = panel.upright();
  const glm::vec2 corner{panel.left, panel.top};
  const auto center = corner + (upright ? glm::vec2(corner.x < from.x ? 8 : -8, 16) : glm::vec2(16, -8));
  for (i32 index = 0; index < pieces; ++index) {
    const auto along = 2 * static_cast<f32>(index);
    const auto place = corner + (upright ? glm::vec2(3, along) : glm::vec2(along, 4));
    const auto away = directionOf(place - center);
    if (whole) addShard(effects, place, away, dice.below(4));
    if (dice.below(2) < 1) {
      addDebris(effects, place, away, dice.below(4), 0.1F);
      continue;
    }
    auto crumb = effectAt(EffectSprite::WallDebris, place);
    crumb.frame = std::floor(dice.below(19));
    crumb.direction = away;
    crumb.speed = dice.below(4);
    crumb.friction = 0.15F;
    crumb.angle = dice.below(360);
    crumb.spin = dice.between(-8, 8);
    effects.stains.push_back(crumb);
  }
}

void addFlame(EffectState& effects, glm::vec2 position, f32 direction, f32 speed, f32 friction) {
  const Dice dice{effects.random};
  constexpr std::array sizes{EffectSprite::LargeFlame, EffectSprite::SmallFlame, EffectSprite::TinyFlame};
  auto flame = effectAt(sizes[static_cast<usize>(dice.below(3)) % sizes.size()], position);
  flame.direction = direction;
  flame.speed = speed;
  flame.friction = friction;
  flame.angle = dice.below(360);
  flame.scale = dice.between(1, 2);
  flame.frameSpeed = dice.between(0.3F, 0.5F);
  effects.particles.push_back(flame);
}

void addFlames(EffectState& effects, glm::vec2 position) {
  const Dice dice{effects.random};
  for (i32 index = 0; index < 30; ++index) {
    const auto direction = dice.below(360);
    addFlame(effects, position, direction, dice.between(2, 5), 0.15F);
  }
}

void addScorch(EffectState& effects, glm::vec2 position) {
  const Dice dice{effects.random};
  auto scorch = effectAt(EffectSprite::Scorch, position);
  scorch.angle = dice.below(360);
  effects.stains.push_back(scorch);
}

void spillAquarium(EffectState& effects, glm::vec2 position, f32 rotation) {
  const Dice dice{effects.random};
  constexpr i32 shards = 16;
  const auto corner = 9.0F * directionVector(rotation) + 28.0F * directionVector(rotation - 90);
  for (i32 index = 0; index < shards; ++index) {
    const auto place = corner + directionVector(rotation + 90) * (56.0F / shards * static_cast<f32>(index));
    addShard(effects, position + place, directionOf(place), dice.between(1, 2));
  }
}

void exhaleSmoke(EffectState& effects, glm::vec2 position, f32 direction) {
  const Dice dice{effects.random};
  auto smoke = effectAt(EffectSprite::Smoke, position + directionVector(direction) * 7.0F);
  smoke.angle = direction + dice.between(-4, 4);
  smoke.frameSpeed = 0.1F;
  smoke.color = 0xb3ffffff;
  effects.particles.push_back(smoke);
}

void bleedCorpse(EffectState& effects, EnemySprite sprite, i32 frame, glm::vec2 position, f32 direction, f32 side) {
  const Dice dice{effects.random};
  const auto pools = [&](f32 distance) {
    const auto count = dice.count(1, 2);
    for (i32 index = 0; index < count; ++index) {
      addBloodPool(effects, position + directionVector(direction) * distance + dice.offset(4));
    }
  };
  // Each jet starts near the wound and turns by a random angle from the body's direction.
  const auto squirts = [&](f32 distance, f32 wound, f32 minimum, f32 maximum) {
    const auto count = dice.count(2, 3);
    for (i32 index = 0; index < count; ++index) {
      const auto angle = direction + wound + dice.between(-2, 2);
      addSquirt(effects, position + directionVector(angle) * distance, angle + dice.between(minimum, maximum));
    }
  };
  switch (sprite) {
    case EnemySprite::BackBlunt:
      pools(24);
      if (frame == 6) squirts(24, 0, -35, 35);
      if (frame == 12) squirts(24, 0, -70, 70);
      if (frame == 14) squirts(24, 4 * side, -50, 0);
      break;
    case EnemySprite::PoliceBackBlunt:
    case EnemySprite::PoliceFrontBlunt:
    case EnemySprite::FrontBlunt: pools(24); break;
    case EnemySprite::PoliceBackShotgun:
    case EnemySprite::PoliceFrontShotgun:
    case EnemySprite::PoliceBackRifle:
    case EnemySprite::PoliceFrontRifle:
    case EnemySprite::BackShotgun:
    case EnemySprite::FrontShotgun:
    case EnemySprite::BackRifle:
    case EnemySprite::FrontRifle:
      pools(8);
      squirts(12, 0, 0, 360);
      break;
    case EnemySprite::BackCut:
      pools(6);
      if (frame == 2) squirts(19, 12 * side, 0, 360);
      break;
    case EnemySprite::BackSlashed:
      // The source gives the wounds of the third body to the second one.
      if (frame == 0) squirts(20, dice.between(-2, 2), -30, 30);
      if (frame == 1) squirts(6, dice.between(-26, 26), -30, 30);
      if (frame == 2) squirts(16, dice.between(-16, 16), -30, 30);
      break;
    case EnemySprite::WaiterShotgun:
    case EnemySprite::WaiterRifle: pools(8); break;
    case EnemySprite::DogShot:
      pools(2);
      if (frame == 3) squirts(8, 0, -30, 30);
      break;
    case EnemySprite::DogBlunt:
    case EnemySprite::DogCut: pools(2); break;
    case EnemySprite::BackBashed: squirts(24, 0, -100, 100); break;
    default: break;
  }
}

void appendEffectDraws(const EffectState& effects, const EffectArt& art, std::vector<SpriteDraw>& draws) {
  const auto append = [&](const Effect& effect, bool shadow) {
    const auto& frames = framesOf(art, effect.sprite);
    auto pose = frames[static_cast<usize>(effect.frame) % frames.size()];
    pose.position = effect.position;
    pose.rotation = effect.angle;
    pose.scale = {effect.scale, effect.mirrored ? -effect.scale : effect.scale};
    if (shadow) {
      auto shade = pose;
      shade.position += glm::vec2(1, 1);
      shade.color = 0x80000000;
      draws.push_back(std::move(shade));
    }
    pose.color = effect.color;
    draws.push_back(std::move(pose));
  };
  for (const auto& stain : effects.stains) {
    append(stain, stain.sprite == EffectSprite::MaskFront || stain.sprite == EffectSprite::MaskBack || stain.sprite == EffectSprite::Shell || stain.sprite == EffectSprite::Limb || stain.sprite == EffectSprite::EmployeePiece || stain.sprite == EffectSprite::Head || stain.sprite == EffectSprite::JanitorCap || stain.sprite == EffectSprite::Helmet || stain.sprite == EffectSprite::RiderHelmet ||
                  stain.sprite == EffectSprite::BrokenCleaver || stain.sprite == EffectSprite::CellPhone || stain.sprite == EffectSprite::Glasses || stain.sprite == EffectSprite::WallDebris || stain.sprite == EffectSprite::PoliceHat || stain.sprite == EffectSprite::InspectorHat ||
                  bodyPiece(stain) || stain.sprite == EffectSprite::RifleShell || stain.sprite == EffectSprite::PistolShell);
  }
  for (const auto& effect : effects.particles) append(effect, !squirting(effect) && !flaming(effect) && !sparkling(effect) && effect.sprite != EffectSprite::Steam);
}

void sprayWound(EffectState& effects, glm::vec2 position, f32 angle) {
  addSquirt(effects, position, angle);
}

void burstOfBlood(EffectState& effects, glm::vec2 position) {
  const Dice dice{effects.random};
  for (i32 index = 0; index < 8; ++index) {
    const auto away = dice.below(360);
    const auto speed = dice.between(2, 3);
    addBloodCloud(effects, position + 5.0F * directionVector(away), away, speed, away, 1);
  }
}

namespace {

// The pose glows over its shadow.
void appendGlowing(std::vector<SpriteDraw>& draws, SpriteDraw pose, glm::vec2 lift, f32 wave) {
  auto shadow = pose;
  shadow.color = 0x80000000;
  draws.push_back(std::move(shadow));
  pose.position += lift;
  draws.push_back(pose);
  pose.white = true;
  pose.color = static_cast<u32>(std::lround((0.1F + 0.1F * wave) * 255)) << 24 | 0x00ffffff;
  draws.push_back(std::move(pose));
}

}

void appendTreasure(std::vector<SpriteDraw>& draws, SpriteDraw pose, f32 phase) {
  const auto wave = std::cos(glm::radians(phase));
  appendGlowing(draws, std::move(pose), glm::vec2(wave - 1), wave);
}

void appendFloating(std::vector<SpriteDraw>& draws, SpriteDraw pose, f32 phase) {
  const auto wave = std::cos(glm::radians(phase));
  appendGlowing(draws, std::move(pose), {0, -std::abs(1.5F * wave)}, wave);
}

void appendLight(std::vector<SpriteDraw>& draws, const EffectState& effects, glm::vec2 position, i32 depth, usize source, f32 flash) {
  auto random = std::minstd_rand(static_cast<u32>(effects.ticks) * 31U + static_cast<u32>(source) * 1'009U + 1);
  random.discard(2);
  const auto radius = std::uniform_real_distribution<f32>(48, 54)(random) + flash;
  constexpr auto size = static_cast<f32>(lightTextureSize);
  const auto level = static_cast<u32>(30 + 2 * flash);
  draws.push_back({.texture = lightTexture, .position = position, .origin = glm::vec2(size * 0.5F),
                   .scale = glm::vec2(radius * 2 / size), .color = 0xff000000 | level * 0x010101, .depth = depth});
}

}
