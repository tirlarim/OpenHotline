#include "TestSupport.hpp"
#include "scene/Mansion.hpp"
#include "scene/ScreenFade.hpp"
#include "scene/Subway.hpp"

namespace oh::test {
namespace {

std::vector<SpriteDraw> draws(const WalkSession& session) {
  std::vector<SpriteDraw> result;
  session.appendRoomDraws(result, false);
  session.appendEnemyDraws(result);
  session.appendPlayerDraws(result);
  return result;
}

void expectSameDraws(const WalkSession& first, const WalkSession& second) {
  const auto a = draws(first);
  const auto b = draws(second);
  ASSERT_EQ(a.size(), b.size());
  for (usize index = 0; index < a.size(); ++index) {
    EXPECT_EQ(a[index].texture, b[index].texture);
    EXPECT_EQ(a[index].position, b[index].position);
    EXPECT_EQ(a[index].rotation, b[index].rotation);
  }
}

TEST_F(MetroTest, ViewBlendsMovementBetweenTwoSteps) {
  WalkRun run(rooms / "rmTrainstationEntrance.room");
  for (i32 tick = 0; tick < 8; ++tick) run.step({.movement = {1, 0}});
  const auto before = run.player();
  run.step({.movement = {1, 0}});
  const auto& after = run.player();
  ASSERT_NE(before.position(), after.position());

  EXPECT_EQ(run.view(0).position(), before.position());
  EXPECT_EQ(run.view(0.5F).position(), (before.position() + after.position()) * 0.5F);
  EXPECT_EQ(run.view(0.5F).camera().center, (before.camera().center + after.camera().center) * 0.5F);
  EXPECT_EQ(run.view(1).position(), after.position());
  expectSameDraws(run.view(1), after);
}

TEST_F(MetroTest, DrawingMoreFramesDoesNotChangeTheSimulation) {
  // The same inputs with one, two and five frames per step must end in the same state.
  const auto play = [&](i32 framesPerStep) {
    auto owner = std::make_unique<WalkRun>(rooms / "rmTrainstationDownstairs.room");
    auto& run = *owner;
    run.setInvulnerable(true);
    for (i32 tick = 0; tick < 600; ++tick) {
      for (i32 frame = 0; frame < framesPerStep; ++frame) {
        const auto amount = static_cast<f32>(frame) / static_cast<f32>(framesPerStep);
        static_cast<void>(draws(run.view(amount, glm::vec2(frame * 20, -40))));
        static_cast<void>(run.fade(amount));
      }
      const auto side = tick / 60 % 2 == 0 ? 1.0F : -1.0F;
      run.step({.movement = {side, -0.5F}, .look = glm::vec2(60 * side, 20), .attackHeld = tick % 3 == 0});
    }
    return owner;
  };
  const auto expectedRun = play(1);
  const auto& expected = expectedRun->player();
  for (const i32 frames : {2, 5}) {
    const auto actualRun = play(frames);
    const auto& actual = actualRun->player();
    EXPECT_EQ(actual.position(), expected.position());
    EXPECT_EQ(actual.facing(), expected.facing());
    EXPECT_EQ(actual.state().random, expected.state().random);
    expectSameDraws(actual, expected);
  }
}

TEST_F(MetroTest, ViewDoesNotSlideAcrossJumpsAndCuts) {
  const auto room = loadWalkRoom(rooms / "rmTrainstationEntrance.room");
  const auto before = makeCombatTrial(room, CombatTrial::Execution, WeaponKind::None);
  const WalkSession far(room, before.position() + glm::vec2(60, 0), before.state());
  EXPECT_EQ(far.between(before, 0.25F).position(), far.position()) << "A jump must not be drawn as movement";

  // Fighters that appear in this step have no previous position.
  WalkRun train(rooms / "rmTrainstationEntrance.room");
  startTrial(train, RunTrial::Train);
  while (!findScene<SubwayScene>(train.player().state().scenes)->train->enemiesSpawned()) train.step({});
  EXPECT_EQ(train.view(0).state().enemies.back().position, train.player().state().enemies.back().position);

  // A session from another room never blends.
  const auto alley = loadWalkRoom(rooms / "rmAlley.room");
  const WalkSession other(alley, alley.spawn);
  EXPECT_EQ(other.between(before, 0).position(), alley.spawn);

  WalkRun run(rooms / "rmTrainstationEntrance.room");
  for (i32 tick = 0; tick < 20; ++tick) run.step({.movement = {1, 0}});
  run.retry();
  EXPECT_EQ(run.view(0).position(), run.player().position()) << "Retry must cut to the checkpoint";
}

TEST_F(MetroTest, ViewMatchesWeaponsAfterAPickup) {
  const auto room = loadWalkRoom(rooms / "rmTrainstationEntrance.room");
  const auto position = room.spawn;
  auto state = movementSession(room, position).state();
  state.weapons = {{WeaponKind::Bat, {100, 100}, 0, 0, 0, 1, 1, 0}, {WeaponKind::Bat, {300, 300}, 0, 8, 10, 1, 1, 0}};
  const WalkSession before(room, position, state);
  state.weapons.erase(state.weapons.begin());
  state.weapons.front().position = {308, 300};
  state.weapons.front().angle = 50;
  state.weapons.push_back({WeaponKind::Knife, {310, 300}, 0, 8, 0, 1, 1, 24});
  const WalkSession after(room, position, state);

  const auto view = after.between(before, 0.5F);
  ASSERT_EQ(view.state().weapons.size(), 2u);
  EXPECT_EQ(view.state().weapons[0].position, glm::vec2(304, 300));
  EXPECT_EQ(view.state().weapons[0].angle, 30);
  EXPECT_EQ(view.state().weapons[1].position, glm::vec2(310, 300)) << "A new weapon must appear in place";
}

TEST_F(MetroTest, ViewTurnsTheShortWayAndFollowsTheCursor) {
  const auto room = loadWalkRoom(rooms / "rmTrainstationEntrance.room");
  const WalkSession before(room, room.spawn, std::nullopt, {}, 350);
  WalkSession after(room, room.spawn, std::nullopt, {}, 10);
  EXPECT_NEAR(std::remainder(after.between(before, 0.5F).facing(), 360.0F), 0, 0.001F);

  after.aimAt({0, -50});
  EXPECT_NEAR(after.facing(), 90, 0.001F);

  WalkRun run(rooms / "rmTrainstationEntrance.room");
  run.step({.look = glm::vec2(50, 0)});
  const auto facing = run.player().facing();
  EXPECT_NEAR(run.view(0.5F, glm::vec2(0, -50)).facing(), 90, 5.0F);
  EXPECT_EQ(run.player().facing(), facing) << "Drawing must not turn the simulated player";
}

TEST_F(MetroTest, CrosshairRunsAlongWithThePlayer) {
  const auto room = loadWalkRoom(rooms / "rmTrainstationEntrance.room");
  auto player = movementSession(room, {160, 230});
  constexpr glm::vec2 view{480, 270};
  constexpr glm::vec2 mouse{40, -60};
  const auto crosshair = [&] {
    std::vector<SpriteDraw> draws;
    player.appendHudDraws(draws, view, mouse);
    return draws.back().position - view * 0.5F;
  };
  for (i32 tick = 0; tick < 90; ++tick) player.step({.look = mouse});
  const auto facing = player.facing();
  const auto standing = crosshair();
  const auto start = player.position();
  for (i32 tick = 0; tick < 35; ++tick) player.step({.movement = {1, 0}, .look = mouse});
  ASSERT_GT(player.position().x, start.x + 80);
  EXPECT_FLOAT_EQ(player.facing(), facing) << "A mouse at rest keeps the direction of the aim";
  EXPECT_LT(glm::distance(crosshair(), viewOffset(player, player.position() + mouse)), 0.01F);
  EXPECT_GT(crosshair().x, standing.x + 20) << "The player runs ahead of the camera and takes the crosshair with him";

  // A touch of Shift does not shake the crosshair.
  for (i32 tick = 0; tick < 120; ++tick) player.step({.look = mouse});
  for (i32 tick = 0; tick < 60; ++tick) {
    const auto before = crosshair();
    player.step({.look = mouse, .lookFurther = tick % 6 < 3});
    EXPECT_LT(glm::distance(crosshair(), before), 5);
  }

  // Shift moves the crosshair further out, and the view follows the mouse itself.
  for (i32 tick = 0; tick < 200; ++tick) player.step({.look = mouse, .lookFurther = true});
  EXPECT_LT(glm::distance(crosshair(), viewOffset(player, player.position() + mouse * 1.8F)), 0.01F);
  EXPECT_LT(glm::distance(player.camera().center, player.position() + mouse), 0.5F);
  EXPECT_FLOAT_EQ(player.facing(), facing);
}

// objPlayerMouseHouse does not look ahead like objPlayerMouse.
TEST_F(MetroTest, MouseMovesTheViewOnlyWhereThereIsSomethingToAimAt) {
  const auto shift = [&](const char* name, bool further) {
    const auto room = loadWalkRoom(rooms / name);
    const auto viewFor = [&](glm::vec2 mouse) {
      auto player = movementSession(room, room.spawn);
      for (i32 tick = 0; tick < 200; ++tick) player.step({.look = mouse, .lookFurther = further});
      return player.camera().center;
    };
    return glm::distance(viewFor({100, 0}), viewFor({-100, 0}));
  };
  EXPECT_NEAR(shift("rmTrainstationEntrance.room", false), 48, 0.1F);
  EXPECT_NEAR(shift("rmMCSequence2.room", false), 48, 0.1F) << "The biker looks ahead at home too";
  for (const auto* name : {"rmSequence2.room", "rmSequence2Downstairs.room", "rmStore1.room", "rmDream2.room", "rmBar1.room"}) {
    EXPECT_NEAR(shift(name, false), 0, 0.01F) << name;
    EXPECT_GT(shift(name, true), 150) << name << ": Shift still moves it";
  }
  EXPECT_NEAR(shift("rmMCBar.room", false), 0, 0.01F);
}

// The view stays near the middle of the room then, so the player is not in the middle of the picture.
TEST_F(MetroTest, CrosshairIsUnderTheMouseWhileTheViewRests) {
  const auto room = loadWalkRoom(rooms / "rmMansionMainHall.room");
  auto state = WalkSession(room, room.spawn).state();
  findScene<HallScene>(state.scenes)->hall.phase = HallPhase::Ringing;
  findScene<HallScene>(state.scenes)->hall.wait = 0;
  constexpr glm::vec2 view{480, 270};
  for (const glm::vec2 mouse : {glm::vec2(238, 0), {-238, 0}, {0, 133}, {0, -133}}) {
    WalkSession player(room, {300, 450}, state);
    for (i32 tick = 0; tick < 120; ++tick) player.step({.look = mouse});
    ASSERT_GT(glm::distance(player.camera().center, player.position()), 20);
    std::vector<SpriteDraw> draws;
    player.appendHudDraws(draws, view, mouse);
    ASSERT_TRUE(draws.back().texture.filename().string().starts_with("sprCursor_"));
    EXPECT_LT(glm::distance(draws.back().position - view * 0.5F, player.camera().rotation() * mouse), 0.5F);
  }
}

// GameMaker turns the picture of a view counterclockwise for a positive angle.
TEST(FollowCameraTest, PositiveAngleLiftsTheRightSideOfThePicture) {
  const auto right = FollowCamera{.center = {0, 0}, .angle = 90}.rotation() * glm::vec2(1, 0);
  EXPECT_NEAR(right.x, 0, 1e-5F);
  EXPECT_NEAR(right.y, -1, 1e-5F);
}

TEST(ScreenFadeTest, GoesFromClearToBlackAndSweepsBothWays) {
  const auto channels = [](u32 color) { return std::array{color & 255U, (color >> 8) & 255U, (color >> 16) & 255U}; };
  const auto ends = [&](f32 fade) {
    const auto draw = screenFade(fade, {480, 270});
    return std::pair(channels(draw.color), channels(draw.gradient->endColor));
  };
  // The blend multiplies the picture by one minus the color, so white is black and black is clear.
  constexpr std::array<u32, 3> full{255, 255, 255};
  EXPECT_EQ(ends(1), std::pair(full, full));
  EXPECT_EQ(ends(-1), std::pair(full, full));
  const auto entering = ends(0.5F);
  const auto leaving = ends(-0.5F);
  EXPECT_EQ(entering.first, leaving.second);
  EXPECT_EQ(entering.second, leaving.first);
  EXPECT_LT(entering.first[0], entering.second[0]) << "The room must appear from the left";
  const auto nearlyClear = ends(0.01F);
  for (const auto channel : nearlyClear.first) EXPECT_LT(channel, 5u);
  for (const auto channel : nearlyClear.second) EXPECT_LT(channel, 12u);
}

TEST_F(MetroTest, RoomFadeChangesDirectionWithTheRoom) {
  WalkRun run(rooms / "rmAlley.room");
  startTrial(run, RunTrial::AlleyDeparture);
  f32 deepest = 0;
  for (i32 tick = 0; tick < 400 && !run.results(); ++tick) {
    run.step({.movement = {0, -1}});
    if (!run.results()) deepest = std::min(deepest, run.roomFade());
  }
  ASSERT_TRUE(run.results());
  EXPECT_LT(deepest, -0.9F);
}

}
}
