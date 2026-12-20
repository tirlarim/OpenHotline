#include "TestSupport.hpp"

#include "scene/Angles.hpp"
#include "scene/FrontEnd.hpp"
#include "scene/Homecoming.hpp"
#include "scene/Hospital.hpp"

namespace oh::test {
namespace {

constexpr glm::vec2 couch{262, 204};

class TraumaTest : public MetroTest {
protected:
  static const HospitalState& ward(const WalkRun& run) { return findScene<HospitalScene>(run.player().state().scenes)->ward; }
  static const HospitalArt& hospital(const WalkSession& player) { return findScene<HospitalScene>(player.state().scenes)->art(); }
  static HospitalState& ward(WalkRoomState& state) { return findScene<HospitalScene>(state.scenes)->ward; }

  // A run in a room of the hospital where nobody looks at the patient.
  static void dismissStaff(WalkRun& run, glm::vec2 place) {
    auto state = run.player().state();
    ward(state).staff.clear();
    run.setTrial(WalkSession(run.room(), place, std::move(state)));
  }

  // Stops in front of a point, because the patient needs some steps to brake.
  static glm::vec2 steer(glm::vec2 from, glm::vec2 before, glm::vec2 target) {
    const auto ahead = from + 3.0F * (from - before);
    const auto axis = [](f32 way) { return way > 4 ? 1.0F : way < -4 ? -1.0F : 0.0F; };
    return {axis(target.x - ahead.x), axis(target.y - ahead.y)};
  }

  static void walk(WalkRun& run, std::initializer_list<glm::vec2> points) {
    for (const auto point : points) {
      auto before = run.player().position();
      for (i32 tick = 0; tick < 900 && glm::distance(run.player().position(), point) > 6; ++tick) {
        const auto position = run.player().position();
        run.step({.movement = steer(position, before, point)});
        before = position;
      }
      ASSERT_LE(glm::distance(run.player().position(), point), 6) << point.x << ' ' << point.y << " from " << run.player().position().x << ' ' << run.player().position().y;
    }
  }

  // A place of the patient at a step of the doctors.
  struct Stop {
    i32 time;
    glm::vec2 place;
  };

  static void sneak(WalkRun& run, i32& clock, std::span<const Stop> stops) {
    auto before = run.player().position();
    for (usize index = 1; index < stops.size(); ++index) {
      const auto& from = stops[index - 1];
      const auto& to = stops[index];
      for (; clock < to.time; ++clock) {
        const auto share = std::clamp(static_cast<f32>(clock + 1 - from.time) / static_cast<f32>(to.time - from.time), 0.0F, 1.0F);
        const auto position = run.player().position();
        run.step({.movement = steer(position, before, glm::mix(from.place, to.place, share))});
        before = position;
        ASSERT_FALSE(ward(run).witness) << clock << " at " << position.x << ' ' << position.y;
      }
    }
  }

