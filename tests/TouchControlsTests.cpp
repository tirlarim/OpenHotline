#include "app/TouchControls.hpp"
#include <types/types.h>
#include <glm/geometric.hpp>
#include <gtest/gtest.h>
#include <algorithm>
#include <ranges>
#include <string>
#include <vector>

namespace oh::test {
namespace {

using Phase = TouchControls::Phase;
using Press = TouchControls::Press;
using Button = TouchControls::Button;

// The fingers of a player on a view of 480 by 270.
class TouchTest : public testing::Test {
protected:
  TouchControls controls;
  TouchFacts facts{.stage = TouchStage::Fight};
  const glm::vec2 attack = controls.center(Button::Attack);
  const glm::vec2 secondary = controls.center(Button::Secondary);
  // Neither a button nor the part of the view that walks.
  const glm::vec2 open{300, 100};

  std::vector<Press> touch(u64 finger, Phase phase, glm::vec2 place) {
    std::vector<Press> presses;
    for (const auto& asked : controls.touch(finger, phase, place, facts)) presses.push_back(asked.press);
    return presses;
  }

  PlayerInput input() const {
    PlayerInput input;
    controls.apply(input, facts);
    return input;
  }

  std::vector<SpriteDraw> draws() const {
    std::vector<SpriteDraw> draws;
    controls.append(draws, facts);
    return draws;
  }

