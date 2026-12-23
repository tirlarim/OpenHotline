#include "PlayerCombat.hpp"
#include "Angles.hpp"
#include "Gunfire.hpp"
#include "Mask.hpp"
#include "PlayerMovement.hpp"
#include "Results.hpp"
#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <fmt/format.h>
#include <algorithm>
#include <cmath>
#include <limits>

namespace oh {
namespace {

struct AttackTiming {
  i32 firstFrame;
  f32 frameSpeed;
  i32 reload;
};

// scrPlayerShoot: punch, rifle, shotgun, club, pipe, bat, knife, double-barrelled shotgun, pistol, two submachine guns, two cues, axe, night stick, crowbar, drill, pan, two pots,
// the silenced Uzi, trophy and throwing knife.
constexpr AttackTiming bagTiming{1, 0.5F, 20};

constexpr std::array<AttackTiming, weaponSlots> attackTimings{{
    {0, 0.5F, 20}, {0, 0.5F, 2}, {0, 0.5F, 30}, {1, 0.7F, 19}, {1, 0.7F, 22}, {1, 0.7F, 25}, {0, 1, 10}, {0, 0.5F, 8}, {0, 0.5F, 10}, {0, 1, 1}, {0, 1, 2}, {1, 0.7F, 20}, {1, 0.7F, 20}, {1, 0.35F, 30}, {1, 0.7F, 15}, {1, 0.5F, 20}, {1, 0.5F, 20}, {1, 0.5F, 20}, {1, 0.5F, 25}, {1, 0.5F, 25}, {0, 1, 2}, {0, 0.5F, 20}, {1, 0.5F, 20}
}};

// objThrowingWeapon starts in the right hand. It flies faster than other weapons and bounces less.
void throwKnife(Player& player, const PlayerWorld& world, f32 speed, f32 spread) {
  auto position = player.position;
  const auto delta = directionVector(player.facing - 35);
  for (i32 pixel = 0; pixel < 12; ++pixel) {
    const auto target = position + delta;
    if (!combatLineClear(world.room, world.state, position, target)) break;
    position = target;
  }
  const auto direction = player.facing + std::uniform_real_distribution<f32>(-spread, spread)(world.state.random);
  world.state.weapons.push_back(spawnWeaponDrop(player.inventory.weapon, position, direction, speed, 0, world.state.random));
  world.state.weapons.back().used = true;
  world.state.sounds.push_back(Sound::Throw);
}

void changeWeapon(Player& player, const PlayerWorld& world, bool drop) {
  auto next = PlayerInventory{};
  // objWeapon is created only after a moving objWeaponThrow settles.
  const auto pickup = std::ranges::find_if(world.state.weapons, [&](const WeaponDrop& weapon) {
    return weapon.speed == 0 && glm::distance(player.position, weapon.position) < 32;
  });
  if (pickup != world.state.weapons.end()) {
    next = {pickup->kind, pickup->ammo};
    // Rami finds a third more in every gun. In the source the same gun gave more each time that it was thrown.
    if (capacity(player, next.weapon) > magazine(next.weapon) && !pickup->used) next.ammo = std::min(capacity(player, next.weapon), moreAmmo(next.ammo));
    // Only a loaded weapon counts, and only in front of somebody who sees the player. The factor also has everybody else who
    // hunts him.
    if (pickup->ammo > 0 && playerSeen(world.state)) {
      world.score.record(CombatAward::DangerousPickup, pickup->position, exposureFactor(world.state));
    }
    world.score.pickUp(pickup->kind);
    world.state.sounds.push_back(Sound::PickUp);
    world.state.weapons.erase(pickup);
  }

  if (player.inventory.weapon == WeaponKind::ThrowingKnife && !drop) {
    throwKnife(player, world, 10, 5);
  } else if (player.inventory.weapon != WeaponKind::None) {
    const f32 angle = player.facing + (drop ? 90 : 0);
    auto position = player.position;
    const auto delta = directionVector(angle);
    // Advance to the throw origin, stopping at the first solid mask or door.
    for (i32 pixel = 0; pixel < (drop ? 8 : 12); ++pixel) {
      const auto target = position + delta;
      if (!combatLineClear(world.room, world.state, position, target)) break;
      position = target;
    }
    const auto direction = angle + std::uniform_real_distribution<f32>(drop ? -20 : -5, drop ? 20 : 5)(world.state.random);
    const auto speed = drop ? std::uniform_real_distribution<f32>(1, 3)(world.state.random) : 8.0F;
    world.state.weapons.push_back(spawnWeaponDrop(player.inventory.weapon, position, direction, speed, player.inventory.ammo, world.state.random));
    world.state.weapons.back().used = true;
    // Dropping a weapon to the side is silent.
    if (!drop) world.state.sounds.push_back(Sound::Throw);
  }
  player.inventory = next;
  player.attacking = false;
  player.throwsKnife = false;
  // The knives have only pictures for one hand.
  if (next.weapon == WeaponKind::ThrowingKnife) player.scaleY = 1;
}

// The secondary button takes the weapon at his feet and throws the one in his hands. He drops it when he holds the button.
void exchangeWeapon(Player& player, const PlayerWorld& world, const PlayerInput& input) {
  if (input.secondaryReleased) {
    if (player.secondaryHold < Player::dropHoldSteps && player.reload == 0) changeWeapon(player, world, false);
    player.secondaryHold = 0;
  } else if (input.secondaryHeld) {
    if (player.secondaryHold < Player::dropHoldSteps) ++player.secondaryHold;
    if (player.secondaryHold == Player::dropHoldSteps && player.reload == 0) {
      changeWeapon(player, world, true);
      ++player.secondaryHold; // Suppress a second interaction until the button is released.
    }
  } else {
    player.secondaryHold = 0;
  }
}

void attack(Player& player, const PlayerWorld& world, const PlayerInput& input) {
  const auto slot = weaponSlot(player.throwsKnife ? WeaponKind::ThrowingKnife : player.inventory.weapon);
  const auto& timing = player.inventory.briefcase ? bagTiming : attackTimings[slot];
  const auto& frames = player.inventory.briefcase ? world.room.bagAttack : world.room.attacks[slot];
  if (player.attacking) {
    player.attackFrame += timing.frameSpeed;
    if (player.attackFrame >= static_cast<f32>(frames.size())) {
      player.attacking = false;
      if (!player.throwsKnife) player.scaleY = -player.scaleY;
      player.throwsKnife = false;
      if (player.inventory.weapon == WeaponKind::BoilingPot) player.inventory.weapon = WeaponKind::Pot;
    }
  }
  const auto* const gun = playerGun(player.inventory.weapon);
  // A gun fires again only after its animation has ended.
  if ((input.attackHeld || input.attackPressed) && player.reload == 0 && (!gun || (player.inventory.ammo > 0 && !player.attacking))) {
    player.attacking = true;
    player.throwsKnife = player.inventory.weapon == WeaponKind::ThrowingKnife;
    player.attackFrame = static_cast<f32>(timing.firstFrame);
    player.reload = timing.reload;
    if (gun) {
      --player.inventory.ammo;
      player.muzzleLight = gun->light;
      if (isLoud(player.inventory.weapon)) hearShot(world.room, player.position, world.state);
      fireGun(world.room, player.inventory.weapon, player.position, player.facing, player.scaleY, world.state);
    } else if (player.throwsKnife) {
      throwKnife(player, world, 12, 2);
      player.inventory = {};
      player.scaleY = 1;
    } else {
      world.state.sounds.push_back(Sound::Swing);
      if (player.inventory.weapon == WeaponKind::BoilingPot) pourWater(world.room, player.position, player.facing, world.state);
    }
  }
  // The source tests the two forward contact probes while the attack sprite is active.
  if (player.attacking && !gun && !player.throwsKnife) {
    // Every blow breaks a window. Only the water of the pot runs down the glass.
    if (player.inventory.weapon != WeaponKind::BoilingPot) {
      const auto ahead = directionVector(player.facing);
      const bool light = player.inventory.weapon == WeaponKind::Drill || (player.inventory.weapon == WeaponKind::None && !player.strongFists());
      if (breakGlass(world.room, world.state, collisionShape(world.room.playerMask, player.position + 12.0F * ahead), ahead)) shakeCamera(world.state.effects, light ? 2 : 4);
    }
    const auto weapon = playerMelee(world.room, player.position, player.facing, player.inventory, world.state, world.score, player.strongFists());
    if (weapon != player.inventory.weapon) {
      player.inventory.weapon = weapon;
      player.attacking = false;
    }
  }
}

}

void fight(Player& player, const PlayerWorld& world, const PlayerInput& input) {
  if (!player.inventory.briefcase) exchangeWeapon(player, world, input);
  if (input.executePressed) {
    startExecution(player, world);
    if (player.execution || player.shield) return;
  }
  attack(player, world, input);
}

i32 moreAmmo(i32 ammo) {
  return static_cast<i32>(std::ceil(static_cast<f32>(ammo) * 1.33F));
}

i32 capacity(const Player& player, WeaponKind weapon) {
  return player.masked && player.mask == ramiMask ? moreAmmo(magazine(weapon)) : magazine(weapon);
}

bool reachesHiddenLetter(const Player& player, const Room& room, const RoomState& state) {
  const auto& token = room.token;
  return token && !state.letterTaken && overlaps(collisionShape(room.playerMask, player.position), token->bounds);
}

bool takeHiddenLetter(const Player& player, const PlayerWorld& world) {
  const auto& token = world.room.token;
  if (!reachesHiddenLetter(player, world.room, world.state)) return false;
  world.state.letterTaken = true;
  world.state.sounds.push_back(Sound::Letter);
  world.hud.showFind(letterMessage(token->letter));
  return true;
}

const HiddenMask* reachedHiddenMask(const Player& player, const Room& room, const RoomState& state) {
  const auto reaches = [&](const HiddenMask& find, f32 distance) {
    return overlaps(collisionShape(room.playerMask, player.position + distance * directionVector(player.facing)), find.bounds);
  };
  const auto find = std::ranges::find_if(room.hiddenMasks, [&](const HiddenMask& mask) {
    return !state.masksTaken.test(static_cast<usize>(mask.mask)) && (mask.body ? reaches(mask, mask.reach) : reaches(mask, 10) || reaches(mask, 0));
  });
  return find == room.hiddenMasks.end() ? nullptr : &*find;
}

bool takeHiddenMask(const Player& player, const PlayerWorld& world) {
  const auto* find = reachedHiddenMask(player, world.room, world.state);
  if (!find) return false;
  world.state.masksTaken.set(static_cast<usize>(find->mask));
  world.state.sounds.push_back(Sound::Letter);
  world.hud.showFind(fmt::format("\"{}\"", maskInfo(find->mask).name));
  return true;
}

void steamPots(const Player& player, RoomState& state) {
  const auto steam = [&](glm::vec2 position) {
    if (chance(state.effects, 5)) addSteam(state.effects, position);
  };
  if (player.inventory.weapon == WeaponKind::BoilingPot && !player.execution && !player.death) {
    steam(player.position + 11.0F * directionVector(player.facing - 33 * player.scaleY));
  }
  for (const auto& weapon : state.weapons) {
    if (weapon.kind == WeaponKind::BoilingPot && weapon.speed == 0) steam(weapon.position + 3.0F * directionVector(weapon.angle));
  }
}

}