  static void leaveByTheWindow(WalkRun& run) {
    run.step({.attackPressed = true});
    ASSERT_EQ(ward(run).window, HospitalState::WindowPhase::Out);
    for (i32 tick = 0; tick < 400 && run.player().position().y < 528; ++tick) run.step({.movement = {0, 1}});
    ASSERT_EQ(run.player().position().y, 528);
    run.step({.attackPressed = true});
    ASSERT_EQ(ward(run).window, HospitalState::WindowPhase::In);
    for (i32 tick = 0; tick < 200 && ward(run).outside(); ++tick) run.step({});
    ASSERT_EQ(ward(run).window, HospitalState::WindowPhase::Open);
  }
};

TEST_F(TraumaTest, ChapterBeginsAtHomeAndEndsWithTheWalkHome) {
  WalkRun run(rooms / "rmSequence12bDownstairs.room");
  EXPECT_EQ(run.room().id, chapterInfo(Chapter::Trauma).intro);
  EXPECT_EQ(run.music(), Music::TurfIntro);
  EXPECT_FALSE(run.player().dateFade());
  const auto stroll = [&](std::initializer_list<glm::vec2> points) {
    for (const auto point : points) {
      for (i32 tick = 0; tick < 400 && glm::distance(run.player().position(), point) > 4; ++tick) run.step({.movement = point - run.player().position()});
      ASSERT_LE(glm::distance(run.player().position(), point), 4) << point.x << ' ' << point.y;
    }
  };
  stroll({{600, 210}, {380, 210}, {380, 60}});
  for (i32 tick = 0; tick < 200 && run.room().id == RoomId::HomecomingHall; ++tick) run.step({.movement = {1, 0}});
  ASSERT_EQ(run.room().id, RoomId::Homecoming);
  EXPECT_EQ(run.music(), Music::TurfIntro);
  // He can go back and come again.
  for (i32 tick = 0; tick < 200 && run.room().id == RoomId::Homecoming; ++tick) run.step({.movement = {-1, 0}});
  ASSERT_EQ(run.room().id, RoomId::HomecomingHall);
  for (i32 tick = 0; tick < 200 && run.room().id == RoomId::HomecomingHall; ++tick) run.step({.movement = {1, 0}});
  ASSERT_EQ(run.room().id, RoomId::Homecoming);

  stroll({{550, 60}, {550, 122}, {352, 122}, {336, 230}, {336, 296}, {265, 296}});
  for (i32 tick = 0; tick < 100 && !run.player().talking(); ++tick) run.step({.movement = {0, -1}});
  ASSERT_TRUE(run.player().talking());
  finishConversation(run);
  for (i32 tick = 0; tick < 200 && !run.player().dead(); ++tick) run.step({.movement = {0, 1}});
  ASSERT_TRUE(run.player().dead());
  for (i32 tick = 0; tick < 60; ++tick) run.step({});
  EXPECT_EQ(run.player().hud().prompt(), texts().hud->restart);
  const auto body = run.player().fallen();
  run.retry();
  for (i32 tick = 0; tick < 60 && run.room().id == RoomId::Homecoming; ++tick) run.step({});
  ASSERT_EQ(run.room().id, RoomId::Coma) << "There is no other try";
  EXPECT_EQ(run.music(), Music::SilverLights);
  const auto lying = roomDraws(run.player(), run.room().deathFrames[4].front().texture.native());
  ASSERT_FALSE(lying.empty());
  EXPECT_EQ(lying.back().position, body.position + glm::vec2(0, 80));
  EXPECT_EQ(run.player().state().fallen->angle, body.angle);

  stroll({{472, 464}, {472, 376}, {336, 376}, {265, 376}});
  for (i32 tick = 0; tick < 100 && !run.player().talking(); ++tick) run.step({.movement = {0, -1}});
  ASSERT_TRUE(run.player().talking());
  finishConversation(run);
  stroll({{265, 376}, {336, 376}, {336, 310}});
  EXPECT_TRUE(findScene<ComaScene>(run.player().state().scenes)->coma.patient());
  stroll({{336, 160}, {336, 100}});
  for (i32 tick = 0; tick < 200 && !findScene<ComaScene>(run.player().state().scenes)->coma.ends(); ++tick) run.step({.movement = {0, -1}});
  for (i32 tick = 0; tick < 1'000 && !run.chapterTitle(); ++tick) run.step({.movement = {1, 0}});
  ASSERT_TRUE(run.chapterTitle());
  EXPECT_EQ(run.chapterTitle()->chapter(), Chapter::Trauma);
  EXPECT_EQ(run.music(), Music::Flatline);

  for (i32 tick = 0; tick < 600 && run.chapterTitle(); ++tick) run.step({});
  ASSERT_EQ(run.room().id, RoomId::HospitalTalk);
  i32 speeches = 0;
  for (i32 tick = 0; tick < 4'000 && run.room().id == RoomId::HospitalTalk; ++tick) {
    const bool talked = run.player().talking();
    run.step({.attackPressed = tick % 12 == 0});
    if (!talked && run.player().talking()) ++speeches;
  }
  EXPECT_EQ(speeches, 6);
  ASSERT_EQ(run.room().id, RoomId::HospitalFloor);
  EXPECT_TRUE(run.player().dateFade());
  EXPECT_EQ(run.music(), Music::Flatline);
  EXPECT_EQ(run.musicVolume(), 1);

  const auto first = ward(run).staff.front().position;
  i32 clock = 1;
  for (i32 tick = 0; tick < 200 && ward(run).staff.front().position == first; ++tick) run.step({});
  const auto follow = [&](std::initializer_list<glm::vec2> points) {
    for (const auto point : points) {
      auto before = run.player().position();
      for (; clock < 600 && glm::distance(run.player().position(), point) > 6; ++clock) {
        const auto position = run.player().position();
        run.step({.movement = steer(position, before, point)});
        before = position;
      }
      ASSERT_LE(glm::distance(run.player().position(), point), 6);
    }
  };
  follow({{160, 402}, {58, 404}, {54, 372}});
  for (bool clicked = false; clock < 600; ++clock) {
    const auto& outside = ward(run);
    const bool arrives = outside.window == HospitalState::WindowPhase::Along && run.player().position().y >= 528;
    run.step({.movement = outside.outside() ? glm::vec2(0, 1) : glm::vec2(0), .attackPressed = arrives || !std::exchange(clicked, true)});
  }
  ASSERT_EQ(ward(run).window, HospitalState::WindowPhase::Open);
  // The way to the card, back to the locked door, and through the rooms of the staff to the elevator.
  constexpr Stop toCard[]{{600, {55, 530}}, {612, {55, 550}}, {618, {65, 560}}, {645, {110, 565}}, {669, {150, 565}}, {690, {185, 530}},
                          {702, {205, 530}}, {807, {205, 530}}, {828, {240, 565}}, {852, {280, 530}}, {867, {305, 530}}, {873, {315, 540}},
                          {903, {365, 490}}, {927, {405, 490}}, {945, {435, 460}}, {960, {440, 435}}, {1125, {440, 435}}, {1158, {390, 380}},
                          {1179, {355, 380}}, {1212, {310, 325}}, {1401, {310, 325}}, {1437, {250, 265}}, {1464, {255, 220}},
                          {1482, {225, 190}}, {1506, {185, 180}}, {1524, {155, 210}}, {1536, {135, 210}}, {1554, {105, 180}}};
  sneak(run, clock, toCard);
  ASSERT_FALSE(HasFatalFailure());
  for (; clock < 1'656; ++clock) {
    run.step({.movement = ward(run).hasCard ? glm::vec2(0) : steer(run.player().position(), run.player().position(), {97, 177}), .attackPressed = clock % 10 == 0});
  }
  EXPECT_TRUE(ward(run).hasCard);
  constexpr Stop toLock[]{{1656, {98, 178}}, {1677, {135, 210}}, {1689, {155, 210}}, {1707, {185, 180}},
                          {1719, {205, 180}}, {1743, {245, 205}}, {1761, {275, 175}}};
  sneak(run, clock, toLock);
  ASSERT_FALSE(HasFatalFailure());
  const auto& lock = run.player().doors()[*hospital(run.player()).lockedDoor];
  for (; clock < 1'800; ++clock) {
    run.step({.movement = lock.unlocked ? glm::vec2(0) : steer(run.player().position(), run.player().position(), {286, 176}), .attackPressed = clock % 8 == 0});
  }
  EXPECT_FALSE(run.player().doors()[*hospital(run.player()).lockedDoor].locked(run.room().doors[*hospital(run.player()).lockedDoor]));
  // Nobody comes into this room, so he can rest here.
  for (auto before = run.player().position(); clock < 2'050; ++clock) {
    const auto position = run.player().position();
    run.step({.movement = steer(position, before, {330, 170})});
    before = position;
  }
  constexpr Stop toElevator[]{{2050, {330, 170}}, {2074, {370, 170}}, {2095, {405, 135}}, {2104, {405, 120}}, {2125, {440, 85}},
                              {2140, {465, 85}}, {2149, {480, 100}}, {2173, {480, 140}}, {2179, {490, 150}}, {2194, {515, 150}},
                              {2272, {515, 150}}, {2281, {530, 160}}, {2290, {530, 175}}, {2320, {580, 225}}, {2332, {600, 210}},
                              {2482, {600, 210}}, {2506, {640, 205}}, {2536, {690, 155}}, {2668, {690, 155}}, {2707, {690, 220}},
                              {2725, {660, 250}}, {2746, {660, 285}}, {2761, {685, 310}}, {2764, {690, 305}}};
  sneak(run, clock, toElevator);
  ASSERT_FALSE(HasFatalFailure());
  const auto approach = [&](glm::vec2 point, auto&& arrived) {
    auto before = run.player().position();
    for (i32 tick = 0; tick < 600 && !arrived(); ++tick) {
      const auto position = run.player().position();
      run.step({.movement = steer(position, before, point)});
      before = position;
    }
  };
  approach({740, 304}, [&] { return run.room().id == RoomId::HospitalEntrance; });
  ASSERT_EQ(run.room().id, RoomId::HospitalEntrance);
  EXPECT_FALSE(run.player().dateFade());

  clock = 0;
  for (; clock < 100; ++clock) run.step({.movement = {clock > 80 ? -1.0F : 0.0F, 0}});
  constexpr Stop toTheDoor[]{{100, {690, 305}}, {118, {660, 335}}, {175, {565, 240}}, {187, {565, 220}}, {211, {525, 180}},
                             {247, {465, 180}}, {262, {440, 160}}, {268, {430, 170}}, {436, {430, 170}}, {442, {420, 180}},
                             {544, {250, 180}}, {553, {245, 195}}, {586, {190, 250}}, {682, {190, 250}}, {739, {95, 345}}, {763, {55, 305}}};
  sneak(run, clock, toTheDoor);
  ASSERT_FALSE(HasFatalFailure());
  EXPECT_FALSE(run.progress().record(Chapter::Trauma).cleared);
  approach({20, 304}, [&] { return run.walkHome().has_value(); });
  ASSERT_TRUE(run.walkHome());
  EXPECT_EQ(run.music(), Music::TurfIntro);
  EXPECT_EQ(run.musicVolume(), 1);
  EXPECT_TRUE(run.progress().record(Chapter::Trauma).cleared);
  EXPECT_EQ(run.progress().record(Chapter::Trauma).bestGrade, 15);
  EXPECT_EQ(run.progress().record(Chapter::Trauma).highScore, 0);
  i32 steps = 0;
  for (; steps < 2'000 && run.walkHome(); ++steps) run.step({});
  EXPECT_NEAR(steps, 895, 10);
  EXPECT_FALSE(run.finished());
  EXPECT_EQ(run.room().id, RoomId::FourteenthHomeHall) << "The next chapter begins in front of his apartment";
}

TEST_F(TraumaTest, MurdererWaitsForThePlayerAndNobodyElse) {
  WalkRun run(rooms / "rmSequence12b.room");
  auto& player = run.player();
  // Invulnerable trials must not keep the story from going on.
  run.setInvulnerable(true);
  const auto state = player.state();
  run.setTrial(WalkSession(run.room(), {356, 362}, state));
  run.step({});
  ASSERT_TRUE(run.player().talking()) << "The girl";
  EXPECT_TRUE(findScene<MurderScene>(run.player().state().scenes)->murder.girlMet);
  finishConversation(run);
  for (i32 tick = 0; tick < 60; ++tick) run.step({});
  EXPECT_FALSE(run.player().talking());
  EXPECT_EQ(findScene<MurderScene>(run.player().state().scenes)->murder.phase, MurderState::Phase::Waiting);
  run.setTrial(WalkSession(run.room(), {300, 130}, state));
  for (i32 tick = 0; tick < 60; ++tick) run.step({});
  EXPECT_FALSE(run.player().talking()) << "A wall is between them";
  // He sees the player from his couch, although his own furniture is in the way.
  i32 noticed = 0;
  for (f32 angle = 180; angle < 360; angle += 30) {
    const auto place = findArt<MurderArt>(run.room().scenes)->position + 60.0F * directionVector(angle);
    if (overlaps(run.room(), place)) continue;
    run.setTrial(WalkSession(run.room(), place, state));
    for (i32 tick = 0; tick < 5; ++tick) run.step({});
    if (run.player().talking()) ++noticed;
  }
  EXPECT_GE(noticed, 2);

  run.setTrial(WalkSession(run.room(), couch, state));
  run.step({});
  ASSERT_TRUE(run.player().talking());
  EXPECT_GT(roomDraws(run.player(), "sprAssassinSitUzi_").size(), 0u);
  finishConversation(run);
  i32 shots = 0;
  for (i32 tick = 0; tick < 200 && !run.player().dead(); ++tick) {
    const auto before = run.player().position();
    run.setInvulnerable(true);
    run.step({.movement = {1, 1}});
    EXPECT_EQ(run.player().position() == before || run.player().dead(), true) << "He cannot run away";
    const auto fired = static_cast<i32>(std::ranges::count(run.sounds(), Sound::Silencer));
    shots += fired;
    if (fired > 0) {
      const auto& shell = run.player().state().effects.stains.back();
      ASSERT_EQ(shell.sprite, EffectSprite::PistolShell);
      EXPECT_NEAR(std::remainder(shell.direction - findScene<MurderScene>(run.player().state().scenes)->murder.angle + 95, 360.0F), 0, 15.1F) << "The shells fly to the side";
    }
  }
  ASSERT_TRUE(run.player().dead());
  EXPECT_GT(shots, 0);
  EXPECT_EQ(roomDraws(run.player(), "sprAssassinSitUzi_").size(), 0u);
  EXPECT_GT(roomDraws(run.player(), "sprAssassinUzi_").size(), 0u);
}

TEST_F(TraumaTest, DreamKeepsItsDoorsShutUntilTheSpeechIsOver) {
  WalkRun run(rooms / "rmSequence12c.room");
  const auto& room = run.room();
  EXPECT_EQ(run.player().viewLights({480, 270}).size(), 1u);
  run.step({});
  EXPECT_TRUE(run.noisy());
  EXPECT_TRUE(std::ranges::contains(run.sounds(), Sound::Noise));
  for (i32 tick = 0; tick < 30; ++tick) run.step({});
  EXPECT_EQ(run.player().viewLights({480, 270}).size(), 3u) << "Two lamps and the player";
  const auto hall = room.doors[doorAt(room, {320, 341})];
  EXPECT_TRUE(run.player().doors()[doorAt(room, {320, 341})].locked(hall));
  i32 noise = 0;
  for (i32 tick = 0; tick < 2'000; ++tick) {
    run.step({});
    noise += run.noisy();
  }
  EXPECT_GT(noise, 20) << "The noise comes back now and then";

  run.setTrial(WalkSession(room, {264, 300}, run.player().state()));
  run.step({});
  ASSERT_TRUE(run.player().talking());
  finishConversation(run);
  run.step({});
  EXPECT_FALSE(run.player().doors()[doorAt(room, {320, 341})].locked(hall));
  EXPECT_TRUE(run.noisy());

  // The key to restart keeps the dream going.
  run.retry();
  EXPECT_EQ(run.room().id, RoomId::Coma);
  EXPECT_FALSE(run.player().dead());

  auto state = run.player().state();
  findScene<ComaScene>(state.scenes)->coma.phase = ComaState::Phase::Awake;
  run.setTrial(WalkSession(room, {352, 90}, std::move(state)));
  run.step({});
  EXPECT_TRUE(bodySprite(run.player()).starts_with("sprPWalkHospital_"));
  for (i32 tick = 0; tick < 60 && !findScene<ComaScene>(run.player().state().scenes)->coma.ends(); ++tick) run.step({.movement = {0, -1}});
  ASSERT_TRUE(findScene<ComaScene>(run.player().state().scenes)->coma.ends());
  const auto place = run.player().position();
  const auto facing = run.player().facing();
  for (i32 tick = 0; tick < 100; ++tick) run.step({.movement = {1, 0}, .look = glm::vec2(0, 50)});
  EXPECT_EQ(run.player().position(), place);
  EXPECT_EQ(run.player().facing(), facing);
  EXPECT_TRUE(bodySprite(run.player()).starts_with("sprPHeadExplode_"));
  // He fades away slowly, and so does the music.
  i32 fading = 0;
  for (i32 tick = 0; tick < 1'000 && !run.chapterTitle(); ++tick) {
    run.step({});
    if (run.fade() > 0) ++fading;
  }
  EXPECT_TRUE(run.chapterTitle());
  EXPECT_NEAR(fading, 360, 5);
}

TEST_F(TraumaTest, PatientWalksSlowlyAndGetsAHeadache) {
  WalkRun run(rooms / "rmHospitalTopFloor.room");
  EXPECT_FALSE(run.player().choosingMask());
  run.startWithMaskMenu();
  EXPECT_FALSE(run.player().choosingMask());
  EXPECT_FALSE(run.player().masked());
  EXPECT_TRUE(run.player().dateFade());
  dismissStaff(run, {640, 520});
  const auto& player = run.player();
  EXPECT_FLOAT_EQ(player.dizzyView()->dizziness, 0.1F);
  i32 steps = 0;
  bool tinnitus = false;
  f32 angle = 0;
  for (; steps < 400 && !ward(run).headache; ++steps) {
    const auto before = player.position();
    run.step({.movement = {0, steps / 100 % 2 ? 1.0F : -1.0F}});
    EXPECT_LE(glm::distance(before, player.position()), 3.2F);
    tinnitus |= std::ranges::contains(run.sounds(), Sound::Tinnitus);
    angle = std::max(angle, std::abs(player.camera().angle));
  }
  EXPECT_NEAR(steps, 231, 4);
  EXPECT_TRUE(tinnitus);
  EXPECT_GT(angle, 8);
  const auto place = player.position();
  i32 pain = 0;
  for (; pain < 400 && ward(run).headache; ++pain) run.step({.movement = {0, -1}, .look = glm::vec2(90, 0)});
  EXPECT_NEAR(pain, 120, 2);
  EXPECT_LT(glm::distance(player.position(), place), 4);
  EXPECT_LT(player.dizzyView()->dizziness, 0.2F);

  // The keys follow the screen even if the picture leans.
  auto state = player.state();
  ward(state).vision.dizziness = 0.8F;
  run.setTrial(WalkSession(run.room(), {650, 300}, std::move(state)));
  for (i32 tick = 0; tick < 45; ++tick) {
    const auto before = player.position();
    run.step({.movement = {0, -1}});
    if (tick < 20) continue;
    const auto way = viewOffset(player, player.position()) - viewOffset(player, before);
    EXPECT_LT(way.y, -1);
  }
}

TEST_F(TraumaTest, WindowIsTheOnlyWayPastThePoliceman) {
  WalkRun run(rooms / "rmHospitalTopFloor.room");
  for (i32 tick = 0; tick < 110; ++tick) run.step({});
  walk(run, {{160, 400}});
  for (i32 tick = 0; tick < 10; ++tick) run.step({});
  const auto start = ward(run).staff.front().position;
  for (i32 tick = 0; tick < 100 && !run.player().talking(); ++tick) run.step({.movement = {1, 0}});
  ASSERT_TRUE(run.player().talking());
  EXPECT_TRUE(ward(run).staff[*ward(run).witness].police);
  EXPECT_FALSE(run.player().caught()) << "First he speaks";
  finishConversation(run);
  EXPECT_TRUE(run.player().caught());
  EXPECT_LT(run.roomFade(), 0.01F);
  for (i32 tick = 0; tick < 30; ++tick) run.step({.movement = {1, 0}});
  // Back to the bed, with a moment of mercy and without the date.
  EXPECT_FALSE(run.player().caught());
  EXPECT_LT(glm::distance(run.player().position(), run.room().spawn), 40);
  EXPECT_FALSE(run.player().dateFade());
  EXPECT_GT(run.player().state().mercy, 0);
  EXPECT_NE(ward(run).staff.front().position, start);

  dismissStaff(run, {54, 372});
  EXPECT_EQ(roomDraws(run.player(), "sprArrow_").size(), 2u) << "One at the window and one over the card";
  leaveByTheWindow(run);
  ASSERT_FALSE(HasFatalFailure());
  EXPECT_FALSE(overlaps(run.room(), run.player().position()));
  for (i32 tick = 0; tick < 5; ++tick) run.step({});
  // The game remembers the lower ward.
  walk(run, {{54, 560}, {170, 560}});
  run.retry();
  EXPECT_LT(glm::distance(run.player().position(), {51, 528}), 2);
  EXPECT_EQ(ward(run).window, HospitalState::WindowPhase::Open);
  EXPECT_EQ(roomDraws(run.player(), "sprArrow_").size(), 1u);
}

TEST_F(TraumaTest, CardOpensTheLockedDoor) {
  WalkRun run(rooms / "rmHospitalTopFloor.room");
  dismissStaff(run, {276, 170});
  const auto& room = run.room();
  const auto door = *hospital(run.player()).lockedDoor;
  EXPECT_TRUE(run.player().doors()[door].locked(room.doors[door]));
  run.step({.attackPressed = true});
  EXPECT_FALSE(ward(run).unlocking) << "He has no card";
  dismissStaff(run, {100, 182});
  run.step({.secondaryPressed = true});
  EXPECT_TRUE(ward(run).hasCard);
  EXPECT_TRUE(std::ranges::contains(run.sounds(), Sound::PickUp));
  run.step({});
  run.step({});
  run.retry();
  EXPECT_TRUE(ward(run).hasCard) << "The game remembers the card";
  walk(run, {{184, 180}, {240, 180}});
  for (i32 tick = 0; tick < 60; ++tick) run.step({.movement = {1, 0}});
  EXPECT_LT(run.player().position().x, 290);
  run.step({.attackPressed = true});
  ASSERT_TRUE(ward(run).unlocking);
  EXPECT_TRUE(std::ranges::contains(run.sounds(), Sound::Keycard));
  EXPECT_TRUE(bodySprite(run.player()).starts_with("sprPKeyLockOpen_"));
  for (i32 tick = 0; tick < 40; ++tick) run.step({});
  EXPECT_FALSE(run.player().doors()[door].locked(room.doors[door]));
  for (i32 tick = 0; tick < 60; ++tick) run.step({.movement = {1, 0}});
  EXPECT_GT(run.player().position().x, 310);
  run.retry();
  EXPECT_TRUE(run.player().doors()[door].locked(room.doors[door]));
}

TEST_F(TraumaTest, StaffSeesOnlyWhatIsInFrontOfIt) {
  for (const auto* file : {"rmHospitalTopFloor.room", "rmHospitalEntrance.room"}) {
    const auto room = loadWalkRoom(rooms / file);
    SCOPED_TRACE(file);
    const WalkSession visitor(room, room.spawn);
    const auto& staff = hospital(visitor).staff;
    for (usize index = 0; index < staff.size(); ++index) {
      const auto& post = staff[index];
      const auto found = [&](f32 angle, f32 distance, bool looksUp) {
        const auto place = post.position + distance * directionVector(angle);
        if (overlaps(room, place)) return false;
        auto state = WalkSession(room, place).state();
        ward(state).staff = {ward(state).staff[index]};
        auto& person = ward(state).staff.front();
        person.looksUp = looksUp;
        if (looksUp) person.frame = 3;
        WalkSession player(room, place, std::move(state));
        player.step({});
        return player.talking();
      };
      i32 front = 0;
      i32 back = 0;
      for (f32 turn = -60; turn <= 60; turn += 20) {
        front += found(post.direction + turn, 70, true);
        back += found(post.direction + 180 + turn, 70, true);
      }
      EXPECT_GT(front, 0) << post.position.x << ' ' << post.position.y;
      if (!post.police) EXPECT_EQ(back, 0);
      if (!post.police) continue;
      EXPECT_FALSE(found(post.direction, 70, false)) << "He reads";
      EXPECT_TRUE(found(post.direction, 50, false)) << "He hears";
    }
  }
}

// Whoever is sent back must be able to go on, wherever the doctors are at that moment.
TEST_F(TraumaTest, PatientIsNotCaughtAgainAtOnce) {
  WalkRun run(rooms / "rmHospitalEntrance.room");
  auto state = run.player().state();
  ward(state).staff.resize(1);
  run.setTrial(WalkSession(run.room(), {360, 160}, std::move(state)));
  // He comes along the corridor and finds the player here in the end.
  for (i32 tick = 0; tick < 1'500 && !run.player().talking(); ++tick) {
    run.step({});
    if (tick == 1) run.setTrial(run.player());
  }
  ASSERT_TRUE(run.player().talking());
  EXPECT_FALSE(ward(run).staff[*ward(run).witness].police);
  // The same moment once more, but now as the one that the game remembers.
  auto moment = run.player().state();
  auto& doctor = ward(moment).staff.front();
  doctor.alarmed = false;
  ward(moment).witness.reset();
  run.setTrial(WalkSession(run.room(), {360, 160}, std::move(moment)));
  const auto away = glm::sign(360 - doctor.position.x);
  for (i32 round = 0; round < 2; ++round) {
    for (i32 tick = 0; tick < 5 && !run.player().talking(); ++tick) run.step({});
    ASSERT_TRUE(run.player().talking());
    finishConversation(run);
    for (i32 tick = 0; tick < 20 && run.player().caught(); ++tick) run.step({});
    ASSERT_FALSE(run.player().caught());
    const auto before = run.player().position();
    for (i32 tick = 0; tick < 55; ++tick) {
      run.step({.movement = {away, 0}});
      EXPECT_FALSE(run.player().talking());
    }
    EXPECT_GT(std::abs(run.player().position().x - before.x), 60);
    run.retry();
    for (i32 tick = 0; tick < 60; ++tick) run.step({});
  }
}

TEST_F(TraumaTest, ElevatorAndGlassDoorsLetThePatientOut) {
  WalkRun run(rooms / "rmHospitalTopFloor.room");
  dismissStaff(run, {600, 300});
  const auto closed = run.player().state().elevators.front().frame;
  EXPECT_EQ(closed, 0);
  for (i32 tick = 0; tick < 400 && run.room().id == RoomId::HospitalFloor; ++tick) run.step({.movement = {1, 0}});
  ASSERT_EQ(run.room().id, RoomId::HospitalEntrance);
  EXPECT_LT(glm::distance(run.player().position(), {736, 304}), 3);
  for (i32 tick = 0; tick < 60; ++tick) run.step({.movement = {-1, 0}});
  EXPECT_GT(run.player().position().x, 700) << "The cabin is still closed";
  for (i32 tick = 0; tick < 60; ++tick) run.step({.movement = {-1, 0}});
  EXPECT_LT(run.player().position().x, 690);

  dismissStaff(run, {180, 304});
  EXPECT_EQ(ward(run).exitFrame, 0);
  for (i32 tick = 0; tick < 200 && run.player().position().x > 32; ++tick) run.step({.movement = {-1, 0}});
  ASSERT_LE(run.player().position().x, 32);
  EXPECT_EQ(ward(run).exitFrame, 9);
  // From here on he walks by himself.
  for (i32 tick = 0; tick < 400 && !run.walkHome(); ++tick) run.step({.movement = {1, 0}});
  ASSERT_TRUE(run.walkHome());
  EXPECT_FALSE(run.progress().record(Chapter::Trauma).cleared) << "Trials leave the profile alone";
  run.restartMission();
  EXPECT_FALSE(run.walkHome());
}

// The elevator must not carry a player away from somebody who has just found him.
TEST_F(TraumaTest, ElevatorDoesNotSaveAPatientWhoWasSeen) {
  WalkRun run(rooms / "rmHospitalTopFloor.room");
  for (i32 tick = 0; tick < 130; ++tick) run.step({});
  auto state = run.player().state();
  ward(state).staff = {{.position = {640, 304}, .direction = 0}};
  state.elevators.front() = {.frame = ElevatorState::openFrame, .wait = 0};
  run.room().updateGeometry(state);
  run.setTrial(WalkSession(run.room(), {722, 304}, std::move(state)));
  for (i32 tick = 0; tick < 120; ++tick) run.step({});
  ASSERT_EQ(run.room().id, RoomId::HospitalFloor);
  ASSERT_TRUE(run.player().talking());
  finishConversation(run);
  EXPECT_TRUE(run.player().caught());
  for (i32 tick = 0; tick < 20; ++tick) run.step({});
  EXPECT_EQ(run.room().id, RoomId::HospitalFloor);
  EXPECT_FALSE(ward(run).witness) << "He has been sent back";
  EXPECT_GT(run.player().state().mercy, 0);
}

TEST_F(TraumaTest, NewStartOfTheMissionBeginsAtTheBed) {
  WalkRun run(rooms / "rmHospitalCutscene.room");
  EXPECT_EQ(run.room().id, chapterInfo(Chapter::Trauma).mission);
  EXPECT_FALSE(run.player().dizzyView());
  std::vector<SpriteDraw> draws;
  run.player().appendPlayerDraws(draws);
  EXPECT_TRUE(draws.empty()) << "The patient lies in his bed";
  for (i32 tick = 0; tick < 4'000 && run.room().id == RoomId::HospitalTalk; ++tick) run.step({.secondaryHeld = true});
  ASSERT_EQ(run.room().id, RoomId::HospitalFloor);
  run.restartMission();
  EXPECT_EQ(run.room().id, RoomId::HospitalTalk);
  EXPECT_FALSE(run.trial());
}

TEST_F(TraumaTest, TitleHasItsOwnTips) {
  EXPECT_EQ(texts().trauma_tips.size(), 11u);
  WalkRun run(rooms / "rmHospitalCutscene.room");
  run.startChapter(Chapter::Trauma);
  for (i32 tick = 0; tick < 100; ++tick) run.step({});
  const auto scene = run.scene(1, 480);
  EXPECT_GT(scene.draws.size(), 50u);
}

// A player who has finished Deadline goes on here, and afterwards the list shows no mask and no grade for the hospital.
TEST_F(TraumaTest, DeadlineOpensTheChapter) {
  GameProgress progress;
  const auto trauma = static_cast<usize>(Chapter::Trauma);
  EXPECT_FALSE(progress.unlocked(trauma));
  progress.record(Chapter::Deadline).cleared = true;
  EXPECT_TRUE(progress.unlocked(trauma));
  const auto art = loadFrontEndArt(rooms);
  ChapterScreen screen(progress);
  const auto crosses = [&] {
    std::vector<SpriteDraw> draws;
    screen.append(draws, art.chapters, {480, 270}, 1);
    return std::ranges::count(draws, "sprNoMask_0", [](const SpriteDraw& draw) { return draw.texture.string(); });
  };
  screen.step({.confirm = true});
  for (i32 tick = 0; tick < 20; ++tick) screen.step({});
  EXPECT_EQ(crosses(), 0);
  screen.step({.back = true});
  for (i32 tick = 0; tick < 100 && screen.chapter() != trauma; ++tick) screen.step({.direction = {tick % 2 ? 0.0F : 1.0F, 0}});
  ASSERT_EQ(screen.chapter(), trauma);
  EXPECT_FALSE(screen.locked());
  screen.step({.confirm = true});
  for (i32 tick = 0; tick < 20; ++tick) screen.step({});
  EXPECT_EQ(crosses(), 1);
}

}
}
