#pragma once
#include "Player.hpp"
#include "PlayerInput.hpp"
#include <types/types.h>
#include <glm/vec2.hpp>
#include <vector>

namespace oh {

struct CollisionShape;
struct Ground;
struct HiddenMask;
struct PlayerWorld;
struct Room;
struct RoomState;
struct SpriteDraw;

// What the player can do to others, and what they do to him. Nothing here knows a scene.

// One step of his hands: he takes, throws and uses his weapon, or begins to finish somebody.
void fight(Player& player, const PlayerWorld& world, const PlayerInput& input);
// The most shots that a gun has for this player.
// What Rami makes of a number of shots, from scrPatchAmmo_ExtraPerk.
i32 moreAmmo(i32 ammo);
i32 capacity(const Player& player, WeaponKind weapon);
// Lets go of the weapon in the hands. It falls to the left for a positive side.
void letGoOfWeapon(Player& player, RoomState& state, f32 side);
bool takeHiddenLetter(const Player& player, const PlayerWorld& world);
bool takeHiddenMask(const Player& player, const PlayerWorld& world);
// The same without taking anything, for the buttons of the touch screen.
bool reachesHiddenLetter(const Player& player, const Room& room, const RoomState& state);
const HiddenMask* reachedHiddenMask(const Player& player, const Room& room, const RoomState& state);
// Steam rises from every pot of boiling water.
void steamPots(const Player& player, RoomState& state);

void startExecution(Player& player, const PlayerWorld& world);
void stepExecution(Player& player, const PlayerWorld& world, bool attackPressed);
// An enemy on his feet, from behind, and one who crawls away. Both return false if nobody is there.
bool cutThroatOfEnemy(Player& player, const PlayerWorld& world);
bool snapNeckOfCrawler(Player& player, const PlayerWorld& world);
// One step of these two. Returns true when the victim is dead.
bool stepAmbush(Player& player, const PlayerWorld& world);
// The animation of the execution. Some have the victim in their pictures, for the others he has one of his own.
const std::vector<SpriteDraw>& executionFrames(const Player& player, const Room& room, const RoomState& state);
// What touches the doors and the flames of the bomb: his small mask, or during an execution all that its picture shows.
CollisionShape touchingShape(const Player& player, const Room& room, const RoomState& state);

void takeShield(Player& player, const PlayerWorld& world, usize enemy);
void dropShield(Player& player, const PlayerWorld& world, EnemySprite sprite, i32 frame, f32 direction, f32 speed);
void stepShield(Player& player, const PlayerWorld& world, const PlayerInput& input);
void moveWithShield(Player& player, const Ground& ground, glm::vec2 direction);
void takeBulletsWithShield(Player& player, const PlayerWorld& world, const BulletHit& hit);

// One bullet kills three times out of four, or every other time if it hits the biker. The next one always does.
void takeBullets(Player& player, const PlayerWorld& world, const BulletHit& hit);
void die(Player& player, const PlayerWorld& world, const EnemyHit& hit);
void fall(Player& player, const Room& room, RoomState& state, usize sprite, usize frame, f32 direction, f32 speed, f32 scaleY);
// The dog follows the body until it lies still, and then it eats.
void feedDogs(const Player& player, RoomState& state);

}
