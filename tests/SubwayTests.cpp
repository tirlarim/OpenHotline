#include "TestSupport.hpp"
#include "scene/Subway.hpp"

namespace oh::test {
namespace {

TEST_F(MetroTest, SubwayAlarmsOpenOnlyEligibleDoorsAndSpawnAtFullFrame) {
  GameRun run(rooms / "rmTrainstationEntrance.room");
  ASSERT_TRUE(findArt<SubwayArt>(run.room().scenes));
  const auto& train = *findArt<SubwayArt>(run.room().scenes);
  EXPECT_EQ(train.draw.position, glm::vec2(104, 244));
  ASSERT_EQ(train.doors.size(), 4u);
  EXPECT_EQ(train.doors[0].position, glm::vec2(140, 300));
  EXPECT_EQ(train.doors[1].position, glm::vec2(140, 184));
  EXPECT_EQ(train.doors[2].position, glm::vec2(140, 92));
  EXPECT_EQ(train.doors[3].position, glm::vec2(140, 392));
  EXPECT_FALSE(train.doors[0].opens);
  EXPECT_TRUE(train.doors[1].opens);
  EXPECT_FALSE(train.doors[2].opens);
  EXPECT_TRUE(train.doors[3].opens);
  EXPECT_FALSE(findScene<SubwayScene>(run.player().state().scenes)->train);
  const auto trainDraws = [&] {
    std::vector<SpriteDraw> draws;
    run.player().appendRoomDraws(draws, false);
    std::erase_if(draws, [](const SpriteDraw& draw) {
      return !draw.texture.filename().string().starts_with("sprSubway");
    });
    return draws;
  };
  EXPECT_TRUE(trainDraws().empty()) << "The train and doors start hidden before the briefcase return";

  startTrial(run, RunTrial::Train);
  run.setInvulnerable(true);
  ASSERT_TRUE(findScene<SubwayScene>(run.player().state().scenes)->train);
  const auto& subway = *findScene<SubwayScene>(run.player().state().scenes)->train;
  const auto& room = run.room();
  EXPECT_FALSE(room.geometry(run.player().state()).navigation.freeCell(7, 11));
  auto draws = trainDraws();
  ASSERT_EQ(draws.size(), 5u);
  EXPECT_EQ(draws.front().texture.filename(), "sprSubwayTrain_0");
  EXPECT_EQ(draws.back().texture.filename(), "sprSubwayDoor_0");

  for (i32 step = 0; step < 39; ++step) EXPECT_FALSE(run.step({}));
  EXPECT_FALSE(subway.controlsLocked());
  const auto position = run.player().position();
  const PlayerInput moveAndStrike{.movement = {1, 0}, .attackPressed = true};
  EXPECT_FALSE(run.step(moveAndStrike));
  EXPECT_TRUE(subway.controlsLocked());
  EXPECT_EQ(run.player().position(), position);
  EXPECT_FALSE(run.player().attacking());

  for (i32 tick = 41; tick <= 100; ++tick) EXPECT_FALSE(run.step({}));
  EXPECT_EQ(subway.ticks, 100);
  EXPECT_NEAR(run.player().camera().center.x, 217.6F, 1.0F);
  EXPECT_NEAR(run.player().camera().center.y, 246.4F, 1.0F);
  EXPECT_EQ(subway.doorFrame(), 0u);
  EXPECT_EQ(run.player().remainingEnemies(), 0u);
  for (i32 tick = 101; tick <= 124; ++tick) EXPECT_FALSE(run.step({}));
  EXPECT_EQ(subway.doorFrame(), 12u);
  EXPECT_EQ(run.player().remainingEnemies(), 0u);
  EXPECT_FALSE(run.step(moveAndStrike));
  EXPECT_EQ(subway.ticks, 125);
  EXPECT_EQ(run.player().position(), position);
  EXPECT_FALSE(run.player().attacking());
  EXPECT_EQ(run.player().remainingEnemies(), 2u);
  ASSERT_EQ(run.player().state().enemies.size(), room.enemies.size() + 2);
  const auto& wave = run.player().state().enemies;
  EXPECT_EQ(wave[room.enemies.size()].kind, EnemyKind::Mobile);
  EXPECT_EQ(wave[room.enemies.size()].spawn, glm::vec2(120, 184));
  EXPECT_EQ(wave.back().kind, EnemyKind::Mobile);
  EXPECT_EQ(wave.back().spawn, glm::vec2(120, 392));
  EXPECT_FALSE(subway.solid);
  EXPECT_TRUE(room.geometry(run.player().state()).navigation.freeCell(7, 11));

  draws = trainDraws();
  ASSERT_EQ(draws.size(), 5u);
  EXPECT_EQ(draws[1].texture.filename(), "sprSubwayDoor_0");
  EXPECT_EQ(draws[2].texture.filename(), "sprSubwayDoor_12");
  EXPECT_EQ(draws[3].texture.filename(), "sprSubwayDoor_0");
  EXPECT_EQ(draws[4].texture.filename(), "sprSubwayDoor_12");

  for (i32 tick = 126; tick < 140; ++tick) EXPECT_FALSE(run.step({}));
  EXPECT_TRUE(subway.controlsLocked());
  EXPECT_FALSE(run.step(moveAndStrike));
  EXPECT_FALSE(subway.controlsLocked());
  EXPECT_GT(run.player().position().x, position.x);
  EXPECT_TRUE(run.player().attacking());
  for (i32 tick = 141; tick <= 224; ++tick) EXPECT_FALSE(run.step({}));
  EXPECT_TRUE(subway.solid) << "The train must become solid once both enemies are outside";
  EXPECT_FALSE(room.geometry(run.player().state()).navigation.freeCell(7, 11));
  EXPECT_GT(wave[room.enemies.size()].position.x, train.bounds.right);
  EXPECT_GT(wave.back().position.x, train.bounds.right);
  EXPECT_FALSE(subway.doorsClosing());
  EXPECT_EQ(subway.doorFrame(), 12u);
  EXPECT_FALSE(run.step({}));
  EXPECT_TRUE(subway.doorsClosing());
  EXPECT_EQ(subway.doorFrame(), 11u);
  for (i32 tick = 226; tick <= 260; ++tick) EXPECT_FALSE(run.step({}));
  EXPECT_EQ(subway.doorFrame(), 0u);
  EXPECT_EQ(wave.size(), room.enemies.size() + 2);
  EXPECT_FALSE(subway.cleared);

  run.retry();
  ASSERT_TRUE(findScene<SubwayScene>(run.player().state().scenes)->train);
  EXPECT_EQ(findScene<SubwayScene>(run.player().state().scenes)->train->ticks, 0);
  EXPECT_EQ(run.player().remainingEnemies(), 0u);
  for (i32 tick = 0; tick < 125; ++tick) EXPECT_FALSE(run.step({}));
  EXPECT_EQ(run.player().state().enemies.size(), room.enemies.size() + 2);
}

TEST_F(MetroTest, SubwayWaveBlocksBoardingUntilEveryFighterIsDead) {
  GameRun run(rooms / "rmTrainstationEntrance.room");
  startTrial(run, RunTrial::Train);
  run.setInvulnerable(true);
  for (i32 tick = 0; tick < 125; ++tick) EXPECT_FALSE(run.step({}));
  auto state = run.player().state();
  const auto& room = run.room();
  ASSERT_TRUE(findScene<SubwayScene>(state.scenes)->train);
  ASSERT_EQ(state.enemies.size(), room.enemies.size() + 2);
  auto& survivor = state.enemies.back();
  survivor.knockedOut = true;
  survivor.speed = 0;
  survivor.recovery = 1000;
  state.enemies[room.enemies.size()].corpse = EnemySprite::BackBlunt;
  run.setTrial(RoomSession(room, room.spawn, std::move(state), {.briefcase = true}));

  constexpr PlayerInput intoCar{.movement = {0, 1}};
  for (i32 tick = 125; tick < 248; ++tick) EXPECT_FALSE(run.step(intoCar));
  EXPECT_FALSE(findScene<SubwayScene>(run.player().state().scenes)->train->cleared);
  EXPECT_EQ(run.player().remainingEnemies(), 1u);
  EXPECT_FALSE(run.player().carReady());
  EXPECT_EQ(run.player().car().phase, CarPhase::Parked);
  EXPECT_EQ(run.player().car().frame(), 0u);

  auto resolved = run.player().state();
  resolved.enemies.back().knockedOut = false;
  resolved.enemies.back().corpse = EnemySprite::BackBashed;
  const auto doorContact = run.player().position();
  run.setTrial(RoomSession(room, doorContact, std::move(resolved), {.briefcase = true}));
  EXPECT_FALSE(run.step(intoCar));
  ASSERT_TRUE(findScene<SubwayScene>(run.player().state().scenes)->train->cleared);
  EXPECT_TRUE(run.player().carReady());
  EXPECT_FALSE(run.player().stairsOpen()) << "The train remains visible after the wave";
  for (i32 tick = 0; tick < 12 && run.player().car().phase == CarPhase::Parked; ++tick) run.step(intoCar);
  EXPECT_EQ(run.player().car().phase, CarPhase::Boarding);
}

TEST_F(MetroTest, TrainStaysOpenAroundAKnockedOutFighter) {
  const auto room = loadRoom(rooms / "rmTrainstationEntrance.room");
  ASSERT_TRUE(findArt<SubwayArt>(room.scenes));
  const auto& bounds = findArt<SubwayArt>(room.scenes)->bounds;
  const auto fightAtDoor = [&](glm::vec2 door) {
    const auto position = door + glm::vec2(22, 0);
    auto state = movementSession(room, position).state();
    RoomSession player(room, position, std::move(state), {.briefcase = true}, 180);
    player.setInvulnerable(true);
    player.arrive();
    for (i32 tick = 0; tick < 400; ++tick) {
      player.step({.look = glm::vec2(-60, 0), .attackHeld = true});
    }
    return player;
  };
  for (const auto& door : findArt<SubwayArt>(room.scenes)->doors) {
    if (!door.opens) continue;
    SCOPED_TRACE(door.position.y);
    auto player = fightAtDoor(door.position);
    for (i32 tick = 0; tick < 900; ++tick) {
      player.step({});
      const auto& state = player.state();
      const bool sealed = findScene<SubwayScene>(state.scenes)->train->solid && std::ranges::any_of(state.enemies, [&](const EnemyState& enemy) {
        return enemy.active && !enemy.corpse && enemy.position.x > bounds.left && enemy.position.x < bounds.right &&
               enemy.position.y > bounds.top && enemy.position.y < bounds.bottom;
      });
      ASSERT_FALSE(sealed) << "The train closed on a living fighter at step " << tick;
    }
  }
}

TEST_F(MetroTest, CarDepartureOpensAndBoardsOnContactThenFadesToTheAlley) {
  GameRun run(rooms / "rmTrainstationEntrance.room");
  startTrial(run, RunTrial::Car);
  ASSERT_TRUE(run.player().carReady());
  const auto& car = run.player().car();
  const auto approach = run.player().position();
  for (i32 tick = 0; tick < 10; ++tick) EXPECT_FALSE(run.step({}));
  EXPECT_EQ(car.frame(), 2u);
  EXPECT_EQ(car.phase, CarPhase::Parked);
  EXPECT_EQ(run.player().position(), approach);

  const auto carDraws = [&] {
    std::vector<SpriteDraw> draws;
    run.player().appendRoomDraws(draws, false);
    std::erase_if(draws, [](const SpriteDraw& draw) {
      const auto texture = draw.texture.filename().string();
      return !texture.starts_with("sprPlayerCar_") && !texture.starts_with("sprCarThrashedBottom_");
    });
    return draws;
  };
  const auto parked = carDraws();
  ASSERT_EQ(parked.size(), 2u);
  EXPECT_EQ(parked[0].texture.filename(), "sprCarThrashedBottom_0");
  EXPECT_EQ(parked[0].depth, 3);
  EXPECT_EQ(parked[1].texture.filename(), "sprPlayerCar_2");
  EXPECT_EQ(parked[1].depth, -3);

  constexpr PlayerInput intoCar{.movement = {0, 1}};
  for (i32 tick = 0; tick < 20 && car.phase == CarPhase::Parked; ++tick) EXPECT_FALSE(run.step(intoCar));
  ASSERT_EQ(car.phase, CarPhase::Boarding);
  EXPECT_EQ(run.fade(), 0);
  const auto contact = run.player().position();

  std::array<bool, 13> frames{};
  const PlayerInput otherControls{.movement = {-1, -1}, .attackHeld = true, .secondaryPressed = true};
  for (i32 tick = 0; tick < 90 && car.phase == CarPhase::Boarding; ++tick) {
    EXPECT_FALSE(run.step(otherControls));
    EXPECT_EQ(run.player().position().x, contact.x);
    EXPECT_FALSE(run.player().attacking());
    ASSERT_LT(car.frame(), frames.size());
    frames[car.frame()] = true;
  }
  ASSERT_EQ(car.phase, CarPhase::Departing);
  EXPECT_TRUE(frames[3]);
  EXPECT_TRUE(frames[12]);
  EXPECT_GT(run.player().position().y, contact.y);
  EXPECT_TRUE(run.player().inventory().briefcase);
  EXPECT_EQ(run.fade(), 0);

  const auto headlights = carDraws();
  ASSERT_EQ(headlights.size(), 2u);
  EXPECT_EQ(headlights.back().texture.filename(), "sprPlayerCar_12");
  std::vector<SpriteDraw> playerDraws;
  run.player().appendPlayerDraws(playerDraws);
  EXPECT_TRUE(playerDraws.empty()) << "The seated player should move with the car";

  EXPECT_FALSE(run.step({}));
  EXPECT_GT(run.fade(), 0);
  const auto rolling = carDraws();
  ASSERT_EQ(rolling.size(), 2u);
  EXPECT_GT(rolling.back().position.x, headlights.back().position.x);
  EXPECT_EQ(rolling.front().position, rolling.back().position);
  for (i32 tick = 1; tick < 17; ++tick) EXPECT_FALSE(run.step({}));
  ASSERT_TRUE(run.step({}));
  EXPECT_EQ(run.room().title(), texts().window->rooms->alley);
  EXPECT_EQ(run.fade(), 1);
  EXPECT_EQ(run.player().position(), glm::vec2(152, 16));
  EXPECT_TRUE(run.player().inventory().briefcase);
  EXPECT_EQ(run.player().car().phase, CarPhase::Parked);
  EXPECT_FALSE(findScene<SubwayScene>(run.player().state().scenes));
  for (i32 tick = 0; tick < 36; ++tick) EXPECT_FALSE(run.step({}));
  EXPECT_EQ(run.fade(), 0);
  EXPECT_FALSE(run.player().carReady()) << "The alley car belongs to the later encounter";
}

}
}
