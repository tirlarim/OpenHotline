#include "TestSupport.hpp"
#include "app/GamepadControls.hpp"
#include "scene/Angles.hpp"
#include <glm/geometric.hpp>

namespace oh::test {
namespace {

using Press = GamepadControls::Press;

class GamepadTest : public testing::Test {
protected:
  GamepadControls pad;
  TouchFacts facts{.stage = TouchStage::Fight};
  const std::vector<Press> nothing;

  std::vector<Press> push(PadButton button, bool down = true) { return pad.button(button, down, facts); }
  std::vector<Press> move(PadAxis axis, f32 value) { return pad.axis(axis, value, facts); }

  PlayerInput input(f32 facing = 0) const {
    PlayerInput input{.look = glm::vec2(5, 5), .assist = true};
    pad.apply(input, facts, facing);
    return input;
  }
};

TEST_F(GamepadTest, LeftStickWalksAtAnyAngleAtFullSpeed) {
  move(PadAxis::LeftX, 0.1F);
  move(PadAxis::LeftY, 0.1F);
  EXPECT_EQ(input().movement, glm::vec2(0)) << "A stick that only trembles walks nowhere";
  move(PadAxis::LeftX, 0.3F);
  move(PadAxis::LeftY, -0.4F);
  const auto walk = input().movement;
  EXPECT_NEAR(glm::length(walk), 1, 1e-5F);
  EXPECT_NEAR(directionOf(walk), directionOf(glm::vec2(0.3F, -0.4F)), 1e-3F);
  push(PadButton::Left);
  EXPECT_EQ(input().movement, glm::vec2(-1, 0)) << "The pad walks like the keys";
}

TEST_F(GamepadTest, RightStickAimsAndTheAimStaysWhereItWas) {
  move(PadAxis::LeftX, 0.6F);
  EXPECT_NEAR(glm::distance(*input(90).look, directionVector(90) * (GamepadControls::aimDead * GamepadControls::aimReach)), 0, 1e-3F)
      << "Before the first aim the crosshair lies where the player looks";
  EXPECT_FALSE(input().assist) << "Nothing aims for him";
  move(PadAxis::RightX, 0.2F);
  EXPECT_NEAR(directionOf(*input(90).look), 90, 1e-3F) << "A stick near the middle does not turn him";
  move(PadAxis::RightX, 0.8F);
  move(PadAxis::RightY, -0.4F);
  const auto aim = glm::vec2(0.8F, -0.4F) * GamepadControls::aimReach;
  EXPECT_NEAR(glm::distance(*input().look, aim), 0, 1e-3F);
  pad.follow(facts);
  // The stick springs back one axis after the other within a frame.
  move(PadAxis::RightX, 0);
  move(PadAxis::RightY, 0);
  pad.follow(facts);
  EXPECT_NEAR(glm::distance(*input().look, aim), 0, 1e-3F) << "He keeps looking there, as in scrXboxPlayerLook";
  facts.stage = TouchStage::Talk;
  pad.follow(facts);
  facts.stage = TouchStage::Fight;
  EXPECT_NEAR(glm::distance(glm::normalize(*input(180).look), directionVector(180)), 0, 1e-3F) << "After a talk he looks where the scene has turned him";
}

TEST_F(GamepadTest, TriggersAttackAndThrow) {
  EXPECT_EQ(move(PadAxis::RightTrigger, 0.05F), nothing);
  EXPECT_EQ(move(PadAxis::RightTrigger, 0.5F), std::vector{Press::Attack});
  EXPECT_EQ(move(PadAxis::RightTrigger, 0.9F), nothing) << "One pull, one blow";
  EXPECT_TRUE(input().attackHeld) << "A held trigger fires on";
  EXPECT_EQ(move(PadAxis::RightTrigger, 0), nothing);
  EXPECT_FALSE(input().attackHeld);

  EXPECT_EQ(move(PadAxis::LeftTrigger, 0.5F), std::vector{Press::Secondary});
  EXPECT_TRUE(input().secondaryHeld) << "A held trigger drops the weapon beside him";
  EXPECT_EQ(move(PadAxis::LeftTrigger, 0), std::vector{Press::SecondaryRelease});
  EXPECT_EQ(push(PadButton::RightShoulder), nothing) << "The shoulder that also takes in GMX is free here";
  push(PadButton::RightShoulder, false);
}

TEST_F(GamepadTest, ActionsFollowTheButtonsOfTheSettings) {
  Settings settings;
  settings.bind(PadAction::Take, PadInput::RightShoulder);
  settings.bind(PadAction::Attack, PadInput::West);
  pad.bind(settings.buttons);
  EXPECT_EQ(push(PadButton::RightShoulder), std::vector{Press::Secondary});
  EXPECT_EQ(push(PadButton::RightShoulder, false), std::vector{Press::SecondaryRelease});
  EXPECT_EQ(move(PadAxis::LeftTrigger, 0.9F), nothing) << "The trigger has lost its action";
  EXPECT_EQ(move(PadAxis::RightTrigger, 0.9F), nothing);
  EXPECT_EQ(push(PadButton::West), std::vector{Press::Attack});
  EXPECT_TRUE(input().attackHeld);
  EXPECT_FALSE(input().secondaryHeld);
}

TEST_F(GamepadTest, ButtonsOfAFight) {
  EXPECT_EQ(push(PadButton::South), std::vector{Press::Finish});
  EXPECT_EQ(push(PadButton::South, false), nothing);
  EXPECT_EQ(push(PadButton::RightStick), std::vector{Press::Lock});
  EXPECT_EQ(push(PadButton::Start), std::vector{Press::Back}) << "Start pauses";
  EXPECT_EQ(push(PadButton::East), nothing);
  push(PadButton::LeftShoulder);
  EXPECT_TRUE(input().lookFurther) << "As Shift on the keys";

  facts.stage = TouchStage::Dead;
  EXPECT_EQ(push(PadButton::South), std::vector{Press::Restart});
  EXPECT_EQ(push(PadButton::Start), std::vector{Press::Restart});
  EXPECT_EQ(move(PadAxis::RightTrigger, 0.5F), nothing) << "A trigger does not try again";
}

TEST_F(GamepadTest, MenusTakeTheStickAsThePad) {
  facts.stage = TouchStage::Menu;
  push(PadButton::Start);
  move(PadAxis::LeftY, 0.3F);
  EXPECT_EQ(input().movement, glm::vec2(0));
  move(PadAxis::LeftY, 0.7F);
  EXPECT_EQ(input().movement, glm::vec2(0, 1));
  EXPECT_FALSE(input().look) << "A menu has no crosshair";
  // Each button that an action may have also tells the page of the gamepad which one it was.
  EXPECT_EQ(push(PadButton::South), (std::vector{Press::Bind, Press::Confirm}));
  EXPECT_EQ(pad.lastPressed(), PadInput::South);
  EXPECT_EQ(push(PadButton::Start), std::vector{Press::Confirm});
  EXPECT_EQ(push(PadButton::East), (std::vector{Press::Bind, Press::Back}));
  EXPECT_EQ(move(PadAxis::LeftTrigger, 0.9F), std::vector{Press::Bind});
  EXPECT_EQ(pad.lastPressed(), PadInput::LeftTrigger);
  EXPECT_EQ(push(PadButton::RightStick), std::vector{Press::Bind});
  EXPECT_EQ(push(PadButton::Up), nothing) << "The pad only chooses";

  facts.stage = TouchStage::Talk;
  EXPECT_EQ(push(PadButton::South), std::vector{Press::Confirm}) << "A talk goes on";
  EXPECT_EQ(push(PadButton::Start), std::vector{Press::Back}) << "and Start pauses it";
  EXPECT_EQ(move(PadAxis::LeftTrigger, 0), nothing);
  EXPECT_EQ(move(PadAxis::RightTrigger, 0.9F), std::vector{Press::Confirm}) << "The attack goes on as well, like the left mouse button";
  EXPECT_EQ(move(PadAxis::LeftTrigger, 0.9F), nothing);
  EXPECT_TRUE(input().secondaryHeld) << "Held, it skips the talk";
  facts.stage = TouchStage::Puzzle;
  EXPECT_EQ(push(PadButton::East), std::vector{Press::Back});
}

TEST_F(GamepadTest, ResultsOfferTheMissionAgainOnTheirLastPage) {
  facts.stage = TouchStage::Scene;
  EXPECT_EQ(push(PadButton::West), nothing) << "Nobody loses his points by a wrong button before";
  push(PadButton::West, false);
  facts.replays = true;
  EXPECT_EQ(push(PadButton::West), std::vector{Press::Restart});
  EXPECT_EQ(push(PadButton::South), std::vector{Press::Confirm});
}

TEST_F(GamepadTest, NintendoConfirmsWithItsA) {
  // SDL names the buttons by their place, and the A of this pad is at the right.
  pad.setBrand(PadBrand::Nintendo);
  facts.stage = TouchStage::Menu;
  EXPECT_EQ(push(PadButton::East), (std::vector{Press::Bind, Press::Confirm}));
  EXPECT_EQ(push(PadButton::South), (std::vector{Press::Bind, Press::Back}));
  facts.stage = TouchStage::Talk;
  EXPECT_EQ(push(PadButton::East, false), nothing);
  EXPECT_EQ(push(PadButton::East), std::vector{Press::Confirm});
  facts.stage = TouchStage::Dead;
  EXPECT_EQ(push(PadButton::East), std::vector{Press::Restart});
  facts.stage = TouchStage::Fight;
  push(PadButton::South, false);
  EXPECT_EQ(push(PadButton::South), std::vector{Press::Finish}) << "The actions of a fight keep their places";
  EXPECT_EQ(input().pad, PadBrand::Nintendo);
}

TEST_F(GamepadTest, PuzzleCarriesALetterUnderItsCrosshair) {
  // objPuzzle: the left stick moves the crosshair 3 pixels a step, and the right trigger carries the letter under it.
  facts.stage = TouchStage::Pause;
  facts.step = 10;
  pad.follow(facts);
  move(PadAxis::LeftX, 0.9F);
  facts.stage = TouchStage::Puzzle;
  pad.follow(facts);
  EXPECT_EQ(*input().look, glm::vec2(0)) << "The puzzle opens with the crosshair in the middle";
  facts.step = 14;
  pad.follow(facts);
  EXPECT_EQ(*input().look, glm::vec2(12, 0)) << "Four steps, whatever the frames";
  move(PadAxis::LeftX, 0.3F);
  move(PadAxis::LeftY, -0.3F);
  facts.step = 15;
  pad.follow(facts);
  EXPECT_EQ(*input().look, glm::vec2(12, -3)) << "Up and down it moves sooner than sideways";
  move(PadAxis::LeftX, 1);
  facts.step = 1'000;
  pad.follow(facts);
  EXPECT_EQ(input().look->x, GamepadControls::puzzleReach.x) << "The crosshair stays in the picture";
  EXPECT_EQ(input().movement, glm::vec2(0));

  EXPECT_EQ(move(PadAxis::RightTrigger, 0.9F), std::vector{Press::Attack});
  EXPECT_TRUE(input().attackHeld);
  EXPECT_EQ(move(PadAxis::RightTrigger, 0), nothing);
  EXPECT_FALSE(input().attackHeld) << "The letter stays where the trigger lets it go";
  EXPECT_EQ(push(PadButton::South), nothing);
  EXPECT_EQ(push(PadButton::Back), std::vector{Press::Back}) << "scrXboxPuzzleQuit";
  EXPECT_EQ(push(PadButton::East), std::vector{Press::Back});
}

TEST_F(GamepadTest, MouseKeysAndFingersTakeOverAgain) {
  EXPECT_EQ(input().look, glm::vec2(5, 5)) << "An untouched gamepad changes nothing";
  move(PadAxis::LeftX, 0.1F);
  EXPECT_FALSE(pad.active()) << "Nor does one that trembles on the table";
  move(PadAxis::LeftX, 0.8F);
  ASSERT_TRUE(pad.active());
  EXPECT_FALSE(input().assist);
  EXPECT_TRUE(input().pad) << "The hints name its buttons";
  pad.deactivate();
  EXPECT_EQ(input().look, glm::vec2(5, 5));
  EXPECT_TRUE(input().assist);
  EXPECT_FALSE(input().pad);
}

}
}
