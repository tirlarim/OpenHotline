#include "Enemy.hpp"

// The picture of an enemy in each of his states.
namespace oh {
namespace {

EnemySprite policeSprite(const EnemyState& enemy) {
  const bool searches = enemy.mode == EnemyMode::Search;
  if (enemy.knockedOut) return EnemySprite::PoliceDown;
  if (enemy.kind == EnemyKind::Brute) {
    return enemy.attacking ? EnemySprite::InspectorAttack : searches ? EnemySprite::InspectorSearch : EnemySprite::Inspector;
  }
  if (enemy.weapon == WeaponKind::Rifle) return searches ? EnemySprite::PoliceSearchRifle : EnemySprite::PoliceRifle;
  if (enemy.weapon == WeaponKind::Shotgun) return searches ? EnemySprite::PoliceSearchShotgun : EnemySprite::PoliceShotgun;
  if (enemy.weapon != WeaponKind::NightStick) return EnemySprite::PoliceUnarmed;
  return enemy.attacking ? EnemySprite::PoliceAttack : searches ? EnemySprite::PoliceSearchStick : EnemySprite::PoliceStick;
}

}

EnemySprite EnemyState::sprite() const {
  if (corpse) return *corpse;
  if (police) return policeSprite(*this);
  if (kind == EnemyKind::Chief) return mode == EnemyMode::Idle ? EnemySprite::ChiefTalk : mode == EnemyMode::Rise ? EnemySprite::ChiefArm : EnemySprite::ChiefShoot;
  if (kind == EnemyKind::Hobo) {
    if (knockedOut) return EnemySprite::HoboKnockedOut;
    if (attacking) return EnemySprite::HoboAttack;
    return weapon == WeaponKind::Bat ? EnemySprite::HoboBat : EnemySprite::HoboUnarmed;
  }
  if (kind == EnemyKind::Officer) return knockedOut ? EnemySprite::OfficerDown : EnemySprite::Officer;
  if (knockedOut) return EnemySprite::KnockedOut;
  if (kind == EnemyKind::Ambusher) return frame > 0 ? EnemySprite::Kneel : EnemySprite::KneelAim;
  if (kind == EnemyKind::Dog) return mode == EnemyMode::Eat ? EnemySprite::DogEat : EnemySprite::Dog;
  if (kind == EnemyKind::Pee) return EnemySprite::Pee;
  if (kind == EnemyKind::Smoke) return EnemySprite::Smoke;
  if (kind == EnemyKind::Briefcase) return EnemySprite::Briefcase;
  if (kind == EnemyKind::Brute) return attacking ? EnemySprite::BruteAttack : mode == EnemyMode::Search ? EnemySprite::BruteSearch : EnemySprite::Brute;
  if (kind == EnemyKind::Doorman) return EnemySprite::Doorman;
  if (kind == EnemyKind::Waiter) return mode == EnemyMode::Aim ? EnemySprite::WaiterGun : tray ? EnemySprite::WaiterTray : EnemySprite::WaiterBottle;
  const bool surrenders = mode == EnemyMode::Surrender;
  if (kind == EnemyKind::EatingGuest) return surrenders ? EnemySprite::EatingSurrender : EnemySprite::EatingGuest;
  if (kind == EnemyKind::CallingGuest) return surrenders ? EnemySprite::CallingSurrender : EnemySprite::CallingGuest;
  if (kind == EnemyKind::ToiletGuest) return surrenders ? EnemySprite::ToiletSurrender : EnemySprite::ToiletGuest;
  if (surrenders) return EnemySprite::GiveUp;
  if (kind == EnemyKind::Sitting) return mode == EnemyMode::Rise ? EnemySprite::Rise : EnemySprite::Sit;
  if (kind == EnemyKind::Drinking) return mode == EnemyMode::Rise ? EnemySprite::Rise : EnemySprite::Drinking;
  if (kind == EnemyKind::Phoning) return EnemySprite::Phoning;
  switch (weapon) {
    case WeaponKind::Club: return attacking ? EnemySprite::AttackClub :
        mode == EnemyMode::Search ? EnemySprite::SearchClub : EnemySprite::Club;
    case WeaponKind::Pipe: return attacking ? EnemySprite::AttackPipe :
        mode == EnemyMode::Search ? EnemySprite::SearchPipe : EnemySprite::Pipe;
    case WeaponKind::Bat: return attacking ? EnemySprite::AttackBat :
        mode == EnemyMode::Search ? EnemySprite::SearchBat : EnemySprite::Bat;
    case WeaponKind::Knife: return attacking ? EnemySprite::AttackKnife :
        mode == EnemyMode::Search ? EnemySprite::SearchKnife : EnemySprite::Knife;
    case WeaponKind::Rifle: return mode == EnemyMode::Search ? EnemySprite::SearchRifle : EnemySprite::Rifle;
    case WeaponKind::Shotgun: return mode == EnemyMode::Search ? EnemySprite::SearchShotgun : EnemySprite::Shotgun;
    case WeaponKind::DoubleBarrel: return mode == EnemyMode::Search ? EnemySprite::SearchDoubleBarrel : EnemySprite::DoubleBarrel;
    case WeaponKind::Pistol: return mode == EnemyMode::Search ? EnemySprite::SearchPistol : EnemySprite::Pistol;
    case WeaponKind::Uzi:
    case WeaponKind::SubmachineGun:
    case WeaponKind::Cue:
    case WeaponKind::BrokenCue:
    case WeaponKind::Axe:
    case WeaponKind::NightStick:
    case WeaponKind::Crowbar:
    case WeaponKind::Drill:
    case WeaponKind::Pan:
    case WeaponKind::BoilingPot:
    case WeaponKind::Pot:
    case WeaponKind::SilencedUzi:
    case WeaponKind::Trophy:
    case WeaponKind::ThrowingKnife:
    case WeaponKind::None: return EnemySprite::Unarmed;
  }
  return EnemySprite::Unarmed;
}

}