  // The place of the knob, which is the last ring that the controls draw for a stick.
  static bool shows(const std::vector<SpriteDraw>& draws, std::string_view texture, glm::vec2 place) {
    return std::ranges::any_of(draws, [&](const SpriteDraw& draw) { return draw.texture == texture && glm::distance(draw.position, place) < 1; });
  }
};

const std::vector<Press> nothing;

TEST_F(TouchTest, WalkStickStaysWhereTheFingerLanded) {
  EXPECT_EQ(touch(1, Phase::Down, {60, 200}), nothing);
  EXPECT_EQ(input().movement, glm::vec2(0, 0)) << "The finger has not moved yet";
  touch(1, Phase::Move, {63, 200});
  EXPECT_EQ(input().movement, glm::vec2(0, 0)) << "A small push is no push";
  touch(1, Phase::Move, {80, 200});
  EXPECT_EQ(input().movement, glm::vec2(1, 0));
  EXPECT_TRUE(input().assist);

  // Far outside of the ring the stick is at its rim, and its middle has not followed the finger.
  touch(1, Phase::Move, {200, 200});
  EXPECT_EQ(input().movement, glm::vec2(1, 0));
  EXPECT_TRUE(shows(draws(), "sprTouchRing_3", {84, 200})) << "The knob stays at the rim";
  touch(1, Phase::Move, {60, 260});
  EXPECT_EQ(input().movement, glm::vec2(0, 1)) << "Back over the middle and down";
  touch(1, Phase::Move, {61, 201});
  EXPECT_EQ(input().movement, glm::vec2(0, 0)) << "Only the middle stops him";
  touch(1, Phase::Up, {61, 201});
  EXPECT_EQ(input().movement, glm::vec2(0, 0));
}

TEST_F(TouchTest, GunFiresWhenTheFingerLeaves) {
  facts.gun = facts.armed = true;
  EXPECT_EQ(touch(1, Phase::Down, attack), nothing) << "A shot is loud, so the finger aims first";
  EXPECT_FALSE(input().attackHeld);
  EXPECT_FALSE(input().look) << "Without a pull the nearest enemy is the target";

  touch(1, Phase::Move, attack + glm::vec2(0, -20));
  ASSERT_TRUE(input().look);
  EXPECT_NEAR(input().look->x, 0, 0.01F);
  EXPECT_LT(input().look->y, -40) << "The crosshair stands above the player";
  EXPECT_FALSE(input().attackHeld);

  // The finger goes far beyond the ring and a little back. It still aims from the place where it landed.
  touch(1, Phase::Move, attack + glm::vec2(-200, 0));
  touch(1, Phase::Move, attack + glm::vec2(-150, 0));
  EXPECT_LT(input().look->x, -90);
  EXPECT_NEAR(input().look->y, 0, 0.01F);
  EXPECT_FALSE(input().attackHeld);

  EXPECT_EQ(touch(1, Phase::Up, attack + glm::vec2(-150, 0)), std::vector{Press::Attack});
  EXPECT_TRUE(input().attackHeld) << "A short burst";
  EXPECT_LT(input().look->x, -90) << "The shots go where the finger aimed";
  facts.step += 8;
  EXPECT_FALSE(input().attackHeld);
  EXPECT_TRUE(input().look) << "He keeps looking there for a moment";
  facts.step += 45;
  EXPECT_FALSE(input().look);
}

TEST_F(TouchTest, FingerThatComesBackCallsTheShotOff) {
  facts.gun = facts.armed = true;
  touch(1, Phase::Down, attack);
  touch(1, Phase::Move, attack + glm::vec2(30, 0));
  touch(1, Phase::Move, attack + glm::vec2(2, 1));
  EXPECT_EQ(touch(1, Phase::Up, attack + glm::vec2(2, 1)), nothing);
  EXPECT_FALSE(input().attackHeld);

  // A tap without a pull is a quick shot at the nearest enemy.
  touch(1, Phase::Down, attack);
  EXPECT_EQ(touch(1, Phase::Up, attack), std::vector{Press::Attack});
}

TEST_F(TouchTest, GunFiresAtOnceIfTheOptionsSaySo) {
  facts.gun = facts.armed = true;
  facts.gunFire = GunFire::OnTouch;
  EXPECT_EQ(touch(1, Phase::Down, attack), std::vector{Press::Attack});
  EXPECT_TRUE(input().attackHeld);
  touch(1, Phase::Move, attack + glm::vec2(20, 0));
  EXPECT_TRUE(input().attackHeld);
  EXPECT_GT(input().look->x, 40);
  EXPECT_EQ(touch(1, Phase::Up, attack + glm::vec2(20, 0)), nothing);
  EXPECT_FALSE(input().attackHeld);
}

TEST_F(TouchTest, GunFiresAtTheRimIfTheOptionsSaySo) {
  facts.gun = facts.armed = true;
  facts.gunFire = GunFire::AtRim;
  const auto fuchsia = [&](std::string_view texture) {
    const auto all = draws();
    return std::ranges::any_of(all, [&](const SpriteDraw& draw) { return draw.texture == texture && draw.color == 0xff8c3cffU; });
  };
  EXPECT_EQ(touch(1, Phase::Down, attack), nothing);
  EXPECT_EQ(touch(1, Phase::Move, attack + glm::vec2(12, 0)), nothing) << "A small pull only aims";
  EXPECT_GT(input().look->x, 40);
  EXPECT_FALSE(input().attackHeld);
  EXPECT_FALSE(fuchsia("sprTouchDisc_3"));

  EXPECT_EQ(touch(1, Phase::Move, attack + glm::vec2(22, 0)), std::vector{Press::Attack}) << "At the rim it fires";
  EXPECT_TRUE(input().attackHeld);
  EXPECT_TRUE(fuchsia("sprTouchDisc_0") && fuchsia("sprTouchDisc_3")) << "The button and its knob show the fire";
  // Far outside of the ring the stick is still at its rim, and the middle has not followed the finger.
  EXPECT_EQ(touch(1, Phase::Move, attack + glm::vec2(200, 0)), nothing) << "The gun goes on, it does not start again";
  EXPECT_TRUE(input().attackHeld);
  touch(1, Phase::Move, attack + glm::vec2(0, -150));
  EXPECT_TRUE(input().attackHeld) << "Around the rim the fire turns with the finger";
  EXPECT_LT(input().look->y, -90);
  touch(1, Phase::Move, attack + glm::vec2(0, -20));
  EXPECT_TRUE(input().attackHeld) << "A finger that trembles at the rim does not stop it";
  touch(1, Phase::Move, attack + glm::vec2(0, -14));
  EXPECT_FALSE(input().attackHeld) << "Back inside the ring it only aims again";
  EXPECT_LT(input().look->y, -40);
  EXPECT_EQ(touch(1, Phase::Move, attack + glm::vec2(0, -23)), std::vector{Press::Attack});
  EXPECT_EQ(touch(1, Phase::Up, attack + glm::vec2(0, -23)), nothing) << "The finger leaves, and the fire ends";
  EXPECT_FALSE(input().attackHeld);

  // A finger that aimed and never got to the rim keeps the shot.
  facts.step += 100;
  touch(1, Phase::Down, attack);
  touch(1, Phase::Move, attack + glm::vec2(12, 0));
  EXPECT_EQ(touch(1, Phase::Up, attack + glm::vec2(12, 0)), nothing);
  EXPECT_FALSE(input().attackHeld);
  // A tap without a pull is a quick shot at the nearest enemy, as with a gun that fires when the finger leaves.
  facts.step += 100;
  touch(1, Phase::Down, attack);
  EXPECT_EQ(touch(1, Phase::Up, attack), std::vector{Press::Attack});
  EXPECT_TRUE(input().attackHeld);
  facts.step += 8;
  EXPECT_FALSE(input().attackHeld);

  // Fists hit as the finger lands, whatever the gun does.
  facts.gun = facts.armed = false;
  EXPECT_EQ(touch(1, Phase::Down, attack), std::vector{Press::Attack});
  EXPECT_EQ(touch(1, Phase::Move, attack + glm::vec2(24, 0)), nothing);
  EXPECT_EQ(touch(1, Phase::Up, attack + glm::vec2(24, 0)), nothing);
}

TEST_F(TouchTest, FistsAndBatsHitAsTheFingerLands) {
  for (const bool armed : {false, true}) {
    facts.armed = armed;
    EXPECT_EQ(touch(1, Phase::Down, attack), std::vector{Press::Attack});
    EXPECT_TRUE(input().attackHeld);
    EXPECT_EQ(touch(1, Phase::Up, attack), nothing);
    EXPECT_FALSE(input().attackHeld);
  }
}

TEST_F(TouchTest, SecondButtonTakesThrowsAndDrops) {
  facts.armed = true;
  // A tap takes or throws, as a click of the right mouse button does.
  EXPECT_EQ(touch(1, Phase::Down, secondary), std::vector{Press::Secondary});
  EXPECT_TRUE(input().secondaryHeld);
  EXPECT_EQ(touch(1, Phase::Up, secondary), std::vector{Press::SecondaryRelease});
  EXPECT_FALSE(input().secondaryHeld);

  // A pull aims the throw. The game must not count the steps meanwhile, or it would drop the weapon.
  touch(1, Phase::Down, secondary);
  facts.step += 5;
  touch(1, Phase::Move, secondary + glm::vec2(0, -20));
  EXPECT_FALSE(input().secondaryHeld);
  EXPECT_LT(input().look->y, -40);
  facts.step += 60;
  EXPECT_EQ(touch(1, Phase::Up, secondary + glm::vec2(0, -20)), std::vector{Press::SecondaryRelease});
  EXPECT_LT(input().look->y, -40) << "The throw goes where the finger aimed";

  // Back in the middle, the finger keeps the weapon.
  facts.step += 100;
  touch(1, Phase::Down, secondary);
  touch(1, Phase::Move, secondary + glm::vec2(0, -20));
  touch(1, Phase::Move, secondary);
  EXPECT_EQ(touch(1, Phase::Up, secondary), nothing);

  // A finger that rests drops the weapon after twenty steps. If it moves afterwards, it must not pick the weapon up again.
  touch(1, Phase::Down, secondary);
  facts.step += 30;
  EXPECT_TRUE(input().secondaryHeld);
  touch(1, Phase::Move, secondary + glm::vec2(0, -20));
  EXPECT_TRUE(input().secondaryHeld);
}

TEST_F(TouchTest, FingerOnTheOpenViewLooksAndLocks) {
  EXPECT_EQ(touch(1, Phase::Down, open), nothing);
  touch(1, Phase::Move, open + glm::vec2(10, 0));
  EXPECT_GT(input().look->x, 40);
  EXPECT_FALSE(input().attackHeld) << "Looking never attacks";
  EXPECT_FALSE(input().lookFurther);
  touch(1, Phase::Move, open + glm::vec2(22, 0));
  EXPECT_TRUE(input().lookFurther) << "At the rim he looks further";
  EXPECT_EQ(touch(1, Phase::Up, open + glm::vec2(22, 0)), nothing);

  // A short tap picks the enemy under the finger. Its place counts from the middle of the view.
  touch(2, Phase::Down, open);
  facts.step += 5;
  const auto asked = controls.touch(2, Phase::Up, open, facts);
  ASSERT_EQ(asked.size(), 1u);
  EXPECT_EQ(asked.front().press, Press::Tap);
  EXPECT_EQ(asked.front().place, open - glm::vec2(240, 135));

  // The same on the side that walks.
  touch(3, Phase::Down, {100, 100});
  EXPECT_EQ(touch(3, Phase::Up, {100, 100}), std::vector{Press::Tap});
  // A finger that stays is no tap.
  touch(4, Phase::Down, open);
  facts.step += 40;
  EXPECT_EQ(touch(4, Phase::Up, open), nothing);
}

TEST_F(TouchTest, EveryFingerHasItsOwnJob) {
  facts.gun = facts.armed = true;
  touch(1, Phase::Down, {60, 200});
  touch(2, Phase::Down, attack);
  touch(1, Phase::Move, {60, 170});
  touch(2, Phase::Move, attack + glm::vec2(24, 0));
  EXPECT_EQ(input().movement, glm::vec2(0, -1));
  EXPECT_GT(input().look->x, 90);
  // A second finger on a button that is down changes nothing.
  EXPECT_EQ(touch(3, Phase::Down, attack), nothing);
  EXPECT_EQ(touch(3, Phase::Up, attack), nothing);
  EXPECT_EQ(touch(2, Phase::Up, attack + glm::vec2(24, 0)), std::vector{Press::Attack});
  EXPECT_EQ(input().movement, glm::vec2(0, -1));
  // The system takes a finger away, for example for a gesture of its own.
  touch(1, Phase::Cancel, {60, 170});
  EXPECT_EQ(input().movement, glm::vec2(0, 0));
}

TEST_F(TouchTest, OtherButtonsPressOnce) {
  EXPECT_EQ(touch(1, Phase::Down, controls.center(Button::Finish)), std::vector{Press::Finish});
  EXPECT_EQ(touch(1, Phase::Up, controls.center(Button::Finish)), nothing);
  EXPECT_EQ(touch(1, Phase::Down, controls.center(Button::Back)), std::vector{Press::Back});

}

TEST_F(TouchTest, RestartWaitsForATapAfterTheDeath) {
  // The thumbs are still on the screen when the player dies, and one of them often taps the attack button again.
  touch(1, Phase::Down, attack);
  touch(2, Phase::Down, {60, 200});
  facts.step = 100;
  facts.stage = TouchStage::Dead;
  controls.follow(facts);
  EXPECT_EQ(touch(1, Phase::Up, attack), nothing) << "A finger of the fight does not try again";
  EXPECT_EQ(touch(3, Phase::Down, attack), nothing);
  EXPECT_EQ(touch(3, Phase::Up, attack), nothing) << "A tap at the moment of the death does not try again";
  facts.step = 120;
  controls.follow(facts);
  EXPECT_EQ(touch(3, Phase::Down, attack), nothing);
  EXPECT_EQ(touch(3, Phase::Up, attack), nothing) << "The player sees his death first";

  facts.step = 130;
  controls.follow(facts);
  EXPECT_EQ(touch(2, Phase::Up, {60, 200}), nothing) << "Nor does a finger that has rested since the fight";
  for (const auto place : {open, attack, glm::vec2(60, 200)}) {
    EXPECT_EQ(touch(4, Phase::Down, place), nothing) << "The finger tries again as it leaves";
    EXPECT_EQ(touch(4, Phase::Up, place), std::vector{Press::Restart}) << "A tap anywhere tries again";
  }
  touch(5, Phase::Down, open);
  touch(5, Phase::Move, open + glm::vec2(80, 0));
  EXPECT_EQ(touch(5, Phase::Up, open + glm::vec2(80, 0)), nothing) << "A finger that slides is no tap";
  touch(6, Phase::Down, open);
  EXPECT_EQ(touch(6, Phase::Cancel, open), nothing) << "Nor is one that the system takes away";
  EXPECT_EQ(touch(7, Phase::Down, controls.center(Button::Back)), std::vector{Press::Back}) << "The pause opens at once";
  touch(7, Phase::Up, controls.center(Button::Back));

  // After the restart the next death waits again.
  facts.step = 200;
  facts.stage = TouchStage::Fight;
  controls.follow(facts);
  facts.stage = TouchStage::Dead;
  controls.follow(facts);
  touch(8, Phase::Down, open);
  EXPECT_EQ(touch(8, Phase::Up, open), nothing);
}

TEST_F(TouchTest, MenusTakeTapsWhereTheyLand) {
  facts.stage = TouchStage::Menu;
  facts.arrows = false;
  for (const auto place : {glm::vec2(60, 200), open, attack}) {
    EXPECT_EQ(touch(1, Phase::Down, place), nothing) << "A menu waits for the finger to leave";
    EXPECT_EQ(input().movement, glm::vec2(0, 0)) << "There is no stick in a menu";
    const auto asked = controls.touch(1, Phase::Up, place, facts);
    ASSERT_EQ(asked.size(), 1U);
    EXPECT_EQ(asked.front().press, Press::Tap);
    EXPECT_EQ(asked.front().place, place - glm::vec2(240, 135)) << "From the center of the view";
  }
  EXPECT_EQ(draws().size(), 5U) << "Nothing but the way back: a ring with a shadow and a fill, and its icon with a shadow";

  // A finger that slides away has changed its mind.
  touch(1, Phase::Down, open);
  touch(1, Phase::Move, open + glm::vec2(30, 0));
  EXPECT_EQ(touch(1, Phase::Up, open + glm::vec2(30, 0)), nothing);
  touch(1, Phase::Down, open);
  EXPECT_EQ(touch(1, Phase::Cancel, open), nothing);

  // The first page of the title has no way back: it would close the game.
  facts.back = false;
  touch(1, Phase::Down, controls.center(Button::Back));
  EXPECT_EQ(touch(1, Phase::Up, controls.center(Button::Back)), std::vector{Press::Tap}) << "Only a tap there";
  EXPECT_FALSE(shows(draws(), "sprTouchRing_2", controls.center(Button::Back)));
  EXPECT_TRUE(draws().empty());

  facts.stage = TouchStage::Pause;
  facts.back = true;
  touch(1, Phase::Down, open);
  EXPECT_EQ(touch(1, Phase::Up, open), std::vector{Press::Tap});

  facts.stage = TouchStage::Scene;
  EXPECT_EQ(touch(1, Phase::Down, {60, 200}), std::vector{Press::Attack}) << "A finger anywhere goes on";
}

TEST_F(TouchTest, ArrowsHoldTheirDirection) {
  facts.stage = TouchStage::Menu;
  facts.arrows = true;
  const auto previous = controls.center(Button::Previous);
  const auto next = controls.center(Button::Next);
  EXPECT_EQ(previous, glm::vec2(24, 135));
  EXPECT_EQ(next, glm::vec2(456, 135));
  EXPECT_TRUE(shows(draws(), "sprTouchRing_1", previous));
  EXPECT_TRUE(shows(draws(), "sprTouchRing_1", next));

  EXPECT_EQ(touch(1, Phase::Down, next), nothing);
  EXPECT_EQ(input().movement, glm::vec2(1, 0)) << "Like a key that is down";
  touch(1, Phase::Move, next + glm::vec2(0, 6));
  EXPECT_EQ(input().movement, glm::vec2(1, 0));
  EXPECT_EQ(touch(1, Phase::Up, next), nothing) << "An arrow is no tap";
  EXPECT_EQ(input().movement, glm::vec2(0, 0));
  touch(1, Phase::Down, {2, 140});
  EXPECT_EQ(input().movement, glm::vec2(-1, 0)) << "A thumb at the very edge still means the arrow";
  touch(1, Phase::Up, {2, 140});

  facts.arrows = false;
  touch(1, Phase::Down, next);
  EXPECT_EQ(input().movement, glm::vec2(0, 0)) << "Without arrows the place is a line like any other";
  EXPECT_FALSE(shows(draws(), "sprTouchRing_1", next));
}

TEST_F(TouchTest, PageThatFollowsTheFingerTellsATapFromADrag) {
  facts.scrolls = true;
  // The row of chapters in the menu, and the column of masks, where the stage is that of a talk.
  for (const auto stage : {TouchStage::Menu, TouchStage::Talk}) {
    SCOPED_TRACE(static_cast<i32>(stage));
    facts.stage = stage;
    EXPECT_EQ(touch(1, Phase::Down, open), nothing) << "Nothing happens as the finger lands, not even in a talk";
    touch(1, Phase::Move, open + glm::vec2(3, 0));
    EXPECT_FALSE(input().drag) << "A finger that stays where it landed still taps";
    const auto asked = controls.touch(1, Phase::Up, open + glm::vec2(3, 0), facts);
    ASSERT_EQ(asked.size(), 1U);
    EXPECT_EQ(asked.front().press, Press::Tap);
    EXPECT_EQ(asked.front().place, open - glm::vec2(240, 135)) << "Where it landed";

    touch(1, Phase::Down, open);
    touch(1, Phase::Move, open + glm::vec2(-6, 0));
    EXPECT_EQ(input().drag, glm::vec2(0, 0)) << "The page moves from where the finger has left the slack, so it does not jump";
    touch(1, Phase::Move, open + glm::vec2(-60, 2));
    EXPECT_EQ(input().drag, glm::vec2(-54, 2));
    EXPECT_FALSE(input().look) << "The finger drags and points at nothing, so no crosshair follows it";
    touch(2, Phase::Down, open + glm::vec2(0, 50));
    touch(2, Phase::Move, open + glm::vec2(90, 50));
    EXPECT_EQ(input().drag, glm::vec2(-54, 2)) << "A second finger does not pull at the page";
    EXPECT_EQ(touch(2, Phase::Up, open + glm::vec2(90, 50)), nothing);
    touch(1, Phase::Move, open);
    EXPECT_EQ(input().drag, glm::vec2(6, 0));
    EXPECT_EQ(touch(1, Phase::Up, open), nothing) << "A finger that has dragged taps nothing, even back where it landed";
    EXPECT_FALSE(input().drag);

    touch(1, Phase::Down, open);
    touch(1, Phase::Move, open + glm::vec2(-60, 0));
    EXPECT_TRUE(input().drag);
    touch(1, Phase::Cancel, open + glm::vec2(-60, 0));
    EXPECT_FALSE(input().drag) << "The system has taken the finger away";
  }

  // A finger that pointed in a talk a moment ago points no more once the masks are there.
  facts.stage = TouchStage::Talk;
  facts.scrolls = false;
  touch(1, Phase::Down, open);
  touch(1, Phase::Up, open);
  ASSERT_TRUE(input().look);
  facts.scrolls = true;
  EXPECT_FALSE(input().look);
  facts.step += 2;

  // The other menus keep the wider slack of a line, and nothing follows the finger there.
  facts.stage = TouchStage::Menu;
  facts.scrolls = false;
  touch(1, Phase::Down, open);
  touch(1, Phase::Move, open + glm::vec2(8, 0));
  EXPECT_FALSE(input().drag);
  EXPECT_EQ(touch(1, Phase::Up, open + glm::vec2(8, 0)), std::vector{Press::Tap});
}

TEST_F(TouchTest, TalksTakeAFingerLikeTheMouse) {
  facts.stage = TouchStage::Talk;
  EXPECT_EQ(touch(1, Phase::Down, {100, 100}), std::vector{Press::Attack}) << "A talk goes on at once";
  EXPECT_EQ(input().look, glm::vec2(-140, -35)) << "The finger points like the mouse";
  EXPECT_FALSE(input().attackHeld);
  EXPECT_EQ(input().movement, glm::vec2(0, 0));
  EXPECT_EQ(touch(1, Phase::Up, {100, 100}), nothing);
  EXPECT_EQ(input().look, glm::vec2(-140, -35)) << "The step that reads the click still sees where it was";
  facts.step += 2;
  EXPECT_FALSE(input().look);
  EXPECT_EQ(draws().size(), 5U) << "Nothing but the pause";
}

TEST_F(TouchTest, WeaponFillsTheAttackButton) {
  const auto shape = [&](CollisionBox bounds) {
    facts.armed = true;
    facts.weapon = SpriteDraw{.texture = "sprWeapons_5", .source = {0, 0, 60, 60}, .origin = {30, 24}, .rotation = 45};
    facts.weaponBounds = bounds;
    const auto all = draws();
    const auto weapon = std::ranges::find_if(all, [](const SpriteDraw& draw) { return draw.texture == "sprWeapons_5" && draw.color == 0xffffffff; });
    EXPECT_NE(weapon, all.end());
    return weapon == all.end() ? SpriteDraw{} : *weapon;
  };
  // A knife of 12 by 3 pixels grows to twice its size, and its middle stands in the middle of the ring.
  const auto knife = shape({-5, -2, 7, 1});
  EXPECT_EQ(knife.scale, glm::vec2(2, 2));
  EXPECT_EQ(knife.position + glm::vec2(1, -0.5F) * 2.0F, attack);
  EXPECT_EQ(knife.rotation, 0);
  // A rifle is large enough as it is.
  EXPECT_EQ(shape({-16, -4, 15, 7}).scale, glm::vec2(1, 1));
  // The tiny throwing knife grows three times, and the long cue shrinks into the ring.
  EXPECT_EQ(shape({-4, 5, 4, 8}).scale, glm::vec2(3, 3));
  EXPECT_NEAR(shape({-20, -1, 24, 1}).scale.x * 44, 34, 0.01F);
}

TEST_F(TouchTest, AttackButtonShowsWhatItUses) {
  const auto icon = [&](usize frame) { return shows(draws(), "sprTouchIcon_" + std::to_string(frame), attack); };
  EXPECT_TRUE(icon(4)) << "A fist";
  for (const auto& [use, frame] : {std::pair(UseAction::Take, 0), std::pair(UseAction::Put, 6), std::pair(UseAction::Phone, 7),
                                   std::pair(UseAction::Talk, 8), std::pair(UseAction::Open, 9), std::pair(UseAction::Use, 10)}) {
    facts.use = use;
    EXPECT_TRUE(icon(static_cast<usize>(frame))) << frame;
    EXPECT_FALSE(icon(4)) << "No fist where the button does something else";
  }

  // A gun waits for the finger to leave, but something to use answers at once and does not fire afterwards.
  facts.gun = facts.armed = true;
  facts.use = UseAction::Phone;
  EXPECT_EQ(touch(1, Phase::Down, attack), std::vector{Press::Attack});
  facts.use.reset();
  EXPECT_EQ(touch(1, Phase::Up, attack), nothing);
  EXPECT_EQ(touch(1, Phase::Down, attack), nothing) << "Without it the gun aims first again";
  EXPECT_EQ(touch(1, Phase::Up, attack), std::vector{Press::Attack});
}

TEST_F(TouchTest, FingerThatAnswersThePhoneLetsGoInTheTalk) {
  facts.use = UseAction::Phone;
  EXPECT_EQ(touch(1, Phase::Down, attack), std::vector{Press::Attack});
  // The talk begins under the finger, and the finger leaves while somebody speaks.
  facts.use.reset();
  facts.stage = TouchStage::Talk;
  facts.step = 10;
  controls.follow(facts);
  EXPECT_EQ(touch(1, Phase::Up, attack), nothing);

  facts.stage = TouchStage::Fight;
  facts.step = 100;
  controls.follow(facts);
  EXPECT_FALSE(input().attackHeld) << "No finger holds the attack after the talk";
  // A button that is down is filled with the fuchsia of the interface.
  const auto all = draws();
  EXPECT_FALSE(std::ranges::any_of(all, [&](const SpriteDraw& draw) { return draw.texture == "sprTouchDisc_0" && draw.position == attack && draw.color == 0x968c3cffU; }))
      << "The button is not down";
  EXPECT_EQ(touch(2, Phase::Down, attack), std::vector{Press::Attack}) << "The button works again";
  EXPECT_EQ(touch(2, Phase::Up, attack), nothing);
  EXPECT_FALSE(input().attackHeld);
}

TEST_F(TouchTest, FingerThatLandsAgainUnderTheSameNumberHasLeftBefore) {
  // The system numbers a finger by its record in memory, so a new finger often has the number of an old one. Here the
  // game never heard the old finger leave.
  touch(7, Phase::Down, {60, 200});
  facts.stage = TouchStage::Talk;
  EXPECT_EQ(touch(7, Phase::Down, open), std::vector{Press::Attack}) << "The new finger goes on with the talk";
  // The talk ends with that tap, and the finger leaves in the fight.
  facts.stage = TouchStage::Fight;
  touch(7, Phase::Up, open);
  facts.stage = TouchStage::Talk;
  EXPECT_EQ(touch(8, Phase::Down, open), std::vector{Press::Attack}) << "The next talk takes taps too";
  touch(8, Phase::Up, open);
  facts.stage = TouchStage::Fight;
  EXPECT_EQ(input().movement, glm::vec2(0, 0)) << "Nobody walks for the old finger";
}

TEST_F(TouchTest, FingersOfTheFightLetGoInThePause) {
  touch(1, Phase::Down, {60, 200});
  touch(1, Phase::Move, {80, 200});
  EXPECT_EQ(input().movement, glm::vec2(1, 0));
  facts.stage = TouchStage::Pause;
  controls.follow(facts);
  touch(1, Phase::Up, {80, 200});
  facts.stage = TouchStage::Fight;
  controls.follow(facts);
  EXPECT_EQ(input().movement, glm::vec2(0, 0)) << "He does not walk on alone after the pause";
}

TEST_F(TouchTest, PauseIsFaintUntilTouched) {
  const auto pause = controls.center(Button::Back);
  const auto alphaOf = [&] {
    const auto all = draws();
    const auto ring = std::ranges::find_if(all, [&](const SpriteDraw& draw) { return draw.texture == "sprTouchRing_2" && draw.position == pause; });
    return ring == all.end() ? 0U : ring->color >> 24;
  };
  EXPECT_LT(alphaOf(), 30U) << "A faint shape in a fight";
  EXPECT_EQ(touch(1, Phase::Down, pause), std::vector{Press::Back});
  touch(1, Phase::Up, pause);
  EXPECT_EQ(alphaOf(), 255U) << "A touch shows it";
  facts.step += 179;
  EXPECT_EQ(alphaOf(), 255U);
  facts.step += 1;
  EXPECT_LT(alphaOf(), 30U) << "Three seconds later it fades again";
  facts.stage = TouchStage::Menu;
  EXPECT_EQ(alphaOf(), 255U) << "The way back of a menu is always clear";
}

TEST_F(TouchTest, FightControlsWaitForACalmMoment) {
  const auto fightRings = [&] {
    const auto all = draws();
    return std::ranges::count_if(all, [](const SpriteDraw& draw) {
      // The pause and its shadow stay.
      return draw.texture.string().starts_with("sprTouchRing") && glm::distance(draw.position, glm::vec2(20, 20)) > 2;
    });
  };
  EXPECT_GT(fightRings(), 0);
  facts.stage = TouchStage::Talk;
  facts.step = 100;
  controls.follow(facts);
  EXPECT_EQ(fightRings(), 0) << "A talk or a cut scene shows nothing but the pause";
  facts.stage = TouchStage::Fight;
  facts.step = 101;
  controls.follow(facts);
  EXPECT_EQ(fightRings(), 0) << "A moment between two lines does not flash the buttons";
  facts.step = 130;
  controls.follow(facts);
  EXPECT_GT(fightRings(), 0) << "Half a second later the fight goes on";
}

TEST_F(TouchTest, PuzzleFollowsTheFinger) {
  facts.stage = TouchStage::Puzzle;
  EXPECT_EQ(touch(1, Phase::Down, {100, 100}), std::vector{Press::Attack});
  touch(1, Phase::Move, {120, 150});
  EXPECT_EQ(input().look, glm::vec2(-120, 15));
  EXPECT_TRUE(input().attackHeld) << "The finger drags a letter";
  touch(1, Phase::Up, {120, 150});
  EXPECT_FALSE(input().look);
  EXPECT_FALSE(input().attackHeld);
}

TEST_F(TouchTest, ButtonsShowWhatTheyDo) {
  const auto icon = [&](usize frame, Button button) { return shows(draws(), "sprTouchIcon_" + std::to_string(frame), controls.center(button)); };
  const auto lit = [&](Button button, usize ring) {
    const auto all = draws();
    return std::ranges::any_of(all, [&](const SpriteDraw& draw) {
      return draw.texture == "sprTouchDisc_" + std::to_string(ring) && draw.position == controls.center(button) && (draw.color & 0xffffff) != 0;
    });
  };
  EXPECT_TRUE(icon(4, Button::Attack)) << "A fist";
  EXPECT_TRUE(icon(0, Button::Secondary)) << "An open hand";
  EXPECT_TRUE(icon(3, Button::Back)) << "The pause";
  EXPECT_FALSE(lit(Button::Finish, 1));

  facts.armed = true;
  EXPECT_TRUE(icon(1, Button::Secondary)) << "A thrown weapon";
  facts.takes = true;
  EXPECT_TRUE(icon(0, Button::Secondary)) << "The weapon on the floor comes first";
  facts.finishes = true;
  EXPECT_TRUE(lit(Button::Finish, 1));

  // The weapon in his hands, in its own colors, and its rounds below.
  facts.weapon = SpriteDraw{.texture = "sprWeapons_1", .source = {0, 0, 60, 60}, .origin = {30, 24}, .rotation = 45, .depth = 7};
  facts.rounds = {SpriteDraw{.texture = "fntScore", .source = {0, 0, 8, 8}}};
  const auto armed = draws();
  const auto weapon = std::ranges::find_if(armed, [&](const SpriteDraw& draw) { return draw.texture == "sprWeapons_1" && draw.position == controls.center(Button::Attack); });
  ASSERT_NE(weapon, armed.end());
  EXPECT_TRUE(!weapon->white && weapon->rotation == 0) << "In its own colors";
  EXPECT_FALSE(icon(4, Button::Attack));
  EXPECT_TRUE(shows(armed, "fntScore", {472, 256}));

  EXPECT_FALSE(lit(Button::Attack, 0));
  touch(1, Phase::Down, controls.center(Button::Attack));
  EXPECT_TRUE(lit(Button::Attack, 0));
  touch(1, Phase::Up, controls.center(Button::Attack));

  facts.stage = TouchStage::Menu;
  EXPECT_TRUE(icon(5, Button::Back)) << "The way back";
  EXPECT_FALSE(icon(0, Button::Secondary));

  // A mouse or a key takes over, and the controls of the screen go away until the next touch.
  facts.stage = TouchStage::Fight;
  touch(1, Phase::Down, {60, 200});
  touch(1, Phase::Move, {90, 200});
  controls.deactivate();
  EXPECT_FALSE(controls.active());
  EXPECT_TRUE(draws().empty());
  EXPECT_EQ(input().movement, glm::vec2(0, 0)) << "No finger stays down behind the mouse";
  touch(1, Phase::Down, open);
  EXPECT_TRUE(controls.active());
  EXPECT_FALSE(draws().empty());
}

}
}
