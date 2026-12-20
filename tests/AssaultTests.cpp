#include "TestSupport.hpp"

#include "scene/Mask.hpp"

namespace openhotline::test {
namespace {

// Walks straight from one point to the next one.
void walkAlong(WalkRun& run, std::initializer_list<glm::vec2> points) {
  for (const auto point : points) {
    for (i32 tick = 0; tick < 400 && glm::distance(run.player().position(), point) > 4; ++tick) run.step({.movement = point - run.player().position()});
    ASSERT_LE(glm::distance(run.player().position(), point), 4) << point.x << ' ' << point.y;
  }
}

TEST_F(MetroTest, FourteenthMorningBeginsInTheGownOfTheHospital) {
  EXPECT_EQ(chapterInfo(Chapter::Assault).intro, RoomId::FourteenthHomeHall);
  WalkRun run(rooms / "rmSequence12.room");
  run.startMission(rooms / "rmSequence13Downstairs.room");
  EXPECT_EQ(run.music(), Music::TurfIntro);
  ASSERT_TRUE(run.player().dateFade()) << "The day begins in the hall";
  const auto street = run.player().position();
  for (i32 tick = 0; tick < 90; ++tick) run.step({.movement = {0, 1}});
  EXPECT_EQ(run.player().position(), street) << "The picture is still black";
  for (i32 tick = 0; tick < 120; ++tick) run.step({});
  EXPECT_LE(run.player().position().y, 224) << "He comes in by himself";
  EXPECT_EQ(run.player().position().x, street.x);
  EXPECT_EQ(bodySprite(run.player()).substr(0, 12), "sprPWalkHosp");
  for (i32 tick = 0; tick < 150; ++tick) run.step({});
  EXPECT_FALSE(run.player().carReady());
  walkAlong(run, {{604, 208}, {380, 208}, {380, 60}});
  for (i32 tick = 0; tick < 200 && run.room().id == RoomId::FourteenthHomeHall; ++tick) run.step({.movement = {1, 0}});
  ASSERT_EQ(run.room().id, RoomId::FourteenthHome);

  EXPECT_EQ(run.music(), Music::TurfIntro);
  EXPECT_FALSE(run.player().state().story->machineOn) << "Nobody has called";
  EXPECT_TRUE(roomDraws(run.player(), "sprGoArrow_").empty());
  for (i32 tick = 0; tick < 40; ++tick) run.step({});
  walkAlong(run, {{550, 60}, {550, 122}, {352, 122}});
  // The tape holds him, wherever he walks against it.
  walkAlong(run, {{330, 230}});
  std::vector<Sound> heard;
  for (i32 tick = 0; tick < 30 && !run.player().state().wardrobe->tearing; ++tick) run.step({.movement = {0, 1}});
  ASSERT_TRUE(run.player().state().wardrobe->tearing);
  EXPECT_EQ(bodySprite(run.player()).substr(0, 11), "sprPRipPoli");
  for (i32 tick = 0; tick < 100 && run.player().state().wardrobe->tearing; ++tick) {
    run.step({.movement = {0, 1}});
    heard.insert(heard.end(), run.sounds().begin(), run.sounds().end());
  }
  EXPECT_EQ(std::ranges::count(heard, Sound::Box), 1);
  EXPECT_FALSE(roomDraws(run.player(), "sprPoliceTapeRipped_").empty());
  walkAlong(run, {{336, 296}, {336, 340}});

  EXPECT_TRUE(roomDraws(run.player(), "sprPlayerJacket_").empty());
  const auto click = [&] {
    run.step({.look = glm::vec2(30, 4)});
    run.step({.look = glm::vec2(30, 4), .attackPressed = true});
  };
  click();
  EXPECT_FALSE(roomDraws(run.player(), "sprPlayerJacket_").empty());
  EXPECT_FALSE(roomDraws(run.player(), "sprPlayerPants_").empty());
  click();
  EXPECT_FALSE(run.player().inventory().order) << "The clothes have only just fallen out";
  for (i32 tick = 0; tick < 12; ++tick) run.step({});
  click();
  EXPECT_TRUE(run.player().inventory().order);
  EXPECT_TRUE(run.noisy());
  EXPECT_EQ(bodySprite(run.player()).substr(0, 12), "sprPWalkUnar");
  EXPECT_TRUE(roomDraws(run.player(), "sprPlayerJacket_").empty());
  EXPECT_FALSE(roomDraws(run.player(), "sprGoArrow_").empty());
  for (i32 tick = 0; tick < 12; ++tick) run.step({});
  EXPECT_FALSE(run.noisy());

  walkAlong(run, {{336, 296}, {336, 230}, {352, 122}, {550, 122}, {550, 60}});
  for (i32 tick = 0; tick < 200 && run.room().id == RoomId::FourteenthHome; ++tick) run.step({.movement = {-1, 0}});
  ASSERT_EQ(run.room().id, RoomId::FourteenthHomeHall);
  EXPECT_FALSE(run.player().dateFade());
  EXPECT_EQ(bodySprite(run.player()).substr(0, 12), "sprPWalkUnar");
  EXPECT_TRUE(run.player().carReady());
  walkAlong(run, {{380, 60}, {380, 210}, {600, 210}});
  const auto& door = run.room().car->doorway;
  for (i32 tick = 0; tick < 400 && !run.chapterTitle(); ++tick) {
    const auto up = (door.top + door.bottom) * 0.5F - run.player().position().y;
    run.step({.movement = std::abs(up) > 4 && run.player().car().phase == CarPhase::Parked ? glm::vec2(0, up) : glm::vec2(1, 0)});
  }
  ASSERT_TRUE(run.chapterTitle());
  EXPECT_EQ(run.chapterTitle()->chapter(), Chapter::Assault);
  EXPECT_EQ(run.music(), Music::Knock);
  for (i32 tick = 0; tick < 2'000 && run.chapterTitle(); ++tick) run.step({});
  EXPECT_EQ(run.room().id, RoomId::PoliceEntrance);
  EXPECT_EQ(run.player().hud().title(), chapterText(Chapter::Assault).street);
}

TEST_F(MetroTest, MasksBringTheRightWeaponToTheStation) {
  const auto starts = [&](const std::filesystem::path& file, i32 mask) {
    const auto room = loadWalkRoom(rooms / file);
    WalkSession player(room, room.spawn);
    player.wearMask(mask);
    player.takeStartWeapon();
    return player.inventory();
  };
  EXPECT_EQ(starts("rmPoliceHQFloor1.room", dennisMask).weapon, WeaponKind::NightStick);
  EXPECT_EQ(starts("rmOfficeEntrance.room", dennisMask).weapon, WeaponKind::Knife);
  EXPECT_EQ(starts("rmPoliceHQFloor1.room", richterMask).weapon, WeaponKind::SilencedUzi);
  EXPECT_EQ(starts("rmPoliceHQFloor1.room", richterMask).ammo, 30);
}

TEST_F(MetroTest, SilencedUziIsQuiet) {
  EXPECT_FALSE(isLoud(WeaponKind::SilencedUzi));
  EXPECT_FALSE(oneHanded(WeaponKind::SilencedUzi));
  const auto room = loadWalkRoom(rooms / "rmTrainstationEntrance.room");
  auto player = movementSession(room, {160, 230});
  WalkSession gunman(room, player.position(), player.state(), {WeaponKind::SilencedUzi, 30});
  i32 shots = 0;
  for (i32 tick = 0; tick < 30; ++tick) {
    gunman.step({.look = glm::vec2(40, 0), .attackHeld = true});
    shots += static_cast<i32>(std::ranges::count(gunman.state().sounds, Sound::Silencer));
    if (gunman.attacking()) EXPECT_TRUE(bodySprite(gunman).starts_with("sprPAttackSilencedUzi_"));
  }
  EXPECT_EQ(shots, 30 - gunman.inventory().ammo);
  EXPECT_GE(shots, 9);
}

TEST_F(MetroTest, ZackWaitsLongerForTheNextKill) {
  const auto window = [](bool patient) {
    MissionScore score;
    score.record(CombatAward::MeleeKillArmedEnemy, {0, 0}, 1);
    score.record(CombatAward::MeleeKillArmedEnemy, {0, 0}, 1);
    i32 steps = 0;
    while (score.advanceCombo(patient) == 0) ++steps;
    return steps;
  };
  EXPECT_EQ(window(false), 120);
  EXPECT_EQ(window(true), 160);
  const auto room = loadWalkRoom(rooms / "rmTrainstationEntrance.room");
  EXPECT_FALSE(room.maskSlipCovers[zackMask].empty());
}

}
}
