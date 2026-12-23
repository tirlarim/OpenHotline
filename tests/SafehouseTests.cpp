#include "MissionBot.hpp"
#include "scene/Angles.hpp"
#include "scene/Bar.hpp"
#include "scene/FrontEnd.hpp"
#include "scene/Hideout.hpp"
#include "scene/Mansion.hpp"

namespace oh::test {
namespace {

// The chapters in which the player is the biker.
class RiderTest : public GameTest {
protected:
  // The restaurant with nobody but the enemies that the change adds, or puts elsewhere.
  template <std::invocable<RoomState&> Change>
  void place(GameRun& run, glm::vec2 position, f32 facing, Change change) {
    auto state = run.player().state();
    for (auto& enemy : state.enemies) enemy.active = false;
    state.knives.clear();
    change(state);
    run.setTrial(RoomSession(run.room(), position, std::move(state), run.room().spawnInventory, facing));
  }

  static EnemyState& stand(RoomState& state, EnemyKind kind, glm::vec2 position) {
    auto& enemy = state.enemies.front();
    enemy = spawnEnemy({kind, position, 0}, state.random);
    return enemy;
  }

  // The flats and the bar have no enemies, so nobody needs a map there. The player walks straight from place to place.
  static void follow(GameRun& run, std::initializer_list<glm::vec2> places) {
    for (const auto place : places) {
      for (i32 tick = 0; tick < 400 && glm::distance(run.player().position(), place) > 4; ++tick) run.step({.movement = (place - run.player().position()) * 0.25F});
      EXPECT_LE(glm::distance(run.player().position(), place), 4) << place.x << " " << place.y << " from " << run.player().position().x << " " << run.player().position().y;
    }
  }

  static bool hears(const GameRun& run, Sound sound) { return std::ranges::contains(run.sounds(), sound); }

