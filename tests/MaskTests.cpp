#include "TestSupport.hpp"
#include "scene/Angles.hpp"
#include "scene/Mask.hpp"

namespace openhotline::test {
namespace {

std::vector<SpriteDraw> playerDraws(const WalkSession& player) {
  std::vector<SpriteDraw> draws;
  player.appendPlayerDraws(draws);
  return draws;
}

// The point of the room where the center of a sprite is drawn.
glm::vec2 centerOf(const SpriteDraw& draw, glm::vec2 center) {
  const auto offset = (center - draw.origin) * draw.scale;
  return draw.position + directionVector(draw.rotation) * offset.x + directionVector(draw.rotation - 90) * offset.y;
}

TEST_F(MetroTest, MaskCoversTheHeadInEveryPose) {
  const auto room = loadWalkRoom(rooms / "rmTrainstationEntrance.room.gmx");
  const auto check = [](const WalkSession& player) {
    const auto draws = playerDraws(player);
    ASSERT_GE(draws.size(), 4u);
    const auto& mask = draws.back();
    const auto& shadow = draws[draws.size() - 2];
    EXPECT_EQ(mask.texture.filename(), "sprMasks_0.png") << "The player wears the mask of Richard";
    EXPECT_EQ(mask.color, 0xffffffff);
    EXPECT_EQ(shadow.color, 0x40000000u);
    EXPECT_EQ(mask.rotation, player.facing());
    EXPECT_EQ(mask.depth, draws[draws.size() - 3].depth);
  };
  check(WalkSession(room, room.spawn));
  check(WalkSession(room, room.spawn, std::nullopt, {.briefcase = true}));
  for (const auto weapon : {WeaponKind::None, WeaponKind::Club, WeaponKind::Pipe, WeaponKind::Bat, WeaponKind::Knife}) {
    SCOPED_TRACE(static_cast<i32>(weapon));
    auto strike = makeCombatTrial(room, CombatTrial::Strike, weapon);
    for (i32 tick = 0; tick < 12; ++tick) {
      strike.step({.look = glm::vec2(60, 0), .attackPressed = tick == 0});
      check(strike);
    }
    auto finish = makeCombatTrial(room, CombatTrial::Execution, weapon);
    finish.step({.executePressed = true});
    for (i32 tick = 0; tick < 200 && finish.executing(); ++tick) {
      check(finish);
      finish.step({.attackPressed = true});
    }
    EXPECT_FALSE(finish.executing());
  }
}

TEST_F(MetroTest, MaskTurnsAndMirrorsWithTheBody) {
  const auto room = loadWalkRoom(rooms / "rmTrainstationEntrance.room.gmx");
  constexpr glm::vec2 center{9, 8};
  auto player = makeCombatTrial(room, CombatTrial::Execution, WeaponKind::None);
  player.step({.executePressed = true});
  ASSERT_TRUE(player.executing());
  // The fist execution waits in frame 3, which holds the head ten pixels ahead of the body.
  const auto draws = playerDraws(player);
  const auto head = centerOf(draws.back(), center);
  const auto expected = player.position() + directionVector(player.facing()) * 10.0F;
  EXPECT_NEAR(head.x, expected.x, 0.01F);
  EXPECT_NEAR(head.y, expected.y, 0.01F);

  EXPECT_EQ(maskOffset(MaskPose::Swing, 0), glm::vec2(0, 2));
  EXPECT_EQ(maskOffset(MaskPose::KnifeExecution, 0), glm::vec2(8, 1));
  EXPECT_EQ(maskOffset(MaskPose::Punch, 50), glm::vec2(0, 0)) << "Frames past the table keep its last position";
}

TEST_F(MetroTest, MaskFliesOffOnDeathAndReturnsOnRetry) {
  WalkRun run(rooms / "rmTrainstationEntrance.room.gmx");
  run.setTrial(makeAiTrial(run.room(), AiTrial::MeleeAttack));
  for (i32 tick = 0; tick < 200 && !run.player().dead(); ++tick) run.step({});
  ASSERT_TRUE(run.player().dead());
  EXPECT_TRUE(playerDraws(run.player()).empty());

  const auto masks = [&] {
    std::vector<Effect> result;
    for (const auto& stain : run.player().state().effects.stains) {
      if (stain.sprite == EffectSprite::MaskFront || stain.sprite == EffectSprite::MaskBack) result.push_back(stain);
    }
    return result;
  };
  ASSERT_EQ(masks().size(), 1u);
  const auto thrown = masks().front();
  EXPECT_NEAR(glm::distance(thrown.position, run.player().position()), 24, 0.01F);
  for (i32 tick = 0; tick < 60; ++tick) run.step({});
  ASSERT_EQ(masks().size(), 1u) << "The mask stays on the floor";
  EXPECT_EQ(masks().front().speed, 0);
  EXPECT_GT(glm::distance(masks().front().position, thrown.position), 8);

  run.retry();
  EXPECT_TRUE(masks().empty());
  EXPECT_FALSE(playerDraws(run.player()).empty());
}

}
}
