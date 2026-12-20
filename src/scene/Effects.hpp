#pragma once

#include "Collision.hpp"
#include "GmxScene.hpp"

#include <types/types.h>

#include <array>
#include <optional>
#include <random>
#include <vector>

namespace oh {

enum class EnemySprite;

enum class EffectSprite { BloodDrop, BloodSpray, BloodSmoke, BloodStain, BloodPool, ShortSquirt, LongSquirt, Smoke, MaskFront, MaskBack, Vomit, Shell, RifleShell, PistolShell, Steam, Puddle, Shard, Impact, Debris,
  GoreDrop, GoreSmoke, GoreHit, GoreStain, Skin, Brains, BrainChunk, Guts, GoreCut, BulletWound, Limb, Head, Bottle, Tray, Helmet, BrokenCleaver, CellPhone, Glasses, WallDebris, LargeFlame, SmallFlame, TinyFlame, Scorch, PoliceHat, InspectorHat, Spark, SparkDust, SparkLight, Sword, Magazine, RiderHelmet, EmployeePiece, JanitorCap, Count };

// One frame list per EffectSprite.
using EffectArt = std::array<std::vector<SpriteDraw>, static_cast<usize>(EffectSprite::Count)>;

struct Effect {
  EffectSprite sprite;
  glm::vec2 position;
  // The position one step ago, for drawing between two steps.
  glm::vec2 previous;
  f32 direction = 0;
  f32 speed = 0;
  f32 friction = 0;
  f32 angle = 0;
  // Degrees per pixel of movement.
  f32 spin = 0;
  f32 scale = 1;
  f32 frame = 0;
  f32 frameSpeed = 0;
  u32 color = 0xffffffff;
  // A piece of a body falls after this many pixels. A heavy drop stops below this speed.
  f32 limit = 0;
  bool mirrored = false;
};

// Blood, impacts, camera shake and flicker. Effects only change the picture: they have their own random
// numbers, so the same fight plays out the same way with or without them.
struct EffectState {
  std::vector<Effect> particles;
  // Stains, pools and lost masks stay on the floor for the rest of the mission.
  std::vector<Effect> stains;
  std::mt19937 random{0x626c6f6fU};
  i32 ticks = 0;
  f32 shake = 0;
  glm::vec2 shakeOffset{0, 0};
  glm::vec2 previousShakeOffset{0, 0};
  // Remaining steps of the background flash after a bold kill or a combo.
  i32 flash = 0;
  bool comboFlash = false;
  // Steps since the passing train was called, or a negative number.
  i32 trainSteps = -1;
  // The mask of Jones shows more of every wound.
  bool gore = false;
};

void stepEffects(EffectState& effects, const EffectArt& art);

// Sets the strength of the camera shake in GMX units. It fades by 0.5 per step.
void shakeCamera(EffectState& effects, f32 strength);
void flashBackground(EffectState& effects, i32 steps, bool combo);
// A train passes below. It is heard and felt after a short wait.
void startTrainShake(EffectState& effects);
// True in the one step when the train starts to pass.
bool trainPasses(const EffectState& effects);

struct BloodAmount {
  i32 sprays = 8;
  i32 drops = 3;
  i32 clouds = 4;
};

// A hit that draws blood. The direction points away from the attacker.
void spillBlood(EffectState& effects, glm::vec2 position, f32 direction, BloodAmount amount);
void spillBlood(EffectState& effects, glm::vec2 position, f32 direction);

// Single drops that fly from a wound in one direction.
void squirtBlood(EffectState& effects, glm::vec2 position, f32 direction, f32 spread, i32 drops);

// Strikes on an enemy on the ground. The direction points from the body's origin to its head.
void bluntExecutionHit(EffectState& effects, glm::vec2 position, f32 direction, bool last);
// Something long goes through a body.
void pierceBody(EffectState& effects, glm::vec2 wound, i32 squirts);
// Blood from a drill that turns in a body, for one step. There are clouds of it when the drill goes in.
void drillBody(EffectState& effects, glm::vec2 wound, f32 direction, bool first);
// An axe cuts a piece off the body: the head, the upper half or an arm. The number is the frame of the body.
// Returns false if the body stays whole.
bool cutOff(EffectState& effects, i32 frame, glm::vec2 position, f32 direction);
// The same for an employee of the telephone company. The fourth body is whole. The piece is mirrored with its body.
void cutOffEmployee(EffectState& effects, i32 frame, glm::vec2 position, f32 direction, bool mirrored);
// The head of the guest on the toilet flies off.
void behead(EffectState& effects, glm::vec2 position);
// The helmet of the biker breaks and flies to a side, and he loses his cleaver.
void breakHelmet(EffectState& effects, glm::vec2 position, f32 direction);
// The bodyguard loses her sword.
void dropSword(EffectState& effects, glm::vec2 position, f32 direction);
// The biker loses his helmet when he dies of a blow.
void dropHelmet(EffectState& effects, glm::vec2 position, f32 direction);
// The cap of a janitor flies off to any side.
void dropCap(EffectState& effects, glm::vec2 position);
// What the cleaver does to the janitors: the first one bleeds on the floor, and the second one on his feet.
void bleedFromHead(EffectState& effects, glm::vec2 position, f32 direction);
void bleedFromThroat(EffectState& effects, glm::vec2 position, f32 direction);
// A mask slides to the right until it lies still.
void slideMask(EffectState& effects, glm::vec2 position, f32 speed, i32 mask);
// The player throws his mask away for good.
void throwMask(EffectState& effects, glm::vec2 position, i32 mask);
// A tray or a bottle falls and breaks.
void dropCrockery(EffectState& effects, bool tray, glm::vec2 position, f32 direction);
// A phone falls out of a hand and stays on the floor.
void dropPhone(EffectState& effects, glm::vec2 position);
// The glasses of the club owner fly off his face.
void dropGlasses(EffectState& effects, glm::vec2 position, f32 direction);
void cutThroat(EffectState& effects, glm::vec2 position, f32 direction);

// What else a deadly hit tears out with the mask of Jones. It depends on the picture of the body.
void spillGore(EffectState& effects, EnemySprite corpse, i32 frame, glm::vec2 position, f32 direction);

void addBloodPool(EffectState& effects, glm::vec2 position);
// One stain somewhere in a square of this size.
void sprinkleBlood(EffectState& effects, glm::vec2 position, f32 size);
void addBloodCloud(EffectState& effects, glm::vec2 position, f32 direction, f32 speed, f32 angle, f32 scale);
// The mask flies off the head of a player who was hit in this direction.
void dropMask(EffectState& effects, glm::vec2 position, f32 direction, i32 mask);
// The hat of somebody from the police station. Without a speed it flies off his head in about this direction.
void dropHat(EffectState& effects, bool inspector, glm::vec2 position, f32 direction, std::optional<f32> speed = {});
// A ring of sparks and a flash from an electric shocker.
void addSparks(EffectState& effects, glm::vec2 position);
void addVomit(EffectState& effects, glm::vec2 position, f32 angle);
void ejectShell(EffectState& effects, EffectSprite shell, glm::vec2 position, f32 direction);
// Draws something that the player can take: it floats over its shadow and a white glow passes over it.
void appendTreasure(std::vector<SpriteDraw>& draws, SpriteDraw pose, f32 phase);
// Something hidden that the player has noticed jumps over its shadow.
void appendFloating(std::vector<SpriteDraw>& draws, SpriteDraw pose, f32 phase);
// A jet from a wound.
void sprayWound(EffectState& effects, glm::vec2 position, f32 angle);
// Blood flies from this place to all sides.
void burstOfBlood(EffectState& effects, glm::vec2 position);
// Blood sprays from this place to all sides.
void splashBlood(EffectState& effects, glm::vec2 position, i32 drops);
// A splinter of wood that stays where it falls.
void addDebris(EffectState& effects, glm::vec2 position, f32 direction, f32 speed, f32 friction);
// Steam rises from boiling water, or flies away from it at a speed.
void addSteam(EffectState& effects, glm::vec2 position, f32 speed = 0);
void addPuddle(EffectState& effects, glm::vec2 position);
// The whole pot on the face of somebody on the floor.
void addWaterPool(EffectState& effects, glm::vec2 position);
// Happens once in this many steps. The picture has its own luck, so it cannot change the fight.
bool chance(EffectState& effects, i32 steps);
// A bullet hits a wall or a door.
void hitWall(EffectState& effects, glm::vec2 position, f32 direction);
// A bullet stops without a flash.
void addSmoke(EffectState& effects, glm::vec2 position, f32 angle);
// The shards fly out on one side of the panel, away from the shot that goes along a direction.
void shatterGlass(EffectState& effects, const CollisionBox& panel, glm::vec2 along);
// Something heavy drives through a panel. Nothing but splinters is left, and the glass flies only if it was whole.
void crushGlass(EffectState& effects, const CollisionBox& panel, bool whole, glm::vec2 from);
// One small flame, and a ring of them around a fire that starts.
void addFlame(EffectState& effects, glm::vec2 position, f32 direction, f32 speed, f32 friction);
void addFlames(EffectState& effects, glm::vec2 position);
// What a fire leaves on the floor.
void addScorch(EffectState& effects, glm::vec2 position);
// The glass of an aquarium falls out along its right side.
void spillAquarium(EffectState& effects, glm::vec2 position, f32 rotation);
void exhaleSmoke(EffectState& effects, glm::vec2 position, f32 direction);

// A body bleeds once, when it stops sliding.
void bleedCorpse(EffectState& effects, EnemySprite sprite, i32 frame, glm::vec2 position, f32 direction, f32 side);

// Floor stains first, then everything in the air.
void appendEffectDraws(const EffectState& effects, const EffectArt& art, std::vector<SpriteDraw>& draws);
// Standing characters draw a faint circle of 48+random(6) pixels around them in every step. Each one needs a number of its own.
void appendLight(std::vector<SpriteDraw>& draws, const EffectState& effects, glm::vec2 position, i32 depth, usize source, f32 flash = 0);

}