  std::filesystem::path shop() const { return rooms / "rmNoodleShop.room"; }
};

TEST_F(RiderTest, StoryGoesOnAfterTheCredits) {
  GameRun run(rooms / "rmMansionBalcony.room");
  for (i32 tick = 0; tick < 600 && findScene<BalconyScene>(run.player().state().scenes)->balcony.phase == BalconyPhase::Entry; ++tick) run.step({.movement = {0, -1}});
  for (i32 tick = 0; tick < 6'000 && !run.credits(); ++tick) run.step({.attackPressed = tick % 12 == 0});
  ASSERT_TRUE(run.credits());
  run.leaveCredits();
  for (i32 tick = 0; tick < 60 && !run.partTitle(); ++tick) run.step({});
  ASSERT_TRUE(run.partTitle());
  EXPECT_EQ(run.partTitle()->chapter(), Chapter::Safehouse);
  EXPECT_FALSE(run.finished());
  for (i32 tick = 0; tick < 2'000 && !run.rewind(); ++tick) run.step({});
  ASSERT_TRUE(run.rewind());
  EXPECT_FALSE(run.music());
  EXPECT_EQ(run.rewind()->month(), 7);
  usize tapes = 0;
  while (run.rewind() && !run.rewind()->stopped()) {
    run.step({});
    if (run.rewind()) tapes += run.sounds().size();
  }
  EXPECT_EQ(tapes, 1u);
  ASSERT_TRUE(run.rewind());
  EXPECT_EQ(run.rewind()->month(), 5);
  EXPECT_EQ(run.rewind()->day(), 13);
  EXPECT_EQ(run.music(), Music::ItsSafeNow);
  run.retry();
  for (i32 tick = 0; tick < 100 && run.rewind(); ++tick) run.step({});
  EXPECT_EQ(run.room().id, RoomId::BikerBar);
  EXPECT_EQ(run.music(), Music::ItsSafeNow);
}

TEST_F(RiderTest, SafehousePlaysFromTheBarToTheFlat) {
  GameRun run(rooms / "rmMCBar.room");
  run.startWithMaskMenu();
  EXPECT_FALSE(run.player().choosingMask());
  EXPECT_FALSE(run.player().masked());
  const auto start = run.player().position();
  usize talks = 0;
  bool talked = false;
  for (i32 tick = 0; tick < 2'000 && findScene<BarScene>(run.player().state().scenes)->bar.phase != BarState::Phase::Over; ++tick) {
    run.step({.movement = {1, 0}, .attackPressed = tick % 12 == 0});
    talks += run.player().talking() && !talked;
    talked = run.player().talking();
  }
  EXPECT_EQ(talks, 2u) << "The biker speaks first and then the man on the floor";
  EXPECT_EQ(run.player().position(), start) << "He does not let go of him";
  EXPECT_EQ(run.player().state().effects.stains.back().frame, static_cast<f32>(aubreyMask));

  MissionBot bot(run);
  follow(run, {{221, 80}, {221, 150}, {210, 160}, {210, 400}, {116, 400}, {116, 462}});
  for (i32 tick = 0; tick < 300 && !run.chapterTitle(); ++tick) run.step({.movement = {0, 1}});
  ASSERT_TRUE(run.chapterTitle());
  EXPECT_EQ(run.chapterTitle()->chapter(), Chapter::Safehouse);
  EXPECT_EQ(run.music(), Music::ToTheTop);
  for (i32 tick = 0; tick < 1'000 && run.chapterTitle(); ++tick) run.step({});
  ASSERT_EQ(run.room().id, RoomId::NoodleShop);
  EXPECT_FALSE(run.player().choosingMask()) << "He has his helmet";
  EXPECT_EQ(run.player().inventory().knives, 3);

  bot.go({528, 200});
  bot.clearFloor();
  EXPECT_FALSE(run.player().missionDone());
  EXPECT_FALSE(run.player().hud().bannerText().empty());
  EXPECT_EQ(run.music(), Music::ToTheTop);
  bot.go({436, 368});
  const auto& man = findScene<HideoutScene>(run.player().state().scenes)->man;
  for (i32 tick = 0; tick < 200 && man.phase == HideoutState::Phase::Hidden; ++tick) run.step({.movement = {1, 0}});
  EXPECT_EQ(man.phase, HideoutState::Phase::Noticed);
  for (i32 tick = 0; tick < 200 && !man.held(); ++tick) run.step({.movement = man.position - run.player().position()});
  ASSERT_TRUE(man.held());
  const auto view = run.player().camera().center;
  for (i32 tick = 0; tick < 2'000 && !run.player().missionDone(); ++tick) {
    if (man.held()) EXPECT_EQ(run.player().camera().center, view) << "The mouse does not move the picture of a scene";
    run.step({.look = glm::vec2(tick % 100 < 50 ? 200 : -200, 0), .lookFurther = tick % 80 < 40, .attackPressed = tick % 12 == 0});
  }
  ASSERT_TRUE(run.player().missionDone());
  EXPECT_FALSE(run.player().attacking()) << "He has put the cleaver away";
  EXPECT_EQ(run.music(), Music::Static);
  bot.go({528, 104});
  bot.finish({0, -1}, Chapter::Safehouse, 10, RoomId::BikerHome);
  EXPECT_FALSE(run.finished());
  EXPECT_EQ(run.music(), Music::ItsSafeNow);
}

TEST_F(RiderTest, FunAndGamesPlaysFromTheFlatToTheEnd) {
  GameRun run(rooms / "rmMCSequence2.room");
  run.startWithMaskMenu();
  EXPECT_TRUE(run.player().dateFade());
  for (i32 tick = 0; tick < 300; ++tick) run.step({});
  MissionBot bot(run);
  follow(run, {{148, 124}, {240, 124}, {352, 124}, {372, 149}});
  run.step({.look = glm::vec2(0, 60)});
  run.step({.look = glm::vec2(0, 60), .attackPressed = true});
  ASSERT_TRUE(run.player().talking());
  EXPECT_TRUE(hears(run, Sound::Phone));
  for (i32 tick = 0; tick < 400 && run.player().talking(); ++tick) run.step({.attackPressed = tick % 12 == 0});
  EXPECT_TRUE(run.player().inventory().order);
  follow(run, {{352, 124}, {272, 124}, {272, 362}, {452, 362}, {452, 316}, run.room().stairs.front().arrival});
  bot.leave(run.room().stairs.front().direction, RoomId::BikerHomeHall);
  follow(run, {{272, 316}, {272, 440}});
  for (i32 tick = 0; tick < 60; ++tick) run.step({.movement = {0, tick < 20 ? 1 : 0}});
  EXPECT_FALSE(run.chapterTitle()) << "He puts on his helmet first";
  for (i32 tick = 0; tick < 400 && !run.chapterTitle(); ++tick) run.step({.movement = {0, 1}});
  ASSERT_TRUE(run.chapterTitle());
  EXPECT_EQ(run.music(), Music::Musikk2);
  for (i32 tick = 0; tick < 1'000 && run.chapterTitle(); ++tick) run.step({});
  ASSERT_EQ(run.room().id, RoomId::ArcadeEntrance);

  bot.go({316, 490});
  bot.clearFloor();
  bot.go(run.room().stairs.front().arrival);
  bot.leave(run.room().stairs.front().direction, RoomId::ArcadeFloor);
  EXPECT_TRUE(run.room().rider);
  EXPECT_FALSE(run.player().masked());
  bot.clearFloor();
  bot.waitForTheEnd();
  bot.go(run.room().stairs.front().arrival);
  bot.leave(run.room().stairs.front().direction, RoomId::ArcadeEntrance);
  bot.go({320, 548});
  for (i32 tick = 0; tick < 900 && !run.results(); ++tick) run.step({.movement = {0, 1}});
  ASSERT_TRUE(run.results());
  for (i32 tick = 0; tick < 6'000 && run.results(); ++tick) run.step({.attackPressed = tick % 2 == 0});
  EXPECT_EQ(run.room().id, RoomId::SecondBikerHome);
  EXPECT_FALSE(run.finished());
  EXPECT_TRUE(run.progress().record(Chapter::FunAndGames).cleared);
}

TEST_F(RiderTest, TelephoneIsInReachOnlyBesideIt) {
  struct Place {
    glm::vec2 position;
    glm::vec2 look;
    bool answers;
  };
  for (const auto& [position, look, answers] : {Place{{372, 151}, {0, 60}, true}, {{393, 172}, {-60, 0}, true}, {{372, 192}, {0, -60}, true},
                                              {{372, 151}, {0, -60}, false}, {{372, 130}, {0, 60}, false}}) {
    GameRun run(rooms / "rmMCSequence2.room");
    for (i32 tick = 0; tick < 300; ++tick) run.step({});
    run.setTrial(RoomSession(run.room(), position, run.player().state()));
    for (i32 tick = 0; tick < 60; ++tick) run.step({.look = cursorOver(run.player(), run.player().position() + look)});
    run.step({.look = look, .attackPressed = true});
    EXPECT_EQ(run.player().talking(), answers) << position.x << ' ' << position.y << " look " << look.x << ' ' << look.y;
  }
}

TEST_F(RiderTest, BikeTakesHimAlongItsWholeSideAndOnlyWithTheHelmetOn) {
  for (const f32 side : {-20.0F, 0.0F, 20.0F}) {
    for (const bool below : {false, true}) {
      SCOPED_TRACE(testing::Message() << side << (below ? " below" : " above"));
      GameRun run(rooms / "rmMCSequence2Downstairs.room");
      const auto bike = run.room().bike->pose.position;
      const glm::vec2 start = bike + glm::vec2(side, below ? 45 : -38);
      run.setTrial(RoomSession(run.room(), start, run.player().state(), {.order = true}, 0));
      std::vector<std::string> helmet;
      i32 mounted = 0;
      for (i32 tick = 0; tick < 300 && run.player().car().phase != CarPhase::Departing; ++tick) {
        const bool parked = run.player().car().phase == CarPhase::Parked;
        run.step({.movement = {0, below ? -1 : 1}});
        if (const auto sprite = bodySprite(run.player()); sprite.starts_with("sprMCPutOnHelmet_") && (helmet.empty() || helmet.back() != sprite)) helmet.push_back(sprite);
        if (!roomDraws(run.player(), "sprMCGetOnBike").empty()) {
          std::vector<SpriteDraw> hud;
          run.player().appendHudDraws(hud, {480, 270}, glm::vec2(0));
          EXPECT_TRUE(std::ranges::none_of(hud, [](const SpriteDraw& draw) { return draw.texture.filename().string().starts_with("sprCursor_"); }));
          if (++mounted == 1) EXPECT_LT(glm::distance(run.player().position(), bike), 17) << "He has walked to the seat";
        }
        if (parked && run.player().car().phase != CarPhase::Parked) EXPECT_EQ(helmet.size(), 4u);
      }
      EXPECT_EQ(helmet, (std::vector<std::string>{"sprMCPutOnHelmet_0", "sprMCPutOnHelmet_1", "sprMCPutOnHelmet_2", "sprMCPutOnHelmet_3"}));
      EXPECT_EQ(run.player().car().phase, CarPhase::Departing);
      EXPECT_GE(mounted, 99);
    }
  }
}

TEST_F(RiderTest, CleaverKillsAtOnceButNotABrute) {
  GameRun run(shop());
  for (const auto kind : {EnemyKind::Gunman, EnemyKind::Dog, EnemyKind::Brute}) {
    SCOPED_TRACE(static_cast<i32>(kind));
    place(run, {528, 210}, 180, [&](RoomState& state) { stand(state, kind, {504, 210}); });
    run.setInvulnerable(true);
    run.step({.look = glm::vec2(-40, 0), .attackHeld = true});
    EXPECT_TRUE(hears(run, Sound::Swing));
    EXPECT_EQ(run.player().state().enemies.front().corpse.has_value(), kind != EnemyKind::Brute);
  }
}

TEST_F(RiderTest, TwoKnivesInOneStepHaveTheSameFactor) {
  GameRun run(shop());
  place(run, {528, 220}, 180, [&](RoomState& state) {
    const auto victim = stand(state, EnemyKind::Gunman, {400, 200});
    state.enemies[1] = victim;
    state.enemies[1].position.y += 40;
    for (usize index = 0; index < 2; ++index) {
      auto& enemy = state.enemies[index];
      enemy.mode = EnemyMode::Charge;
      state.knives.push_back({.position = enemy.position, .previous = enemy.position, .direction = 180, .speed = 12});
    }
  });
  run.setInvulnerable(true);
  run.step({});
  EXPECT_EQ(run.player().score().summary(0).kills.defeated, 2);
  EXPECT_EQ(run.player().score().points(), 2 * 800 * 3) << "Two men hunt the biker, so the factor is 3 for both";
}

TEST_F(RiderTest, KnivesKillAndComeBack) {
  GameRun run(shop());
  place(run, {528, 220}, 180, [&](RoomState& state) { stand(state, EnemyKind::Stationary, {400, 220}); });
  run.setInvulnerable(true);
  run.step({.look = glm::vec2(-40, 0), .secondaryHeld = true});
  EXPECT_EQ(run.player().inventory().knives, 2);
  for (i32 tick = 0; tick < 30; ++tick) run.step({.look = glm::vec2(-40, 0)});
  EXPECT_TRUE(run.player().state().enemies.front().corpse);
  EXPECT_TRUE(run.player().state().knives.empty()) << "It stays in the body";

  // The next one sticks in the wall on the right. He walks there and has it again.
  run.step({.look = glm::vec2(0, -40), .secondaryHeld = true});
  for (i32 tick = 0; tick < 40; ++tick) run.step({.look = glm::vec2(0, -40)});
  ASSERT_EQ(run.player().state().knives.size(), 1u);
  EXPECT_EQ(run.player().state().knives.front().speed, 0);
  EXPECT_EQ(run.player().inventory().knives, 1);
  const auto knife = run.player().state().knives.front().position;
  MissionBot bot(run);
  for (i32 tick = 0; tick < 200 && run.player().inventory().knives < 2; ++tick) run.step({.movement = knife - run.player().position()});
  EXPECT_EQ(run.player().inventory().knives, 2);
  EXPECT_TRUE(run.player().state().knives.empty());
}

TEST_F(RiderTest, KnifeFliesPastDogs) {
  GameRun run(shop());
  place(run, {528, 220}, 180, [&](RoomState& state) { stand(state, EnemyKind::Dog, {490, 220}); });
  run.setInvulnerable(true);
  run.step({.look = glm::vec2(-40, 0), .secondaryHeld = true});
  for (i32 tick = 0; tick < 10; ++tick) run.step({.look = glm::vec2(-40, 0)});
  EXPECT_FALSE(run.player().state().enemies.front().corpse);
}

TEST_F(RiderTest, KnivesRunOut) {
  GameRun run(shop());
  place(run, {528, 220}, 180, [](RoomState&) {});
  usize thrown = 0;
  for (i32 tick = 0; tick < 300; ++tick) {
    run.step({.look = glm::vec2(-40, 0), .secondaryHeld = true});
    thrown += hears(run, Sound::Throw);
  }
  EXPECT_EQ(thrown, 3u);
  EXPECT_EQ(run.player().inventory().knives, 0);
}

TEST_F(RiderTest, FinishesWhoeverLiesOnTheFloor) {
  std::set<WeaponKind> bodies;
  for (u32 seed = 0; seed < 12; ++seed) {
    GameRun run(shop());
    place(run, {528, 220}, 180, [&](RoomState& state) {
      auto& enemy = stand(state, EnemyKind::Stationary, {520, 220});
      enemy.knockedOut = true;
      enemy.recovery = 1'000;
      state.random.seed(seed);
    });
    run.setInvulnerable(true);
    run.step({.executePressed = true});
    ASSERT_TRUE(run.player().executing());
    for (i32 tick = 0; tick < 300 && run.player().executing(); ++tick) run.step({.attackPressed = tick % 20 == 0});
    ASSERT_FALSE(run.player().executing());
    const auto& victim = run.player().state().enemies.front();
    ASSERT_TRUE(victim.corpse);
    bodies.insert(*victim.corpse == EnemySprite::FrontSlit ? WeaponKind::Knife : *victim.corpse == EnemySprite::Hewn ? WeaponKind::Axe : WeaponKind::Bat);
    EXPECT_TRUE(run.player().inventory().unarmed());
    EXPECT_EQ(run.player().inventory().knives, 3);
  }
  EXPECT_EQ(bodies.size(), 3u);
}

TEST_F(RiderTest, LeavesWeaponsAndDiesWithoutAMask) {
  GameRun run(shop());
  place(run, {528, 220}, 180, [](RoomState& state) { state.weapons.push_back({WeaponKind::Shotgun, {528, 220}, 0, 0, 0, 1, 1, 6}); });
  EXPECT_EQ(run.player().cursorAction(), CursorAction::None);
  run.step({.secondaryPressed = true, .secondaryHeld = true});
  run.step({.secondaryReleased = true});
  EXPECT_EQ(run.player().state().weapons.size(), 1u);
  place(run, {528, 220}, 180, [&](RoomState& state) { stand(state, EnemyKind::Mobile, {500, 220}); });
  run.setInvulnerable(false);
  for (i32 tick = 0; tick < 600 && !run.player().dead(); ++tick) run.step({.look = glm::vec2(40, 0)});
  ASSERT_TRUE(run.player().dead());
  EXPECT_TRUE(std::ranges::none_of(run.player().state().weapons, [](const WeaponDrop& weapon) { return weapon.used; })) << "He keeps his cleaver";
  const auto& stains = run.player().state().effects.stains;
  EXPECT_FALSE(std::ranges::any_of(stains, [](const Effect& stain) { return stain.sprite == EffectSprite::MaskFront || stain.sprite == EffectSprite::MaskBack; }));
}

// The door of the last room is locked until everybody is dead.
TEST_F(RiderTest, HideoutOpensAfterTheFight) {
  GameRun run(shop());
  const auto locked = [&] {
    const auto& doors = run.player().doors();
    usize count = 0;
    for (usize index = 0; index < doors.size(); ++index) count += doors[index].locked(run.room().doors[index]);
    return count;
  };
  EXPECT_EQ(locked(), 1u);
  place(run, {430, 368}, 0, [](RoomState&) {});
  run.step({});
  EXPECT_EQ(locked(), 0u);
}

TEST_F(RiderTest, MaskOfCharlieLiesInTheKitchen) {
  GameRun run(shop(), {.masks = 1});
  ASSERT_EQ(run.room().hiddenMasks.size(), 1u);
  EXPECT_EQ(run.room().hiddenMasks.front().mask, charlieMask);
  place(run, run.room().hiddenMasks.front().head.position + glm::vec2(0, 10), 90, [](RoomState&) {});
  run.step({.look = glm::vec2(0, -40), .secondaryHeld = true});
  EXPECT_TRUE(run.player().state().masksTaken.test(charlieMask));
  EXPECT_EQ(run.player().inventory().knives, 3) << "The same click throws nothing";
}

TEST_F(RiderTest, CurtainsSwingBack) {
  GameRun run(shop());
  ASSERT_EQ(run.room().banners.size(), 6u);
  place(run, {344, 220}, 180, [](RoomState&) {});
  f32 furthest = 0;
  for (i32 tick = 0; tick < 30; ++tick) {
    run.step({.movement = {-1, 0}});
    for (const auto frame : run.player().state().banners) furthest = std::max(furthest, std::abs(frame - 3));
  }
  EXPECT_GT(furthest, 1);
  for (i32 tick = 0; tick < 60; ++tick) run.step({});
  for (const auto frame : run.player().state().banners) EXPECT_NEAR(frame, 3, 0.2F);
}

TEST_F(RiderTest, StoryOfSafehouseBeginsWithTheTape) {
  GameRun run(rooms / "rmTrainstationEntrance.room");
  run.startStory(Chapter::Safehouse);
  EXPECT_TRUE(run.rewind());
  run.restartMission();
  EXPECT_TRUE(run.rewind());
  run.startStory(Chapter::FunAndGames);
  EXPECT_FALSE(run.showsScene());
  EXPECT_EQ(run.room().id, RoomId::BikerHome);
}

}
}
