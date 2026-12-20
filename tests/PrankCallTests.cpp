#include "MissionBot.hpp"

#include "scene/Angles.hpp"
#include "scene/PhoneRaid.hpp"

namespace oh::test {
namespace {

// The eighteenth chapter: the biker visits the telephone company.
class PrankCallTest : public MetroTest {
protected:
  using Phase = PhoneRaidPhase;

  static const PhoneRaidState& raid(const WalkRun& run) { return findScene<PhoneRaidScene>(run.player().state().scenes)->raid; }
  static bool hears(const WalkRun& run, Sound sound) { return std::ranges::contains(run.sounds(), sound); }
  std::filesystem::path entrance() const { return rooms / "rmPhoneHomEntranceBiker.room"; }
  std::filesystem::path office() const { return rooms / "rmPhoneHomUpstairsBiker.room"; }

  // Puts the player somewhere and changes the room before that.
  template <std::invocable<WalkRoomState&> Change>
  static void place(WalkRun& run, glm::vec2 position, f32 facing, Change change) {
    auto state = run.player().state();
    change(state);
    run.setTrial(WalkSession(run.room(), position, std::move(state), run.room().spawnInventory, facing));
  }

  // Nobody but one person from the company.
  static OfficeWorker& leave(WalkRoomState& state, OfficeRole role, glm::vec2 position) {
    auto& people = findScene<PhoneRaidScene>(state.scenes)->raid.people;
    const auto found = std::ranges::find(people, role, &OfficeWorker::role);
    if (found == people.end()) throw RuntimeError("Nobody with this role is in the room");
    const auto person = *found;
    people.assign(1, person);
    people.front().position = people.front().previous = position;
    people.front().speed = 0;
    people.front().wait = 10'000;
    return people.front();
  }

  static void follow(WalkRun& run, std::initializer_list<glm::vec2> places) {
    for (const auto place : places) {
      for (i32 tick = 0; tick < 400 && glm::distance(run.player().position(), place) > 4; ++tick) run.step({.movement = (place - run.player().position()) * 0.25F});
      EXPECT_LE(glm::distance(run.player().position(), place), 4) << place.x << " " << place.y;
    }
  }

  static void ride(WalkRun& run, MissionBot& bot, RoomId next) {
    bot.go(run.room().elevators.front().floor.position);
    for (i32 tick = 0; tick < 300 && run.room().id != next; ++tick) run.step({});
    ASSERT_EQ(run.room().id, next);
  }

  // The executive is dead, and the biker stands behind the desk.
  static void standAtDesk(WalkRun& run) {
    place(run, {336, 408}, 270, [](WalkRoomState& state) {
      leave(state, OfficeRole::Executive, {400, 200}).body.emplace();
      findScene<PhoneRaidScene>(state.scenes)->raid.phase = Phase::Desk;
      findScene<PhoneRaidScene>(state.scenes)->raid.handsFree = true;
    });
  }

  static void clickThrough(WalkRun& run, Phase end, i32 steps = 2'000) {
    for (i32 tick = 0; tick < steps && raid(run).phase != end; ++tick) run.step({.attackPressed = run.player().talking() && tick % 12 == 0});
    ASSERT_EQ(raid(run).phase, end);
  }

  // Sits down at the computer and goes on until the intruder runs to the golf bag.
  static void meetIntruder(WalkRun& run) {
    standAtDesk(run);
    run.step({.attackPressed = true});
    ASSERT_EQ(raid(run).phase, Phase::Computer);
    clickThrough(run, Phase::Arming);
  }

  // Waits until he is near and strikes him down.
  static void strikeIntruder(WalkRun& run) {
    for (i32 tick = 0; tick < 1'000 && raid(run).phase != Phase::Beaten && !run.player().dead(); ++tick) {
      const auto way = raid(run).intruder->position - run.player().position();
      run.step({.look = way, .attackPressed = glm::length(way) < 30});
    }
    ASSERT_EQ(raid(run).phase, Phase::Beaten);
  }

