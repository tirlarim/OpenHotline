#include "TestSupport.hpp"

#include "scene/Rooms.hpp"

#include <algorithm>
#include <cstdlib>
#include <vector>

namespace oh::test {
namespace {

// Watches every step of every test. The renderer needs a layer for each depth when it loads the room, and a test that plays
// a scene to its end shows best what appears in it.
class LayerProbe final : public StepProbe {
public:
  void before(WalkSession&, WalkInput&) override {}

  void after(const WalkSession& session) override {
    const auto& room = session.room();
    // Some tests build a room of their own, which nobody draws.
    if (room.depths.empty()) return;
    draws_.clear();
    session.appendRoomDraws(draws_, false);
    session.appendEnemyDraws(draws_);
    session.appendPlayerDraws(draws_);
    for (const auto& draw : draws_) {
      if (!room.depths.contains(draw.depth)) ADD_FAILURE() << draw.texture << " has no layer at the depth " << draw.depth << " in " << room.title();
    }
  }

private:
  std::vector<SpriteDraw> draws_;
};

// scripts/compare_simulation.py needs the place for a probe of its own.
const bool installed = [] {
  if (std::getenv("OPENHOTLINE_TRACE")) return false;
  static LayerProbe probe;
  WalkSession::stepProbe = &probe;
  return true;
}();

TEST_F(MetroTest, EveryRoomKnowsTheLayersOfItsFirstPicture) {
  for (const auto id : walkRooms) {
    const auto room = loadWalkRoom(roomPath(rooms, id));
    EXPECT_FALSE(room.depths.empty()) << room.title();
    WalkSession(room, room.spawn).step({});
  }
}

}
}
