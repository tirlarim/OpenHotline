#include "EffectArtLoader.hpp"
#include <glm/vec2.hpp>
#include <string_view>

namespace oh::gmx {

void loadEffectArt(const RoomDraft& draft) {
  const auto load = [&](EffectSprite effect, std::string_view sprite, std::string_view object) {
    draft.room.effectArt[static_cast<usize>(effect)] = draft.resources.animation(sprite, draft.resources.object(object).depth);
  };
  load(EffectSprite::BloodDrop, "sprBloodDrop", "objBloodDrop");
  load(EffectSprite::BloodSpray, "sprBloodSplatSmall", "objBloodDrop");
  load(EffectSprite::BloodSmoke, "sprBloodSmoke", "objBloodSmoke");
  load(EffectSprite::BloodStain, "sprBloodSplat", "objBloodSplat");
  load(EffectSprite::BloodPool, "sprBloodPool", "objBloodPool");
  load(EffectSprite::ShortSquirt, "sprBloodSquirt1", "objBloodSquirt");
  load(EffectSprite::LongSquirt, "sprBloodSquirt2", "objBloodSquirt");
  load(EffectSprite::Smoke, "sprSmokeHit", "objSmokeHit");
  load(EffectSprite::Vomit, "sprVomit", "objVomit");
  load(EffectSprite::Shell, "sprShotgunShell", "objShell");
  load(EffectSprite::RifleShell, "sprM16Shell", "objShell");
  load(EffectSprite::PistolShell, "sprUziShell", "objShell");
  load(EffectSprite::Steam, "sprSteamSmoke", "objSteam");
  load(EffectSprite::Puddle, "sprWaterPuddle", "objWaterPuddle");
  load(EffectSprite::Shard, "sprShards", "objShard");
  load(EffectSprite::Impact, "sprHit", "objHit");
  load(EffectSprite::Debris, "sprDebris", "objDoorDebris");
  load(EffectSprite::GoreDrop, "sprBloodDrop2", "objBloodDrop2");
  load(EffectSprite::GoreSmoke, "sprBloodSmoke2", "objBloodSmoke2");
  load(EffectSprite::GoreHit, "sprBloodHit1", "objBloodHit");
  load(EffectSprite::GoreStain, "sprBloodSplat2", "objBloodSplat2");
  load(EffectSprite::Skin, "sprSkinPiece2", "objSkinPiece2");
  load(EffectSprite::Brains, "sprBrains2", "objBrains2");
  load(EffectSprite::BrainChunk, "sprBrainChunk2", "objBrainChunk2");
  load(EffectSprite::Guts, "sprGuts2", "objGuts2");
  load(EffectSprite::GoreCut, "sprCut", "objBloodCut");
  load(EffectSprite::BulletWound, "sprBulletHit", "objBulletHit");
  load(EffectSprite::Limb, "sprEBackSlashedPiece", "objBodyPart");
  load(EffectSprite::Head, "sprFatmanHead", "objBodyPart");
  load(EffectSprite::EmployeePiece, "sprEmployeeDeadPiece", "objBodyPart");
  load(EffectSprite::Helmet, "sprHelmetBroken", "objMCHelmet");
  load(EffectSprite::BrokenCleaver, "sprCleaverDrop", "objMCHelmet");
  load(EffectSprite::WallDebris, "sprWallDebris", "objDebris");
  load(EffectSprite::LargeFlame, "sprFlameBig", "objFlameParticle");
  load(EffectSprite::SmallFlame, "sprFlameSmall1", "objFlameParticle");
  load(EffectSprite::TinyFlame, "sprFlameSmall2", "objFlameParticle");
  load(EffectSprite::Scorch, "sprBombGround", "objBombGround");
  load(EffectSprite::PoliceHat, "sprPoliceHat", "objPoliceHat");
  load(EffectSprite::InspectorHat, "sprInspectorHat", "objPoliceHat");
  load(EffectSprite::Spark, "sprSpark1", "objSpark1");
  load(EffectSprite::SparkDust, "sprSpark2", "objSpark2");
  // The flash of the sparks shrinks in ten steps.
  const auto flashDepth = draft.resources.object("objElectricLight").depth;
  draft.room.effectArt[static_cast<usize>(EffectSprite::SparkLight)].assign(
      10, {.texture = lightTexture, .origin = glm::vec2(static_cast<f32>(lightTextureSize) * 0.5F), .depth = flashDepth});
  draft.resources.addDepth(flashDepth);
  load(EffectSprite::Sword, "sprBGSword", "objMCHelmet");
  load(EffectSprite::RiderHelmet, "sprMCHelmet", "objMCHelmet");
  load(EffectSprite::JanitorCap, "sprJanitorCap", "objMCHelmet");
  load(EffectSprite::Magazine, "sprMag", "objClip");
  load(EffectSprite::Bottle, "sprBreakingBottle", "objWineBottle");
  load(EffectSprite::Tray, "sprFoodTray", "objFoodTray");
  load(EffectSprite::CellPhone, "sprCellPhone", "objCellPhone");
  load(EffectSprite::Glasses, "sprOwnerGlasses", "objMCHelmet");
  load(EffectSprite::MaskFront, "sprMaskDropFront", "objMaskDrop");
  load(EffectSprite::MaskBack, "sprMaskDropBack", "objMaskDrop");
}

}