  static void finishIntruder(WalkRun& run) {
    for (i32 tick = 0; tick < 2'000 && !run.player().missionDone(); ++tick) {
      run.step({.movement = raid(run).intruder->position - run.player().position(), .attackPressed = run.player().talking() && tick % 12 == 0});
    }
    ASSERT_TRUE(run.player().missionDone());
  }
};

TEST_F(PrankCallTest, PlaysFromTheFlatToTheNextChapter) {
  WalkRun run(rooms / "rmMCSequence3.room");
  run.startWithMaskMenu();
  EXPECT_FALSE(run.player().choosingMask());
  EXPECT_TRUE(run.player().dateFade());
  EXPECT_EQ(run.music(), Music::ItsSafeNow);
  for (i32 tick = 0; tick < 300; ++tick) run.step({});
  MissionBot bot(run);
  follow(run, {{148, 124}, {240, 124}, {352, 124}, {372, 149}});
  run.step({.look = glm::vec2(0, 60)});
  run.step({.look = glm::vec2(0, 60), .attackPressed = true});
  ASSERT_TRUE(run.player().talking());
  EXPECT_TRUE(hears(run, Sound::Phone));
  for (i32 tick = 0; tick < 400 && run.player().talking(); ++tick) run.step({.attackPressed = tick % 12 == 0});
  follow(run, {{352, 124}, {272, 124}, {272, 362}, {452, 362}, {452, 316}, run.room().stairs.front().arrival});
  bot.leave(run.room().stairs.front().direction, RoomId::SecondBikerHomeHall);
  follow(run, {{272, 316}, {272, 440}});
  for (i32 tick = 0; tick < 60; ++tick) run.step({.movement = {0, tick < 20 ? 1 : 0}});
  EXPECT_FALSE(run.chapterTitle()) << "He puts on his helmet first";
  for (i32 tick = 0; tick < 400 && !run.chapterTitle(); ++tick) run.step({.movement = {0, 1}});
  ASSERT_TRUE(run.chapterTitle());
  EXPECT_EQ(run.chapterTitle()->chapter(), Chapter::PrankCall);
  EXPECT_EQ(run.music(), Music::Knock);
  for (i32 tick = 0; tick < 1'000 && run.chapterTitle(); ++tick) run.step({});

  ASSERT_EQ(run.room().id, RoomId::PhoneRaidEntrance);
  EXPECT_FALSE(run.player().hud().title().empty());
  for (i32 tick = 0; tick < 30; ++tick) run.step({});
  EXPECT_TRUE(run.player().hud().bannerText().empty()) << "Nobody here is an enemy";
  ride(run, bot, RoomId::PhoneRaidOffice);
  EXPECT_EQ(run.music(), Music::Knock);
  EXPECT_EQ(run.player().inventory().knives, 3);

  for (i32 tick = 0; tick < 4'000 && raid(run).phase == Phase::Executive; ++tick) {
    const auto& executive = raid(run).people.back();
    ASSERT_EQ(executive.role, OfficeRole::Executive);
    run.step({.movement = bot.toward(executive.position)});
  }
  ASSERT_EQ(raid(run).phase, Phase::Plea);
  EXPECT_FALSE(run.player().attacking());
  finishConversation(run);
  for (i32 tick = 0; tick < 2'000 && raid(run).phase != Phase::Desk; ++tick) {
    const auto place = raid(run).people.back().position;
    run.step({.movement = bot.toward(place), .look = place - run.player().position(), .attackHeld = glm::distance(place, run.player().position()) < 28});
  }
  ASSERT_EQ(raid(run).phase, Phase::Desk);
  EXPECT_TRUE(run.player().hud().bannerText().empty());

  bot.go({336, 396});
  follow(run, {{336, 408}});
  run.step({.attackPressed = true});
  ASSERT_EQ(raid(run).phase, Phase::Computer);
  clickThrough(run, Phase::Arrival);
  EXPECT_EQ(run.music(), Music::Release);
  clickThrough(run, Phase::Arming);
  run.setInvulnerable(false);
  strikeIntruder(run);
  finishIntruder(run);
  EXPECT_FALSE(run.player().hud().bannerText().empty());
  EXPECT_EQ(run.music(), Music::Static);

  ride(run, bot, RoomId::PhoneRaidEntrance);
  EXPECT_TRUE(run.player().missionDone());
  for (i32 tick = 0; tick < 100; ++tick) run.step({});
  EXPECT_EQ(run.player().ride(), nullptr) << "The elevator lets him out";
  bot.go({288, 476});
  for (i32 tick = 0; tick < 900 && run.room().id == RoomId::PhoneRaidEntrance && !run.finished(); ++tick) {
    run.step({.movement = {0, 1}});
    ASSERT_FALSE(run.results()) << "Nobody counts points here";
  }
  EXPECT_FALSE(run.finished());
  EXPECT_EQ(run.room().id, RoomId::ThirdBikerHome);
  EXPECT_TRUE(run.progress().record(Chapter::PrankCall).cleared);
}

TEST_F(PrankCallTest, PeopleBackAwayAndNeverStrike) {
  for (const auto role : {OfficeRole::Employee, OfficeRole::Worker}) {
    WalkRun run(entrance());
    place(run, {240, 300}, 0, [&](WalkRoomState& state) { leave(state, role, {200, 300}); });
    run.setInvulnerable(false);
    for (i32 tick = 0; tick < 60; ++tick) run.step({});
    const auto& person = raid(run).people.front();
    EXPECT_TRUE(person.alert);
    EXPECT_GE(glm::distance(person.position, run.player().position()), 63);
    EXPECT_NEAR(std::remainder(person.direction, 360.0F), 0, 1) << "He keeps an eye on the biker";
    EXPECT_FALSE(run.player().dead());
  }
}

// A wall around somebody who leans on it must not take his sight.
TEST_F(PrankCallTest, EverybodyNoticesTheBiker) {
  for (const auto& path : {entrance(), office()}) {
    WalkRun run(path);
    const auto people = raid(run).people;
    for (const auto& person : people) {
      SCOPED_TRACE(testing::Message() << person.position.x << " " << person.position.y);
      bool noticed = false;
      for (const f32 direction : {0.0F, 90.0F, 180.0F, 270.0F}) {
        const auto beside = person.position + 24.0F * directionVector(direction);
        if (overlaps(run.room(), beside)) continue;
        place(run, beside, 0, [&](WalkRoomState& state) {
          findScene<PhoneRaidScene>(state.scenes)->raid.people.assign(1, person);
          findScene<PhoneRaidScene>(state.scenes)->raid.phase = Phase::Open;
        });
        for (i32 tick = 0; tick < 10; ++tick) run.step({});
        noticed |= raid(run).people.front().alert;
      }
      EXPECT_TRUE(noticed);
    }
  }
}

TEST_F(PrankCallTest, CleaverAndKnivesKillEverybody) {
  for (const auto role : {OfficeRole::Employee, OfficeRole::Worker, OfficeRole::Executive}) {
    for (const bool knife : {false, true}) {
      SCOPED_TRACE(testing::Message() << static_cast<i32>(role) << knife);
      WalkRun run(office());
      place(run, {240, 200}, 0, [&](WalkRoomState& state) {
        leave(state, role, {knife ? 320.0F : 264.0F, 200});
        findScene<PhoneRaidScene>(state.scenes)->raid.phase = Phase::Doomed;
      });
      WalkInput input{.look = glm::vec2(40, 0), .attackPressed = !knife, .secondaryPressed = knife};
      bool cut = false;
      for (i32 tick = 0; tick < 20; ++tick) {
        run.step(input);
        cut |= hears(run, Sound::Cut);
        input = {.look = glm::vec2(40, 0)};
      }
      const auto& person = raid(run).people.front();
      ASSERT_TRUE(person.body);
      EXPECT_TRUE(cut);
      EXPECT_EQ(person.body->stabbed, knife && role == OfficeRole::Employee);
      EXPECT_TRUE(run.player().state().knives.empty()) << "It stays in the body";
      EXPECT_EQ(raid(run).phase, role == OfficeRole::Executive ? Phase::Desk : Phase::Doomed);
      EXPECT_EQ(run.player().score().points(), 0);
    }
  }
}

// The piece has to fit the body from which it comes.
TEST_F(PrankCallTest, PieceIsMirroredWithItsBody) {
  std::array<bool, 2> seen{};
  for (u32 seed = 0; seed < 24; ++seed) {
    WalkRun run(office());
    place(run, {240, 200}, 0, [&](WalkRoomState& state) {
      leave(state, OfficeRole::Employee, {264, 200});
      state.random.seed(seed);
    });
    run.step({.look = glm::vec2(40, 0), .attackPressed = true});
    const auto& state = run.player().state();
    const auto& body = findScene<PhoneRaidScene>(state.scenes)->raid.people.front().body;
    ASSERT_TRUE(body);
    const auto piece = std::ranges::find(state.effects.stains, EffectSprite::EmployeePiece, &Effect::sprite);
    ASSERT_EQ(piece != state.effects.stains.end(), body->frame < 3);
    if (body->frame == 3) continue;
    EXPECT_EQ(piece->mirrored, body->scaleY < 0);
    seen[piece->mirrored ? 1 : 0] = true;
  }
  EXPECT_TRUE(seen[0] && seen[1]);
}

TEST_F(PrankCallTest, NobodyWalksThroughADoor) {
  for (const auto role : {OfficeRole::Employee, OfficeRole::Worker, OfficeRole::Executive}) {
    WalkRun run(office());
    place(run, {320, 130}, 90, [&](WalkRoomState& state) {
      leave(state, role, {304, 90}).alert = true;
      findScene<PhoneRaidScene>(state.scenes)->raid.phase = Phase::Doomed;
    });
    for (i32 tick = 0; tick < 120; ++tick) run.step({});
    EXPECT_GT(raid(run).people.front().position.y, 72);
  }
}

TEST_F(PrankCallTest, ElevatorWaitsForTheEnd) {
  WalkRun run(office());
  const auto cabin = run.room().elevators.front().floor.position;
  for (const auto phase : {Phase::Executive, Phase::Doomed, Phase::Desk, Phase::Open}) {
    place(run, cabin, 0, [&](WalkRoomState& state) { findScene<PhoneRaidScene>(state.scenes)->raid.phase = phase; });
    for (i32 tick = 0; tick < 120 && !run.player().ride(); ++tick) run.step({});
    EXPECT_EQ(run.player().ride() != nullptr, phase == Phase::Open);
    EXPECT_TRUE(run.player().state().elevators.front().open() || phase == Phase::Open) << "He can always get out";
  }
}

// BuildingTests leaves this building out, because nobody in it is an enemy.
TEST_F(PrankCallTest, EntranceRemembersItsDead) {
  WalkRun run(entrance());
  place(run, run.room().elevators.front().floor.position, 0, [](WalkRoomState& state) { findScene<PhoneRaidScene>(state.scenes)->raid.people.front().body.emplace(); });
  const auto count = raid(run).people.size();
  for (i32 tick = 0; tick < 300 && run.room().id != RoomId::PhoneRaidOffice; ++tick) run.step({});
  ASSERT_EQ(run.room().id, RoomId::PhoneRaidOffice);
  place(run, run.room().elevators.front().floor.position, 0, [](WalkRoomState& state) {
    findScene<PhoneRaidScene>(state.scenes)->raid.phase = Phase::Open;
    state.missionDone = true;
  });
  for (i32 tick = 0; tick < 300 && run.room().id != RoomId::PhoneRaidEntrance; ++tick) run.step({});
  ASSERT_EQ(run.room().id, RoomId::PhoneRaidEntrance);
  ASSERT_EQ(raid(run).people.size(), count);
  EXPECT_TRUE(raid(run).people.front().body);
  EXPECT_EQ(std::ranges::count_if(raid(run).people, [](const OfficeWorker& person) { return person.body.has_value(); }), 1);
}

TEST_F(PrankCallTest, ComputerWaitsForTheExecutiveAndTheRightPlace) {
  WalkRun run(office());
  place(run, {336, 408}, 270, [](WalkRoomState& state) {
    leave(state, OfficeRole::Executive, {160, 100});
    findScene<PhoneRaidScene>(state.scenes)->raid.phase = Phase::Doomed;
  });
  run.step({.attackPressed = true});
  EXPECT_EQ(raid(run).phase, Phase::Doomed);
  standAtDesk(run);
  place(run, {310, 408}, 270, [](WalkRoomState&) {});
  run.step({.attackPressed = true});
  EXPECT_EQ(raid(run).phase, Phase::Desk);
  EXPECT_TRUE(run.player().attacking()) << "He takes the cleaver out again";
  standAtDesk(run);
  run.step({.secondaryPressed = true});
  EXPECT_EQ(raid(run).phase, Phase::Computer);
  EXPECT_TRUE(run.player().state().knives.empty());
}

TEST_F(PrankCallTest, DeathLeadsBackToTheDoor) {
  WalkRun run(office());
  meetIntruder(run);
  run.setInvulnerable(false);
  EXPECT_TRUE(run.player().doors().front().barred);
  bool strikes = false;
  for (i32 tick = 0; tick < 600 && !run.player().dead(); ++tick) {
    run.step({});
    strikes |= hears(run, Sound::Swing);
  }
  ASSERT_TRUE(run.player().dead());
  EXPECT_TRUE(strikes);
  EXPECT_TRUE(raid(run).bagOpen);
  EXPECT_EQ(raid(run).phase, Phase::Revenge);
  for (i32 tick = 0; tick < 60; ++tick) run.step({});
  run.retry();
  EXPECT_FALSE(run.player().dead());
  EXPECT_EQ(raid(run).phase, Phase::Arrival);
  EXPECT_FALSE(raid(run).bagOpen);
  EXPECT_FALSE(run.player().doors().front().barred);
  EXPECT_EQ(run.music(), Music::Release);
  clickThrough(run, Phase::Arming);
  run.setInvulnerable(false);
  strikeIntruder(run);
  finishIntruder(run);
  EXPECT_FALSE(run.player().doors().front().barred);
}

TEST_F(PrankCallTest, BikerSaysEverythingOnlyOnce) {
  WalkRun run(office());
  Settings settings;
  settings.skipBossTalk = true;
  run.setSettings(settings);
  meetIntruder(run);
  run.setInvulnerable(false);
  for (i32 tick = 0; tick < 600 && !run.player().dead(); ++tick) run.step({});
  run.retry();
  for (i32 tick = 0; tick < 600 && raid(run).phase != Phase::Arming; ++tick) {
    run.step({});
    ASSERT_FALSE(run.player().talking());
  }
  EXPECT_EQ(raid(run).phase, Phase::Arming);
}

TEST_F(PrankCallTest, IntruderGoesAroundTheDesk) {
  WalkRun run(office());
  for (const auto& [from, to] : {std::pair(glm::vec2(325, 400), glm::vec2(325, 408)), {{280, 430}, {362, 430}}, {{362, 435}, {290, 435}}}) {
    meetIntruder(run);
    place(run, to, 0, [&](WalkRoomState& state) {
      findScene<PhoneRaidScene>(state.scenes)->raid.phase = Phase::Fight;
      findScene<PhoneRaidScene>(state.scenes)->raid.intruder->position = from;
      findScene<PhoneRaidScene>(state.scenes)->raid.intruder->velocity = {0, 0};
    });
    run.setInvulnerable(false);
    for (i32 tick = 0; tick < 200 && !run.player().dead(); ++tick) {
      run.step({});
      const auto place = raid(run).intruder->position;
      ASSERT_FALSE(overlaps(run.room(), place)) << place.x << " " << place.y;
    }
    EXPECT_TRUE(run.player().dead());
  }
}

TEST_F(PrankCallTest, KnifeStopsTheIntruder) {
  WalkRun run(office());
  meetIntruder(run);
  for (i32 tick = 0; tick < 600 && raid(run).phase != Phase::Beaten; ++tick) {
    const auto way = raid(run).intruder->position - run.player().position();
    run.step({.look = way, .secondaryPressed = raid(run).phase == Phase::Fight});
  }
  EXPECT_EQ(raid(run).phase, Phase::Beaten);
  const auto left = run.player().inventory().knives;
  EXPECT_LT(left, 3);
  finishIntruder(run);
  EXPECT_EQ(run.player().inventory().knives, left) << "The scene gives him back what he had";
  EXPECT_FALSE(raid(run).handsFree);
}

// He slides against a wall or into a corner, and the biker still gets to him and away again.
TEST_F(PrankCallTest, FightEndsInEveryCorner) {
  for (const auto corner : {glm::vec2(146, 82), {494, 82}, {494, 430}, {146, 430}, {325, 430}}) {
    SCOPED_TRACE(testing::Message() << corner.x << " " << corner.y);
    WalkRun run(office());
    const auto inward = corner.x == 325 ? glm::vec2(-50, 0) : glm::vec2(corner.x < 320 ? 20 : -20, corner.y < 256 ? 14 : -14);
    const auto stand = corner.x == 325 ? glm::vec2(270, 430) : corner + inward;
    meetIntruder(run);
    place(run, stand, 0, [&](WalkRoomState& state) {
      findScene<PhoneRaidScene>(state.scenes)->raid.phase = Phase::Fight;
      findScene<PhoneRaidScene>(state.scenes)->raid.intruder->position = corner.x == 325 ? glm::vec2(290, 430) : corner;
    });
    run.setInvulnerable(true);
    strikeIntruder(run);
    finishIntruder(run);
    EXPECT_FALSE(overlaps(run.room(), run.player().position()));
    const auto before = run.player().position();
    for (i32 tick = 0; tick < 30; ++tick) run.step({.movement = glm::vec2(320, 250) - run.player().position()});
    EXPECT_GT(glm::distance(before, run.player().position()), 20);
  }
}

TEST_F(PrankCallTest, SignShowsTheKnivesButNoPoints) {
  WalkRun run(office());
  std::vector<SpriteDraw> plain;
  std::vector<SpriteDraw> empty;
  place(run, {240, 200}, 0, [](WalkRoomState& state) { leave(state, OfficeRole::Executive, {480, 400}); });
  run.step({});
  run.player().appendHudDraws(plain, {480, 270}, std::nullopt);
  auto state = run.player().state();
  run.setTrial(WalkSession(run.room(), {240, 200}, std::move(state), {}, 0));
  run.step({});
  run.player().appendHudDraws(empty, {480, 270}, std::nullopt);
  EXPECT_GT(plain.size(), empty.size()) << "Only somebody with knives sees how many";
}

}
}
