#include "MissionBot.hpp"

#include "scene/Angles.hpp"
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

// What the player walks past on his way out of the flat.
constexpr std::initializer_list<glm::vec2> wayOut{{265, 296}, {336, 296}, {336, 230}, {352, 122}, {550, 122}, {550, 60}};

TEST_F(MetroTest, FifteenthMorningLeadsToTheClub) {
  WalkRun run(rooms / "rmSequence14.room");
  EXPECT_EQ(run.music(), Music::DeepCover);
  ASSERT_EQ(run.room().home->papers.size(), 1u);
  EXPECT_EQ(run.room().home->papers.front().note, HomeNote::PoliceFiles);
  EXPECT_FALSE(run.player().state().story->machineOn);
  for (i32 tick = 0; tick < 300; ++tick) run.step({});
  const auto arrows = [&] { return roomDraws(run.player(), "sprArrow_"); };
  ASSERT_EQ(arrows().size(), 1u) << "It points at the files and not at the phone";
  EXPECT_LT(glm::distance(arrows().front().position, glm::vec2(224, 272)), 14);

  // The machine says nothing.
  walkAlong(run, {{472, 384}, {472, 312}, {336, 296}, {265, 296}, {265, 200}, {262, 172}});
  run.step({.look = glm::vec2(0, -24)});
  run.step({.look = glm::vec2(0, -24), .attackPressed = true});
  EXPECT_FALSE(run.player().talking());

  walkAlong(run, {{265, 200}, {240, 264}});
  EXPECT_TRUE(arrows().empty());
  EXPECT_FALSE(run.player().inventory().order);
  run.step({.secondaryPressed = true});
  ASSERT_TRUE(run.player().talking());
  EXPECT_TRUE(run.player().inventory().order);
  finishConversation(run);
  for (i32 tick = 0; tick < 40; ++tick) run.step({.attackPressed = tick % 10 == 0});
  EXPECT_FALSE(run.player().talking()) << "He reads them only once";
  EXPECT_TRUE(arrows().empty());

  walkAlong(run, wayOut);
  for (i32 tick = 0; tick < 200 && run.room().id == RoomId::FifteenthHome; ++tick) run.step({.movement = {-1, 0}});
  ASSERT_EQ(run.room().id, RoomId::FifteenthHomeHall);
  EXPECT_EQ(run.music(), Music::DeepCover);
  walkAlong(run, {{380, 60}, {380, 210}, {600, 210}});
  EXPECT_TRUE(run.player().carReady());
  const auto& door = run.room().car->doorway;
  for (i32 tick = 0; tick < 400 && !run.chapterTitle(); ++tick) {
    const auto up = (door.top + door.bottom) * 0.5F - run.player().position().y;
    run.step({.movement = std::abs(up) > 4 && run.player().car().phase == CarPhase::Parked ? glm::vec2(0, up) : glm::vec2(1, 0)});
  }
  ASSERT_TRUE(run.chapterTitle());
  EXPECT_EQ(run.chapterTitle()->chapter(), Chapter::Vengeance);
  EXPECT_EQ(run.music(), Music::InnerAnimal);
  for (i32 tick = 0; tick < 2'000 && run.chapterTitle(); ++tick) run.step({});
  EXPECT_EQ(run.room().id, RoomId::MafiaClubEntrance);
  EXPECT_EQ(run.player().hud().title(), chapterText(Chapter::Vengeance).street);
}

TEST_F(MetroTest, CarOfTheFifteenthMorningWaitsForTheFiles) {
  WalkRun run(rooms / "rmSequence14.room");
  for (i32 tick = 0; tick < 300; ++tick) run.step({});
  walkAlong(run, {{472, 384}, {472, 312}, {336, 296}});
  walkAlong(run, wayOut);
  for (i32 tick = 0; tick < 200 && run.room().id == RoomId::FifteenthHome; ++tick) run.step({.movement = {-1, 0}});
  ASSERT_EQ(run.room().id, RoomId::FifteenthHomeHall);
  EXPECT_FALSE(run.player().carReady());
  // The player goes back up and reads them.
  walkAlong(run, {{380, 60}});
  for (i32 tick = 0; tick < 200 && run.room().id == RoomId::FifteenthHomeHall; ++tick) run.step({.movement = {1, 0}});
  EXPECT_EQ(run.room().id, RoomId::FifteenthHome);
  EXPECT_FALSE(run.player().state().story->notesRead.any());
}

TEST_F(MetroTest, NightFallsWhenOscarPutsOnHisMask) {
  const auto room = loadWalkRoom(rooms / "rmBossClubFloor1.room");
  EXPECT_FALSE(room.maskSlipCovers[oscarMask].empty());
  // Blue and green are gone everywhere, and all light at the edge.
  const auto dark = [](const WalkSession& player) {
    const auto circle = player.gloom();
    return circle && circle->edgeColor == 0xffffffff && circle->centerColor >> 8 == 0xffffff && (circle->centerColor & 0xff) < 0xff;
  };
  WalkSession player(room, room.spawn);
  EXPECT_FALSE(player.gloom());
  player.chooseMask(UnlockedMasks{}.set(), oscarMask);
  for (i32 tick = 0; tick < 30; ++tick) player.step({});
  EXPECT_FALSE(player.gloom()) << "The menu is bright";
  player.step({.attackPressed = true});
  for (i32 tick = 0; tick < 120 && !player.masked(); ++tick) player.step({});
  ASSERT_TRUE(player.masked());
  EXPECT_FALSE(dark(player)) << "It takes a moment";
  for (i32 tick = 0; tick < 25; ++tick) player.step({});
  EXPECT_TRUE(dark(player));

  // The next floor is dark from the beginning, and nobody wears a mask at home.
  WalkRun run(rooms / "rmBossClubFloor2.room", {.masks = 1U << oscarMask, .mask = oscarMask});
  EXPECT_TRUE(dark(run.player()));
  WalkRun home(rooms / "rmSequence14.room", {.masks = 1U << oscarMask, .mask = oscarMask});
  home.step({});
  EXPECT_FALSE(home.player().gloom());
}

TEST_F(MetroTest, OpenSafeHasThrownItsPapersOnTheFloor) {
  const auto room = loadWalkRoom(rooms / "rmBossClubFloor3.room");
  const auto& draws = room.scenery.draws;
  // The first of two is the shadow.
  const auto find = [&](std::string_view name) { return *std::ranges::find_last(draws, std::filesystem::path(name), &SpriteDraw::texture).begin(); };
  const auto safe = find("sprClubSafe_0");
  const auto papers = find("sprClubSafePapers_0");
  EXPECT_EQ(papers.position, safe.position);
  EXPECT_GT(papers.depth, safe.depth) << "The safe stands on them";
}

}
}
