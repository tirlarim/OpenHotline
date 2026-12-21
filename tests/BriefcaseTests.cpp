#include "TestSupport.hpp"
#include "scene/Subway.hpp"

namespace oh::test {
namespace {

TEST_F(GameTest, BriefcaseDropsOnceAndSlidesFromTheCarrier) {
  const auto room = loadRoom(rooms / "rmTrainstationDownstairs.room");
  ASSERT_TRUE(room.briefcaseArt);
  auto state = RoomSession(room, room.spawn).state();
  for (auto& enemy : state.enemies) enemy.active = enemy.kind == EnemyKind::Briefcase;
  auto carrier = std::ranges::find(state.enemies, EnemyKind::Briefcase, &EnemyState::kind);
  ASSERT_NE(carrier, state.enemies.end());
  carrier->direction = 270;
  const auto carrierPosition = carrier->position;
  RoomSession player(room, carrierPosition - glm::vec2(24, 0), state, {WeaponKind::Bat, 12});
  EXPECT_FALSE(player.state().briefcase);
  player.step({.attackPressed = true});
  ASSERT_TRUE(player.state().briefcase);
  const auto start = *player.state().briefcase;
  EXPECT_EQ(start.position, carrierPosition - glm::vec2(6, 0));
  EXPECT_GE(start.speed, 1);
  EXPECT_LT(start.speed, 2);
  player.step({});
  EXPECT_GT(player.state().briefcase->position.x, start.position.x);
  EXPECT_NE(player.state().briefcase->angle, start.angle);
  walk(player, {0, 0}, 25);
  ASSERT_TRUE(player.state().briefcase);
  const auto settled = *player.state().briefcase;
  EXPECT_EQ(settled.speed, 0);

  player.step({.secondaryPressed = true});
  EXPECT_FALSE(player.inventory().briefcase) << "The pickup requires overlap with the case";
  player.step({.attackPressed = true});
  ASSERT_TRUE(player.state().briefcase);
  EXPECT_EQ(player.state().briefcase->position, settled.position);
  EXPECT_EQ(player.state().briefcase->angle, settled.angle);

  std::vector<SpriteDraw> draws;
  player.appendRoomDraws(draws, false);
  EXPECT_TRUE(std::ranges::any_of(draws, [](const SpriteDraw& draw) {
    return draw.texture.filename() == "sprArrow_0";
  })) << "A cleared floor should point to the dropped briefcase";
}

TEST_F(GameTest, CasePickupUsesRightPressEvenBeforeFloorClear) {
  const auto room = loadRoom(rooms / "rmTrainstationDownstairs.room");
  ASSERT_TRUE(room.briefcaseArt);
  auto state = RoomSession(room, room.spawn).state();
  const glm::vec2 position{388, 100};
  state.briefcase = BriefcaseDrop{position, 1, 25, 1, 0};
  RoomSession player(room, position, std::move(state));
  player.setInvulnerable(true);
  ASSERT_GT(player.remainingEnemies(), 0u);

  player.step({.secondaryReleased = true});
  ASSERT_TRUE(player.state().briefcase);
  EXPECT_FALSE(player.inventory().briefcase);
  std::vector<SpriteDraw> draws;
  player.appendRoomDraws(draws, false);
  EXPECT_EQ(draws.size(), 3u) << "The arrow stays hidden while enemies remain";

  player.step({.secondaryPressed = true});
  EXPECT_TRUE(player.inventory().briefcase);
  EXPECT_FALSE(player.state().briefcase);
  EXPECT_FALSE(player.stairsOpen()) << "Picking up the case does not defeat enemies";
}

TEST_F(GameTest, BriefcaseExecutionUsesBagSpritesAndKeepsTheCase) {
  const auto room = loadRoom(rooms / "rmTrainstationEntrance.room");
  auto trial = makeCombatTrial(room, CombatTrial::Execution, WeaponKind::None);
  RoomSession carrying(room, trial.position(), trial.state(), {.briefcase = true});
  carrying.step({.executePressed = true});
  ASSERT_TRUE(carrying.executing());
  EXPECT_EQ(bodySprite(carrying), "sprPBagKill_0");

  for (i32 tick = 0; tick < 60 && carrying.executing(); ++tick) {
    carrying.step({.attackPressed = tick % 16 == 0});
  }
  EXPECT_FALSE(carrying.executing());
  EXPECT_TRUE(carrying.state().enemies.front().corpse);
  EXPECT_TRUE(carrying.inventory().briefcase);
}

TEST_F(GameTest, ReturningUpstairsWithTheBriefcaseStartsTheTrain) {
  GameRun run(rooms / "rmTrainstationEntrance.room");
  ASSERT_TRUE(startTrial(run, RunTrial::Briefcase));
  ASSERT_TRUE(run.room().briefcaseArt);
  EXPECT_EQ(run.player().remainingEnemies(), 1u);

  EXPECT_FALSE(run.step({.attackPressed = true}));
  ASSERT_TRUE(run.player().state().briefcase);
  EXPECT_FALSE(run.player().stairsOpen()) << "Without the case the stairs lead nowhere";
  for (i32 tick = 0; tick < 24; ++tick) EXPECT_FALSE(run.step({}));
  const auto target = run.player().state().briefcase->position;
  for (i32 tick = 0; tick < 18; ++tick) {
    const auto delta = target - run.player().position();
    if (glm::length(delta) <= 6) break;
    EXPECT_FALSE(run.step({.movement = glm::normalize(delta)}));
  }
  EXPECT_FALSE(run.step({.secondaryPressed = true, .secondaryReleased = true}));
  ASSERT_TRUE(run.player().inventory().briefcase);
  EXPECT_EQ(run.player().inventory().weapon, WeaponKind::None);
  EXPECT_FALSE(run.player().state().briefcase);
  EXPECT_TRUE(run.player().stairsOpen());
  ASSERT_EQ(run.player().state().weapons.size(), 1u);
  EXPECT_EQ(run.player().state().weapons.front().kind, WeaponKind::Bat);
  EXPECT_EQ(run.player().state().weapons.front().ammo, 12);

  // Neither a click nor a hold can pick up the dropped bat while carrying the briefcase.
  for (i32 tick = 0; tick < 45; ++tick) EXPECT_FALSE(run.step({.secondaryHeld = true}));
  EXPECT_FALSE(run.step({.secondaryReleased = true}));
  EXPECT_TRUE(run.player().inventory().briefcase);
  EXPECT_EQ(run.player().inventory().weapon, WeaponKind::None);
  ASSERT_EQ(run.player().state().weapons.size(), 1u);

  EXPECT_FALSE(run.step({.attackPressed = true}));
  EXPECT_TRUE(bodySprite(run.player()).starts_with("sprPAttackBag_"));

  constexpr PlayerInput down{.movement = {0, 1}};
  bool upstairs = false;
  for (i32 tick = 0; tick < 60 && !upstairs; ++tick) upstairs = run.step(down);
  ASSERT_TRUE(upstairs);
  EXPECT_FALSE(run.room().briefcaseArt);
  EXPECT_TRUE(run.player().inventory().briefcase);
  EXPECT_FALSE(run.player().state().briefcase);
  EXPECT_TRUE(findScene<SubwayScene>(run.player().state().scenes)->train);
  EXPECT_TRUE(bodySprite(run.player()).starts_with("sprPWalkBag_"));

  EXPECT_FALSE(run.player().stairsOpen());
  run.retry();
  EXPECT_TRUE(run.player().inventory().briefcase);
  ASSERT_TRUE(findScene<SubwayScene>(run.player().state().scenes)->train);
  EXPECT_EQ(findScene<SubwayScene>(run.player().state().scenes)->train->ticks, 0);
  EXPECT_EQ(run.player().remainingEnemies(), 0u);
}

}
}
