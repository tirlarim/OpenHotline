#include "TestSupport.hpp"
#include "scene/Alley.hpp"

namespace oh::test {
namespace {

TEST_F(MetroTest, MusicFollowsTheMission) {
  WalkRun station(rooms / "rmTrainstationEntrance.room");
  EXPECT_EQ(station.music(), Music::Paris2);
  startTrial(station, RunTrial::Briefcase);
  EXPECT_EQ(station.music(), Music::Paris2) << "Both floors share a track, so the stairs do not restart it";
  EXPECT_EQ(station.musicVolume(), 1);

  WalkRun run(rooms / "rmAlley.room");
  EXPECT_EQ(run.music(), Music::Static);
  startTrial(run, RunTrial::Alley);
  EXPECT_EQ(run.music(), Music::Static);
  run.step({.attackPressed = true});
  ASSERT_TRUE(findScene<AlleyScene>(run.player().state().scenes)->encounter);
  EXPECT_EQ(run.music(), Music::Release);
  for (i32 tick = 0; tick < 30; ++tick) run.step({});
  run.retry();
  EXPECT_EQ(run.music(), Music::Release);

  startTrial(run, RunTrial::AlleyDeparture);
  EXPECT_EQ(run.music(), Music::Static) << "The fight is over";
  f32 quietest = 1;
  for (i32 tick = 0; tick < 400 && !run.results(); ++tick) {
    run.step({.movement = {0, -1}});
    if (!run.results()) quietest = std::min(quietest, run.musicVolume());
  }
  ASSERT_TRUE(run.results());
  EXPECT_LT(quietest, 0.1F) << "The track must fade out with the picture";
  EXPECT_EQ(run.music(), Music::Miami2);
  EXPECT_EQ(run.musicVolume(), 1);
}

TEST_F(MetroTest, ResultsMusicFadesOnlyBeforeTheLastPage) {
  WalkRun run(rooms / "rmAlley.room");
  startTrial(run, RunTrial::Unlock);
  for (i32 tick = 0; tick < 4000 && run.results()->page() != ResultsPage::Complete; ++tick) {
    const auto page = run.results()->page();
    run.step({.attackHeld = true, .executePressed = run.results()->canContinue() && run.fade() == 0});
    if (page == ResultsPage::Score || page == ResultsPage::Details || page == ResultsPage::Mask) {
      ASSERT_EQ(run.musicVolume(), 1) << "The next page keeps the track";
    }
  }
  ASSERT_EQ(run.results()->page(), ResultsPage::Complete);
  EXPECT_EQ(run.music(), Music::Daisuke);
  EXPECT_EQ(run.musicVolume(), 1);
}

}
}
