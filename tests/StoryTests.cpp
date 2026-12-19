#include "TestSupport.hpp"
#include "scene/Angles.hpp"

namespace openhotline::test {
namespace {

glm::vec2 cursorOver(const WalkSession& player, glm::vec2 target) {
  // The inverse of the turn that the session applies to the cursor.
  const auto offset = target - player.camera().center;
  const auto radians = glm::radians(player.camera().angle);
  const auto c = std::cos(radians);
  const auto s = std::sin(radians);
  return {offset.x * c - offset.y * s, offset.x * s + offset.y * c};
}

// Plays the tutorial with simple rules, like a person who does what the man says.
class Pupil {
public:
  explicit Pupil(WalkRun& run) : run_(run) {}

  void listen() { finishConversation(run_); }

  void waitForWords(i32 limit = 400) {
    for (i32 tick = 0; tick < limit && !run_.player().talking(); ++tick) run_.step({});
    ASSERT_TRUE(run_.player().talking());
  }

  bool walkTo(glm::vec2 target, f32 distance = 4) {
    for (i32 tick = 0; tick < 300; ++tick) {
      const auto delta = target - run_.player().position();
      if (glm::length(delta) < distance) return true;
      run_.step({.movement = glm::normalize(delta), .look = cursorOver(run_.player(), target)});
    }
    return false;
  }

  void take() {
    run_.step({.secondaryPressed = true, .secondaryHeld = true});
    run_.step({.secondaryReleased = true});
  }

