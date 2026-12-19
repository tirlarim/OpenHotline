#include "MissionBot.hpp"

#include "scene/Angles.hpp"
#include "scene/Mask.hpp"

namespace openhotline::test {
namespace {

class OfficeTest : public MetroTest {
protected:
  // Leaves nobody alive on this floor.
  static WalkRoomState emptied(const WalkRoom& room) {
    auto state = WalkSession(room, room.spawn).state();
    for (auto& enemy : state.enemies) enemy.active = false;
    return state;
  }

  // Steps into the elevator at the lower end of the floor and waits there.
  static void ride(WalkRun& run, RoomId next) {
    for (i32 tick = 0; tick < 300 && run.room().id != next; ++tick) run.step({.movement = {0, tick < 40 ? 1.0F : 0.0F}});
    ASSERT_EQ(run.room().id, next);
  }

  static constexpr glm::vec2 cabin{464, 488};
};

// Walks straight from one point to the next one.
void walkAlong(WalkRun& run, std::initializer_list<glm::vec2> points) {
  for (const auto point : points) {
    for (i32 tick = 0; tick < 400 && glm::distance(run.player().position(), point) > 4; ++tick) {
      run.step({.movement = run.player().talking() ? glm::vec2(0) : point - run.player().position(), .attackPressed = run.player().talking() && tick % 15 == 0});
    }
    ASSERT_LE(glm::distance(run.player().position(), point), 4) << point.x << ' ' << point.y;
  }
}

TEST_F(MetroTest, TwelfthMorningHasADeadManInTheKitchen) {
  WalkRun run(rooms / "rmSequence12.room");
  EXPECT_EQ(run.music(), Music::DeepCover);
  EXPECT_TRUE(run.room().home->papers.empty());
  EXPECT_GT(roomDraws(run.player(), "sprGirlfriendEating_").size(), 0u);
  EXPECT_GT(roomDraws(run.player(), "sprFatCorpseEat_").size(), 0u);
  for (i32 tick = 0; tick < 300; ++tick) run.step({});
  EXPECT_FALSE(run.player().talking()) << "He does not see the player in the bedroom";
  walkAlong(run, {{472, 384}, {472, 312}});
  for (i32 tick = 0; tick < 100 && !run.player().talking(); ++tick) run.step({.movement = {0, -1}});
  ASSERT_TRUE(run.player().talking());
  const auto place = run.player().position();
  EXPECT_LT(glm::distance(place, run.room().kitchenCorpse->position), 80);
  finishConversation(run);
  EXPECT_FALSE(run.player().inventory().order);
  walkAlong(run, {{472, 296}, {336, 296}, {265, 296}, {262, 204}, {262, 172}});
  EXPECT_FALSE(run.player().talking()) << "He speaks only once";
  run.step({.look = glm::vec2(0, -24)});
  run.step({.look = glm::vec2(0, -24), .attackPressed = true});
  ASSERT_TRUE(run.player().talking());
  EXPECT_TRUE(run.player().inventory().order);
  finishConversation(run);
  walkAlong(run, {{262, 204}, {265, 296}, {336, 296}, {336, 230}, {352, 172}});
}

TEST_F(MetroTest, ThirdVisitToTheBarEndsTheTwelfthChapter) {
  WalkRun run(rooms / "rmBar3.room");
  EXPECT_EQ(chapterOf(run.room().id), Chapter::Deadline);
  EXPECT_EQ(run.music(), Music::Daisuke);
  const auto& table = run.room().deadTable->frames;
  const auto pose = [&] { return roomDraws(run.player(), "sprDeadGuysTable_").back().texture; };
  walkAlong(run, {{500, 224}});
  EXPECT_FALSE(run.player().talking()) << "The dead are quiet at first";
  walkAlong(run, {{424, 200}, {424, 80}});
  run.step({.attackPressed = true});
  ASSERT_TRUE(run.player().talking());
  EXPECT_LT(glm::distance(viewOffset(run.player(), run.player().position()), glm::vec2(0)), 60);
  finishConversation(run);
  for (i32 tick = 0; tick < 60; ++tick) run.step({.secondaryPressed = tick % 10 == 0});
  EXPECT_FALSE(run.player().talking());
  EXPECT_FALSE(run.player().state().story->giftTaken) << "There is no drink this time";
  EXPECT_EQ(pose(), table.front().texture);
  walkAlong(run, {{424, 224}});
  for (i32 tick = 0; tick < 60 && !run.player().talking(); ++tick) run.step({.movement = {1, 0}});
  ASSERT_TRUE(run.player().talking());
  for (i32 tick = 0; tick < 40; ++tick) run.step({});
  EXPECT_EQ(pose(), table[5].texture) << "The men look up";
  finishConversation(run);
  for (i32 tick = 0; tick < 40; ++tick) run.step({});
  EXPECT_EQ(pose(), table.front().texture);
  for (i32 tick = 0; tick < 400 && !run.drive(); ++tick) run.step({.movement = {1, 0}});
  ASSERT_TRUE(run.drive());
  for (i32 tick = 0; tick < 400 && !run.finished(); ++tick) run.step({});
  EXPECT_TRUE(run.finished()) << "Nothing after the twelfth chapter is ported yet";
}

TEST_F(MetroTest, ShotsOfPeterAreHeardOnlyNearby) {
  const auto room = loadWalkRoom(rooms / "rmTrainstationEntrance.room");
  ASSERT_FALSE(room.maskSlipCovers[peterMask].empty());
  constexpr glm::vec2 place{160, 230};
  const auto comes = [&](i32 mask, f32 distance) {
    auto state = WalkSession(room, place).state();
    for (auto& enemy : state.enemies) enemy.active = false;
    auto& guard = state.enemies.front();
    guard = spawnEnemy({EnemyKind::Guard, place + glm::vec2(distance, 0), 0}, state.random);
    // He does not look around before he hears the shot.
    guard.checkDelay = 600;
    WalkSession player(room, place, std::move(state), {.weapon = WeaponKind::Rifle, .ammo = 24}, 180);
    player.wearMask(mask);
    player.step({.look = glm::vec2(-60, 0), .attackPressed = true});
    return player.state().enemies.front().alerted();
  };
  EXPECT_TRUE(comes(richardMask, 130));
  EXPECT_FALSE(comes(peterMask, 130));
  EXPECT_TRUE(comes(peterMask, 80));
}

TEST_F(OfficeTest, ElevatorPastTheEdgeOfTheRoomTakesThePlayerToItsMiddle) {
  WalkRun run(rooms / "rmOfficeEntrance.room");
  run.setTrial(WalkSession(run.room(), {464, 430}, emptied(run.room())));
  ride(run, RoomId::OfficeFloor2);
  EXPECT_LT(glm::distance(run.player().position(), cabin), 3);
  EXPECT_FALSE(run.player().ride());
  // A sentry looks at the door from the other side. A shot out of the cabin hits him.
  auto state = run.player().state();
  for (auto& enemy : state.enemies) enemy.active = glm::distance(enemy.position, glm::vec2(460, 432)) < 1;
  ASSERT_EQ(WalkSession::remainingEnemies(state), 1u);
  run.setTrial(WalkSession(run.room(), cabin, std::move(state), {.weapon = WeaponKind::Rifle, .ammo = 24}, 90));
  for (i32 tick = 0; tick < 200 && run.player().remainingEnemies() > 0; ++tick) {
    run.setInvulnerable(true);
    run.step({.look = glm::vec2(-4, -56), .attackHeld = tick > 120});
  }
  EXPECT_EQ(run.player().remainingEnemies(), 0u);
}

TEST_F(OfficeTest, DeadlineLeadsOverThreeFloorsBackToTheCar) {
  EXPECT_EQ(loadWalkRoom(rooms / "rmSequence12Downstairs.room").car->destination.filename(), "rmOfficeEntrance.room");
  WalkRun run(rooms / "rmOfficeEntrance.room", {.totalScore = 100'000, .masks = 0b111111111111, .mask = tonyMask});
  EXPECT_EQ(run.music(), Music::Hydrogen);
  MissionBot bot(run);
  walkTo(run, {0, 1}, 60);
  bot.carry({.weapon = WeaponKind::Rifle, .ammo = 1'000'000});
  i32 kills = 0;
  for (const auto floor : {RoomId::OfficeEntrance, RoomId::OfficeFloor2, RoomId::OfficeFloor3}) {
    SCOPED_TRACE(roomName(floor));
    ASSERT_EQ(run.room().id, floor);
    kills += static_cast<i32>(run.room().enemies.size());
    bot.clearFloor();
    const bool last = floor == RoomId::OfficeFloor3;
    for (i32 tick = 0; tick < 60 && run.player().hud().bannerText().empty(); ++tick) run.step({});
    EXPECT_EQ(run.player().hud().bannerText(), last ? texts().hud->chapter_clear : texts().hud->stage_clear);
    EXPECT_EQ(run.player().missionDone(), last);
    EXPECT_EQ(run.music(), last ? Music::Static : Music::Hydrogen);
    bot.go({464, 430});
    ride(run, last ? RoomId::OfficeEntrance : static_cast<RoomId>(static_cast<i32>(floor) + 1));
  }
  EXPECT_EQ(run.player().remainingEnemies(), 0u);
  EXPECT_TRUE(run.player().missionDone());
  for (i32 tick = 0; tick < 140; ++tick) run.step({.movement = {0, tick > 100 ? -1.0F : 0.0F}});
  EXPECT_EQ(run.room().id, RoomId::OfficeEntrance) << "The elevator only lets him out";
  bot.go({352, 60});
  for (i32 tick = 0; tick < 100 && run.player().position().y > -12; ++tick) run.step({.movement = {0, -1}});
  for (i32 tick = 0; tick < 200 && run.player().position().x > 204; ++tick) run.step({.movement = {-1, 0}});
  bot.finish({0, -1}, Chapter::Deadline, kills, RoomId::ThirdBar);
}

}
}
