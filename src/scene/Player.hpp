#pragma once

#include "Enemy.hpp"
#include "Mask.hpp"

#include <types/types.h>

#include <glm/vec2.hpp>

#include <optional>

namespace oh {

// The player himself: where he is, what he holds and what he is doing. The scenes keep their own state about him.
struct Player {
  // Knocked-out enemies die by a weapon or by fists. The other two have animations of their own.
  enum class ExecutionStyle : u8 { Finish, Throat, Snap };

  struct Execution {
    usize target;
    f32 frame;
    f32 hurt = 0;
    i32 targetHurt = 0;
    i32 punches = 0;
    glm::vec2 previousPosition;
    ExecutionStyle style = ExecutionStyle::Finish;
    // The weapon that Willem takes from the victim.
    PlayerInventory loot = {};
    // How the biker does it.
    WeaponKind blow = WeaponKind::None;
  };

  // An enemy whom the player holds in front of himself.
  struct Shield {
    usize enemy;
    i32 strength;
    f32 stride = 0;
    // The frames of a shot and of breaking his neck.
    std::optional<f32> shot;
    std::optional<f32> snap;
    // Steps until the dead body falls.
    std::optional<i32> fallDelay;
    bool blasted = false;
    i32 lastBullets = 0;
  };

  struct Death {
    usize sprite;
    usize frame;
    f32 direction;
    f32 speed;
    f32 scaleY;
    bool shot = false;
    // Flames cover him.
    bool burning = false;
  };

  glm::vec2 position{0, 0};
  glm::vec2 velocity{0, 0};
  f32 facing = 0;
  f32 strideDirection = 0;
  f32 stride = 0;

  PlayerInventory inventory;
  i32 reload = 0;
  bool attacking = false;
  // His hand is empty, but the arm still moves.
  bool throwsKnife = false;
  f32 attackFrame = 0;
  f32 scaleY = 1;
  // How long he holds the secondary button. After so many steps he drops his weapon.
  i32 secondaryHold = 0;
  static constexpr i32 dropHoldSteps = 20;
  // Brightens the light around him after a shot.
  f32 muzzleLight = 0;
  // The index of the enemy that he aims at without the mouse.
  std::optional<usize> lock;
  std::optional<Execution> execution;
  std::optional<Shield> shield;

  i32 mask = richardMask;
  bool masked = true;
  // The animation frame of pulling the mask on.
  std::optional<f32> maskSlip;
  // Single bullets that he has survived since he put on his mask.
  i32 wounds = 0;
  static constexpr i32 maxWounds = 2;
  bool invulnerable = false;
  std::optional<Death> death;
  // The first murder by hand makes him sick. Steps until then, and the animation frame after that.
  // He has put the letters of the secret sentence together, so the biker knows the password of the janitors.
  bool knowsPassword = false;
  std::optional<i32> sicknessDelay;
  std::optional<f32> vomitFrame;

  // Tony kills with one punch and finishes with one blow.
  bool strongFists() const { return masked && mask == tonyMask; }
  // Nigel walks to the wrong side.
  bool reversed() const { return masked && mask == nigelMask; }
  // George looks twice as far.
  f32 viewReach() const { return masked && mask == georgeMask ? 2.0F : 1.0F; }
  f32 walkSpeed() const { return !masked ? 3.0F : mask == brandonMask ? 4.0F : mask == grahamMask ? 3.5F : 3.0F; }
  // He holds somebody by the throat or by the neck, and bullets pass him.
  bool ambushes() const { return execution && execution->style != ExecutionStyle::Finish; }
};

}