  // Attacks one of the two people in the upper room until one person fewer is alive.
  void killSomebody() {
    const auto before = run_.player().remainingEnemies();
    for (i32 tick = 0; tick < 2'000 && run_.player().remainingEnemies() == before; ++tick) {
      const auto& player = run_.player();
      if (player.executing()) {
        run_.step({.attackPressed = tick % 10 == 0});
        continue;
      }
      const EnemyState* target = nullptr;
      for (const auto& enemy : player.state().enemies) {
        if (enemy.corpse || enemy.position.y > 224) continue;
        if (!target || glm::distance(enemy.position, player.position()) < glm::distance(target->position, player.position())) target = &enemy;
      }
      ASSERT_TRUE(target);
      const auto delta = target->position - player.position();
      run_.step({.movement = glm::length(delta) > 14 ? glm::normalize(delta) : glm::vec2(0), .look = cursorOver(player, target->position),
                 .attackHeld = !target->knockedOut, .executePressed = target->knockedOut});
    }
    ASSERT_EQ(run_.player().remainingEnemies(), before - 1);
  }

private:
  WalkRun& run_;
};

TEST_F(MetroTest, NewGameLeadsThroughTheTutorialAndTheDreamToTheMission) {
  WalkRun run(rooms / "rmTrainstationEntrance.room.gmx", {.rasmus = true, .mask = rasmusMask});
  run.startWithMaskMenu();
  run.startMission(rooms / "rmTutorial.room.gmx");
  ASSERT_EQ(run.room().id, RoomId::Tutorial);
  EXPECT_EQ(run.player().mask(), richardMask) << "The tutorial has no choice of masks";
  EXPECT_FALSE(run.player().choosingMask());
  EXPECT_EQ(run.music(), Music::Static);

  Pupil pupil(run);
  pupil.waitForWords(40);
  const auto start = run.player().position();
  run.step({.movement = {1, 0}});
  EXPECT_EQ(run.player().position(), start);
  pupil.listen();
  EXPECT_FALSE(run.player().state().doors[1].unlocked);
  pupil.killSomebody();
  pupil.waitForWords();
  EXPECT_EQ(run.player().state().story->lights[2].target, 1) << "The red light shows the bat";
  pupil.listen();
  run.step({});

  // The red room on the right is open now and the blue one is not.
  ASSERT_TRUE(pupil.walkTo({300, 178}));
  ASSERT_TRUE(pupil.walkTo({372, 178}));
  pupil.take();
  ASSERT_EQ(run.player().inventory().weapon, WeaponKind::Bat);
  ASSERT_TRUE(pupil.walkTo({290, 178}));
  pupil.killSomebody();
  pupil.waitForWords();
  pupil.listen();
  run.step({});

  ASSERT_TRUE(pupil.walkTo({250, 178}));
  ASSERT_TRUE(pupil.walkTo({186, 178}));
  pupil.take();
  ASSERT_EQ(run.player().inventory().weapon, WeaponKind::Shotgun);
  ASSERT_TRUE(pupil.walkTo({250, 178}));
  ASSERT_TRUE(pupil.walkTo({273, 196}));
  for (i32 tick = 0; tick < 300 && run.player().remainingEnemies() > 0; ++tick) {
    run.step({.look = cursorOver(run.player(), {273, 334}), .attackHeld = true});
  }
  ASSERT_EQ(run.player().remainingEnemies(), 0u);
  pupil.waitForWords();
  pupil.listen();

  i32 steps = 0;
  while (!run.step({}) && steps < 200) ++steps;
  ASSERT_TRUE(run.partTitle());
  EXPECT_TRUE(run.showsScene());
  EXPECT_FALSE(run.music());
  i32 letters = 0;
  steps = 0;
  while (!run.step({}) && steps < 1'000) {
    letters += static_cast<i32>(std::ranges::count(run.sounds(), Sound::Typewriter));
    ++steps;
  }
  EXPECT_EQ(letters, 8 + 11) << "Every letter is typed, but the space is silent";
  ASSERT_EQ(run.room().id, RoomId::Dream);
  EXPECT_FALSE(run.showsScene());
  EXPECT_FALSE(run.player().masked());
  EXPECT_EQ(run.music(), Music::SilverLights);

  // The bathroom door leads to the three chairs.
  ASSERT_TRUE(pupil.walkTo({272, 146}, 2) || run.player().talking());
  i32 speeches = 0;
  for (i32 tick = 0; tick < 3'000 && !run.player().storyOver(); ++tick) {
    const bool talking = run.player().talking();
    run.step({.movement = {0, 1}, .attackPressed = true});
    if (!talking && run.player().talking()) ++speeches;
  }
  EXPECT_GE(speeches, 4);
  steps = 0;
  while (!run.step({}) && steps < 200) ++steps;
  EXPECT_EQ(run.room().id, RoomId::StationEntrance);
  EXPECT_TRUE(run.player().choosingMask());
  EXPECT_EQ(run.player().maskMenu()->selected(), rasmusMask);
  EXPECT_FALSE(run.trial());
  EXPECT_EQ(run.player().score().points(), 0) << "The tutorial does not count";
}

TEST_F(MetroTest, HoldingTheRightButtonSkipsTheDream) {
  WalkRun run(rooms / "rmDream1.room.gmx");
  for (i32 tick = 0; tick < 30; ++tick) run.step({.secondaryHeld = true});
  EXPECT_FALSE(run.player().storyOver());
  run.step({.secondaryHeld = true});
  EXPECT_TRUE(run.player().storyOver());
  i32 steps = 0;
  while (!run.step({}) && steps < 100) ++steps;
  EXPECT_EQ(run.room().id, RoomId::StationEntrance);
}

TEST_F(MetroTest, DarkRoomsHaveLightsAroundPeople) {
  const auto room = loadWalkRoom(rooms / "rmTutorial.room.gmx");
  WalkSession player(room, room.spawn);
  // The player, the man and three others. The colored lights are off at first.
  EXPECT_EQ(player.viewLights({480, 270}).size(), 5u);
  const auto station = loadWalkRoom(rooms / "rmTrainstationEntrance.room.gmx");
  EXPECT_TRUE(WalkSession(station, station.spawn).viewLights({480, 270}).empty());
}

TEST_F(MetroTest, RetryInTheTutorialLocksTheDoorsAgain) {
  WalkRun run(rooms / "rmTutorial.room.gmx");
  Pupil pupil(run);
  pupil.waitForWords(40);
  pupil.listen();
  pupil.killSomebody();
  pupil.waitForWords();
  pupil.listen();
  run.step({});
  EXPECT_TRUE(std::ranges::any_of(run.player().state().doors, &DoorState::unlocked));
  run.retry();
  EXPECT_TRUE(std::ranges::none_of(run.player().state().doors, &DoorState::unlocked));
  EXPECT_EQ(run.player().remainingEnemies(), 3u);
}

}
}
