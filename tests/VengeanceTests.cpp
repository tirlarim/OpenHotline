#include "MissionBot.hpp"

#include "scene/Angles.hpp"

namespace openhotline::test {
namespace {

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
