#include "CreateEvents.hpp"
#include <algorithm>
#include <array>
#include <cmath>

namespace oh::gmx {
namespace {

// Furniture that stands in one of its first frames without any other change.
struct Variety {
  std::string_view object;
  f32 frames;
};

constexpr std::array varieties{
    Variety{"objToilet", 3}, Variety{"objSubwayBench", 3}, Variety{"objSubwayBenchV", 3}, Variety{"objLamps", 5},
    Variety{"objBeds", 7}, Variety{"objBigTable", 7}, Variety{"objPizzaTable", 7}, Variety{"objPizzaCounter", 7},
    Variety{"objPizzaRegister", 7}, Variety{"objRegister", 7}, Variety{"objShelves", 4}, Variety{"objVinylPlayer", 3},
    Variety{"objFridge", 3}, Variety{"objDoubleFridge", 3}, Variety{"objStoreFridge", 3}, Variety{"objStorePapers", 100},
    Variety{"objKitchenSink", 5}, Variety{"objMicrowave", 2}, Variety{"objTub", 2}, Variety{"objDrawerH24", 100},
    Variety{"objDrawerV24", 100}, Variety{"objVHSRackH", 100}, Variety{"objVHSRackV", 100}, Variety{"objNiklasFridge", 100}, Variety{"objJacuzzi", 2},
    Variety{"objRichTable", 7}, Variety{"objBarTable", 7}, Variety{"objTrophyHead", 9}, Variety{"objTableBarricade", 7}, Variety{"objReceptionDesk", 7}, Variety{"objCellSink", 2},
    Variety{"objCopyMachine", 5}, Variety{"objFileCabinetOffice", 4}, Variety{"objHotelNightStandLight", 4}, Variety{"objMinibar", 6},
    Variety{"objHotelNightStand", 5}, Variety{"objVendingMachine", 9}, Variety{"objHospitalPlant", 2}, Variety{"objCandleTable", 3},
    Variety{"objOfficeDesk", 9}, Variety{"objWorkerdDead", 12}, Variety{"objEmployeeDeadWall", 12}, Variety{"objDrugCabinet", 3}, Variety{"objCyanPlant", 2},
    Variety{"objGymBench", 5}, Variety{"objSaunaBench", 5}, Variety{"objMassageTable", 3}, Variety{"objSaunaCounter", 7},
    Variety{"objHospitalBed", 6}, Variety{"objHospitalBedStand", 9}, Variety{"objWheelChair", 9}, Variety{"objHandicapToilet", 3}, Variety{"objHospitalCurtains", 5},
    Variety{"objGargoyle", 4}, Variety{"objXray", 4}, Variety{"objExamTable", 4}, Variety{"objHospitalLocker", 2}, Variety{"objHospitalCupboard", 4},
    Variety{"objHospitalDesk", 5}, Variety{"objHospitalSofaV", 4}, Variety{"objHospitalSofaH", 4}, Variety{"objHospitalStaffSofa", 9},
    Variety{"objHospitalStaffTable", 9}, Variety{"objHospitalStaffMicro", 9},
    Variety{"objPoliceDesk", 6}, Variety{"objPoliceDeskPuter", 6}, Variety{"objInterrogationTable", 6}, Variety{"objPoliceSofa", 2}, Variety{"objFileCabinet", 100},
    Variety{"objPhone2", 3}, Variety{"objPoliceFrontDesk", 9}, Variety{"objPoliceEntryDesk", 9}, Variety{"objCellBed", 9}, Variety{"objCellToilet", 2},
    Variety{"objGoldenBarBooth", 9}, Variety{"objSmallTable", 5},
    Variety{"objShittyBarTable", 7}, Variety{"objNoodleTable", 3}, Variety{"objBlackTub", 2},
    Variety{"objClubRegister", 7}, Variety{"objToolTable", 9},
    Variety{"objBowlingEnd", 3}, Variety{"objLaneStart", 3}, Variety{"objHighballBooth", 4}, Variety{"objHighballBoothBlack", 4}, Variety{"objSquareTable", 5}, Variety{"objEuroFenceH", 3},
    Variety{"objEuroFenceV", 3}, Variety{"objEuroIce", 2}, Variety{"objEuroTrash", 2}};

// Small things that lie on the floor in every direction.
constexpr std::array litter{
    Variety{"objPizza", 5}, Variety{"objVinylRecord", 7}, Variety{"objShirts", 12}, Variety{"objJackets", 8},
    Variety{"objPlant", 1}, Variety{"objBarPlant", 1}, Variety{"objBarStool", 1}, Variety{"objToyBall", 8}, Variety{"objToyLego", 8}, Variety{"objToyBear", 8},
    Variety{"objToyTurtle", 8}, Variety{"objToyM16", 1}, Variety{"objToyMP5", 1}, Variety{"objVHSTape", 12}, Variety{"objPelletPlant", 2}, Variety{"objShoes", 12},
    Variety{"objUnderwear", 12}, Variety{"objEmployeeDead", 1}, Variety{"objEmployeeDeadPiece", 1}, Variety{"objCeoDead", 12}, Variety{"objPhoneHomPainting", 12}, Variety{"objTowels", 12}, Variety{"objLaundryBasket", 1}, Variety{"objShell", 1},
    Variety{"objWhiteBarStool", 1}, Variety{"objCouchCushion", 1}, Variety{"objMCSkateboard", 2}};

}

CreateLook createLook(std::string_view object, glm::vec2 position, std::mt19937& random) {
  // GML random(n) returns a real number below n.
  const auto below = [&](f32 limit) { return std::uniform_real_distribution<f32>(0, limit)(random); };
  const auto pick = [&](f32 count) { return std::floor(below(count)); };
  if (object == "objBurningTrashcan") {
    const auto frame = below(10);
    return {.frame = frame, .frameSpeed = 0.17F + below(0.06F)};
  }
  if (object == "objTrashcan") return {.frame = 1 + pick(4)};
  if (object == "objTrashbag") {
    const auto rotation = below(360);
    const auto frame = pick(3);
    // Flies circle over every third bag.
    if (std::round(below(3)) == 2) return {.sprite = "sprOpenTrashbag", .frame = frame, .frameSpeed = 0.25F, .rotation = rotation};
    return {.frame = frame, .rotation = rotation};
  }
  if (object == "objClotheslineH" || object == "objClotheslineV") {
    const auto frame = pick(9);
    const bool second = below(2) < 1;
    if (object == "objClotheslineH") return {.sprite = second ? "sprClotheslineH2" : "sprClotheslineH1", .frame = frame, .frameSpeed = 0.1F};
    return {.sprite = second ? "sprClotheslineV2" : "sprClotheslineV1", .frame = frame, .frameSpeed = 0.1F};
  }
  if (object == "objWindowV" && position.x < 0.5F) return {.sprite = "sprWindowLeft"};
  if (object == "objWindowH" && position.y > 0.5F) return {.sprite = "sprWindowDown"};
  if (object == "objFan") return {.frameSpeed = 0.5F};
  if (object == "objNeonSign") return {.frameSpeed = 1};
  // The arcade machine plays its demo after every few seconds.
  if (object == "objLoneSurvivor") return {.frameSpeed = 0.15F, .pause = 300};
  if (object == "objTable") return {.frame = 1 + pick(4)};
  // Flowers and a candle. The project of version 1.1 leaves a table bare if weapons lie on it. The room gives such a table its frame.
  if (object == "objRestaurantTable") return {.frame = 1 + pick(4)};
  if (object == "objPizzaOven") return {.frame = pick(7), .frameSpeed = 0.2F};
  // The pizzas do not move, but their glass is drawn over them like an animation.
  if (object == "objPizzaDisplay") return {.frameSpeed = 0.2F};
  // The guest takes a bite every ten seconds or so.
  if (object == "objOscar") return {.frameSpeed = 0.15F, .pause = 600};
  if (object == "objHomelessBed") return {.rotation = -5 + below(10)};
  if (object == "objComputer") return {.frameSpeed = 1};
  if (object == "objRasmus" || object == "objScattle") return {.frameSpeed = 0.135F};
  if (object == "objMonitors") return {.frameSpeed = 0.35F};
  // The men in front of the second store. Three of them move only once in a while.
  if (object == "objETauntChain") return {.frameSpeed = 0.35F};
  if (object == "objETauntPipe") return {.frameSpeed = 0.15F};
  if (object == "objETauntBat" || object == "objETauntSmoke") return {.frameSpeed = 0.15F, .pause = 175};
  if (object == "objVictimWall") return {.frameSpeed = 0.15F, .pause = 350};
  // She also keeps still for a while. The loader repeats her pictures.
  if (object == "objMCDate") return {.frameSpeed = 0.1F, .pause = 150};
  // The bottle floats in the aquarium: merge_color(c_white, c_aqua, 0.5).
  if (object == "objMCBottle") return {.rotation = below(360), .color = 0xffffff80, .depth = -1};
  if (object == "objGirlfriendBathroom") return {.frameSpeed = 0.1F};
  // The girl on the couch eats, and the dead man in the kitchen does the same.
  if (object == "objGirlfriendEat") return {.frameSpeed = 0.15F, .pause = 450};
  if (object == "objFatCorpseEat") return {.frameSpeed = 0.125F};
  if (object == "objBuddha") return {.frameSpeed = 0.15F};
  if (object == "objArcadeCabinet") return {.frame = below(3), .frameSpeed = 0.5F};
  // The screens of the fair flicker with every step.
  if (object == "objEuroPodH" || object == "objEuroPodV") return {.frame = below(3), .frameSpeed = 1};
  if (object == "objAndersDesk") return {.frameSpeed = 0.25F};
  if (object == "objCeoTable") return {.frameSpeed = 0.35F};
  if (object == "objPhoneHomSafe") return {.frameSpeed = 0.2F};
  if (object == "objDJ") return {.frameSpeed = 0.1F};
  if (object == "objRecordPlayer") return {.frameSpeed = 0.25F};
  if (object == "objPaperbin") return {.frame = 1 + pick(4)};
  if (object == "objJanitorClean" || object == "objJanitorVacuum") return {.frameSpeed = 0.085F};
  // The second picture shows the water.
  if (object == "objPool") return {.frame = 1};
  // Its object has a picture without water, which is only the mask.
  if (object == "objBoss4Pool") return {.sprite = "sprBoss4Pool"};
  // They lie flat on the floor. The source means to paint them on it, and bodies and masks vanished below them.
  if (object == "objGolfCourt" || object == "objPhoneHom") return {.depth = 999};
  if (object == "objWetSpot") return {.color = 0x80ffffff};
  if (object == "objWaterPuddle") return {.frame = pick(12), .color = 0x80ffffff};
  if (object.starts_with("objSewerWater")) return {.frameSpeed = 0.25F};
  if (object == "objSewerFall1") return {.sprite = "sprSewerFall1Water", .frameSpeed = 0.25F};
  if (object == "objSewerFall2") return {.sprite = "sprSewerFall2Water", .frameSpeed = 0.25F};
  if (object == "objSewerTapes") return {.frameSpeed = 0.15F};
  if (object == "objJanitorComputer") return {.frameSpeed = 0.5F};
  if (object == "objFountain") return {.frameSpeed = 0.25F};
  if (object == "objJukebox") return {.frameSpeed = 0.2F};
  if (object == "objSaunaFountain" || object == "objOldFountain") return {.frameSpeed = 0.11F};
  if (object == "objBossFountain") return {.frameSpeed = 0.25F};
  if (object == "objEnormousFountain") return {.frameSpeed = 0.125F};
  if (object == "objCandleTableBurning" || object == "objChineseFishtank") return {.frameSpeed = 0.2F};
  if (object == "objChineseLight") return {.frameSpeed = 0.5F};
  if (object == "objFryingKitchen") return {.frameSpeed = 0.2F};
  if (object == "objWokKitchen" || object == "objGoldenCat" || object == "objMCAquarium" || object == "objClawMachine") return {.frameSpeed = 0.15F};
  if (object == "objChineseLightBlue" || object == "objCarcade") return {.frameSpeed = 0.5F};
  if (object == "objMCComputer") return {.frameSpeed = 0.35F};
  if (object == "objHeater" || object == "objSolarium") return {.frameSpeed = 0.1F};
  // Half of the lockers are closed, and one in four of the others.
  if (object == "objGymLocker") {
    const auto frame = pick(4);
    return {.frame = below(1) < 0.5F ? 0 : frame};
  }
  if (object == "objNigelScream") return {.frameSpeed = 0.15F};
  if (object == "objEirik") return {.frameSpeed = 0.1F};
  // These guests move only once in a while.
  if (object == "objSunAraw") return {.frameSpeed = 0.3F, .pause = 600};
  if (object == "objCoconuts") return {.frameSpeed = 0.1F, .pause = 600};
  if (object == "objPerturbator" || object == "objJasper") return {.frameSpeed = 0.1F, .pause = 1'100};
  if (object == "objElliott") return {.frameSpeed = 0.125F, .pause = 175};
  // The bowling alley. Its candles do not burn in step, and its laptops flicker like the other computers.
  if (object == "objVenusCandle") {
    const auto frame = below(6);
    return {.frame = frame, .frameSpeed = 0.2F + below(0.1F)};
  }
  if (object == "objKaraokeMachine") return {.frameSpeed = 1};
  if (object == "objLaptopTable") {
    const auto rotation = 180 * pick(2);
    const auto mirror = [&] { return 1 - 2 * pick(2); };
    const auto across = mirror();
    return {.frameSpeed = 1, .rotation = rotation, .scale = {across, mirror()}};
  }
  // He takes a puff now and then.
  if (object == "objBrandon") return {.frameSpeed = 0.1F, .pause = 980};
  // It is only a drawing on the floor. In the source it covers the dead and the weapons that lie there.
  if (object == "objVenuspatrolChalk") return {.depth = 999};
  if (object == "objDogPetCorpse") return {.frameSpeed = 0.085F};
  if (object == "objDrugSafe") return {.frameSpeed = 0.2F};
  if (object == "objDrugTable") return {.frameSpeed = 0.5F};
  // The boxes and crates of the drug dealers do not stand quite straight.
  if (object == "objCocaineBox" || object == "objCocaineCrate") {
    const auto frame = pick(7);
    return {.frame = frame, .turn = -4 + below(8)};
  }
  if (object == "objHospitalReception") return {.frame = pick(4), .frameSpeed = 0.5F};
  if (object == "objTVWallMounted") return {.frameSpeed = 1};
  if (object == "objPhoneRecorder") return {.frameSpeed = 0.15F};
  if (object == "objPhone1") return {.frameSpeed = 0.2F};
  if (object == "objSurveillanceCenter" || object == "objEvidenceTable") return {.frameSpeed = 0.5F};
  if (object == "objVHSCounter") return {.frame = pick(7), .frameSpeed = 0.5F};
  // Half transparent splinters, some of them aqua and the small ones black.
  if (object == "objShard" || object == "objTinyShard") {
    const auto frame = pick(11);
    return {.frame = frame, .rotation = below(360), .color = object == "objShard" ? 0x80ffff00 : 0x80000000, .depth = 999};
  }
  if (object == "sprVHSDoorMat") {
    const auto frame = pick(12);
    return {.frame = frame, .rotation = -3 + below(6)};
  }
  if (const auto* const thing = std::ranges::find(varieties, object, &Variety::object); thing != varieties.end()) {
    return {.frame = pick(thing->frames)};
  }
  if (const auto* const thing = std::ranges::find(litter, object, &Variety::object); thing != litter.end()) {
    const auto frame = pick(thing->frames);
    return {.frame = frame, .rotation = below(360)};
  }
  return {};
}

std::optional<glm::vec2> shadowOffset(std::string_view object, bool furniture) {
  if (object == "objPizzaDisplay" || object == "objPlayerLivingRoomTable" || object == "objSunChair") return glm::vec2(1, 2);
  if (object.starts_with("objPellets")) return std::nullopt;
  if (object == "objJanitorClean" || object == "objJanitorVacuum" || object == "objStroller" || object == "objHatRack" ||
      object == "objDogPetCorpse" || object == "objLaundryBasket" || object == "objGirlfriendDead" || object == "objFancyBar" || object == "objTruck" || object == "objClawMachine" || object == "objShittyBar" || object == "objShittyBarShelf" || object.starts_with("objGoldenBar")) return glm::vec2(1, 1);
  if (object == "objPeterCloset") return std::nullopt;
  if (object == "objMCDate") return glm::vec2(1, 1);
  if (object == "objSacrifice" || object == "objWileyWiggins") return glm::vec2(1, 1);
  if (object == "objFatCorpseEat") return glm::vec2(1, 1);
  if (object == "objWindowH" || object == "objWallSoftH") return glm::vec2(0, 3);
  if (object == "objJukebox") return glm::vec2(1, 2);
  if (object == "objDreamPeople" || object == "objNigelScream" || object == "objEirik" || object == "objVictimWall" || object.starts_with("objETaunt")) return glm::vec2(1, 1);
  if (object == "objWallSoftV") return glm::vec2(3, 0);
  if (furniture || object == "objClotheslineH" || object == "objClotheslineV" || object == "objVinylPlayer" || object == "objVomitBucket" ||
      object == "objComputer" || object == "objToyM16" || object == "objToyMP5" || object == "objTrophyHead" || object == "objHospitalPlant" || object == "objManholePipe" || object == "objPelletPlant" || object == "objGirlfriendSit" || object == "objCyanPlant" || object == "objTVWallMounted") return glm::vec2(2, 3);
  return std::nullopt;
}

}
