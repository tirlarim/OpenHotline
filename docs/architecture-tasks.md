# Architecture tasks

The list of work from the [architecture review](architecture-review.md). The review explains what is wrong and why. This file says what to do and keeps the progress: take a task from here, and mark here what is done.

## Progress

Tick a task when all of its items are ticked. Write its commits after the title.

### Stage 1. Fixes and preparation

- [x] 1. [Desync of the renderer](#1-desync-of-the-renderer) — `acb818d`, `21fce3f`
- [x] 2. [One field for the full-screen scenes](#2-one-field-for-the-full-screen-scenes) — `8b4e41b`, `379f367`
- [x] 3. [Hold flags of scenes and stages of the step](#3-hold-flags-of-scenes-and-stages-of-the-step) — `7194f84`, `a58d432`, `a516486`
- [x] 4. [Mission rules and masks](#4-mission-rules-and-masks) — `148310f`, `0faf239`
- [x] 5. [The main loop](#5-the-main-loop) — `8730e76`, `100667a`, `9c77fc1`
- [x] 6. [Drawing of the player](#6-drawing-of-the-player) — `ac5d4f2`, `563a4ba`
- [x] 7. [The file of the enemies](#7-the-file-of-the-enemies) — `0096ecd`, `766cf2e`

### Stage 2. The main rebuild

- [x] 8. [The player as a separate entity](#8-the-player-as-a-separate-entity) — `8f2daba`, `2cacb69`, `7a15057`, `45bcb7f`, `5e404b8`
- [x] 9. [The scene interface and two pilot scenes](#9-the-scene-interface-and-two-pilot-scenes) — `23d90fb`, `8e34869`, `4b995aa`, `2376d22`, `4a67c07`, `8896595`, `6142697`
- [x] 10. [The other scenes](#10-the-other-scenes) — `214456e`, `aaf1e60`, `2f6cfa5`, `fe38b0a`, `f5d6630`, `0f3356c`, `6a55354`, `4741e4d`, `abcb6e2`, `1992b67`, `4c681da`, `5a41f04`, `2b2ef8e`, `d2ce156`, `12df7e0`, `d9c21de`, `f74b034`, `779f466`, `b5aaf84`, `1ea0989`, `d83a9cc`, `df1d8ea`
- [x] 11. [Render layers without a list of scenes](#11-render-layers-without-a-list-of-scenes) — `2f43a37`
- [x] 12. [A loader split by scene](#12-a-loader-split-by-scene) — `3ff91ac`, `6459edc`
- [x] 13. [One file for each renderer](#13-one-file-for-each-renderer) — `65ef51c`
- [x] 14. [Names](#14-names) — `6dec03d`, `c8c1a75`, `828d4ea`, `8ac6a16`, `ab26747`, `8e7da24`, `a94c33f`, `abf8f4b`, `a5fc832`, `c534dec`, `11f69c1`, `ef52c7e`, `e1c11e3`
- [x] 15. [Description of the architecture](#15-description-of-the-architecture) — `646eb07`, `2862241`

## How to work with this file

1. Take the first task without a tick in the list above. The tasks go in order, one at a time. Do not start the next one until you are asked to.
2. Read the whole task and the section of the review that it links to. Then read the code: the review describes commit `a021987`, and the lines have moved since. If the task and the code disagree, trust the code and write the difference in "Result".
3. Do the steps in order. Tick a step in the same commit that does it.
4. Every commit passes the build and the tests:

   ```sh
   ./scripts/build.sh release-arm64-apple
   ctest --test-dir cmake-build-release-arm64-apple --output-on-failure
   ```

   A task that must not change the game also passes the comparison with the last commit before it. It plays all tests in both versions and names the first step that differs:

   ```sh
   ./scripts/compare_simulation.py <commit>
   ```

5. Tick an item of "Done when" only after you have checked it, not from memory. An item that you could not check stays empty, and "Result" says why. A task with an empty item is not closed.
6. Close the task: fill in "Result", tick its line in "Progress" and add the commits to that line.
7. Stop and report what is done and what is not checked.

Stop earlier in these cases:

- The task cannot be done without a change in the behavior of the game.
- The task says "needs a decision of the maintainer", and there is no decision yet.
- The code is not built the way the task assumes, and the steps no longer make sense.

Then write the reason in "Result" of the task and ask the maintainer. Do not work around it.

Write what you notice outside your task in ["Found along the way"](#found-along-the-way). Do not fix it in passing.

## Rules for every task

- The behavior of the game does not change: the order of the simulation steps, the sequence of random numbers, the checkpoints, the picture. This is a rebuild of the code, not a change of the rules.
- Do not weaken the tests. Change a test only if it checked an internal detail that the task removes. Write every such change in "Result".
- The order of the `step*` calls in `stepWorld` repeats the order of the events of the original. No task changes it.
- Do not introduce ECS or a class hierarchy of enemies. The reasons are in the section ["What not to do"](architecture-review.md#what-not-to-do) of the review.
- Moving code and changing code are separate commits. A commit that moves a function to another file does not change its body.
- The guideline for the length of a function is 60 lines. A longer function is acceptable if a split makes it harder to read. Then write the reason in "Result".

## Stage 1

### 1. Desync of the renderer

Low risk. Review: ["Bugs"](architecture-review.md#bugs).

Steps:

- [x] One function in `runWalkApp` picks the mode of the renderer from the state of `run`. It is called after every action that may change the room or the scene.
- [x] `profileRooms` uses the result of `run.step()`.

Done when:

- [x] `runWalkApp` calls `showWalkRoom` and `showScenes` in one place.
- [x] `--profile --room homecoming` and `--profile --room apartment-14` pass without an error.
- [x] A restart from the pause menu during the title of a chapter, the title of a part and the rewind does not crash the game.

Result: commits `acb818d` and `21fce3f`. The lambda `showCurrent` in `src/macos/MacApp.mm` picks the mode. The profiler ends the measurement of a room when the player leaves it, and shows the number of measured frames.

### 2. One field for the full-screen scenes

Low risk. Review: ["Full-screen scenes of `WalkRun`"](architecture-review.md#full-screen-scenes-of-walkrun).

`src/scene/WalkRun.hpp` has eight `std::optional` fields: `results_`, `partTitle_`, `chapterTitle_`, `drive_`, `walkHome_`, `credits_`, `rewind_`, `lastRide_`. At most one is active, but only manual code keeps it so. The field `screen_` in `src/scene/FrontEnd.hpp` is the model of the solution.

Steps:

- [x] Check in the code that two scenes are never active at the same time. If they can be, stop and write which ones.
- [x] Replace the eight fields with one `std::variant` that has `std::monostate`. The field `fallen_` is not a scene and stays.
- [x] Rewrite `scene`, `sounds`, `music`, `musicVolume`, `showsScene`, `closeScenes`, `advance` and `restartMission` on top of this field.
- [x] Keep the accessors `results()`, `credits()`, `lastRide()` and the others, or replace them with equal ones: `MacApp.mm`, the renderer and the tests use them.
- [x] Put the repeated pair `retry_ = player_; retrySteps_ = elapsedSteps_;` into one function that saves the checkpoint.

Do not change:

- The order of the actions in `advance` and the moments when `step` returns `true`.
- The different signatures: `step` of `EndCredits` and `LastRide` takes a press, and `ResultsScreen::scene` takes more arguments. Do not force the scenes into one interface for the sake of `std::visit`.

Done when:

- [x] One field in `WalkRun.hpp` holds the current full-screen scene.
- [x] `WalkRun.cpp` has no chains like `if (results_) … else if (partTitle_) …` over all scenes.
- [x] The pair `retry_ = player_` and `retrySteps_ = elapsedSteps_` is written in one place.
- [x] The tests pass without changes.

Result: commits `8b4e41b` and `379f367`. The field is `screen_`, as in `FrontEnd`.

- Two scenes are never active together in the game. A scene opens only from the room, or after `closeScenes`. `showResults` closes nothing, and the trials of the inspector call it, but the inspector is drawn only over the room. A trial that starts from code during a scene now replaces this scene.
- The accessors return `std::optional<const T&>`, so their callers stay the same. Clang 21 wrongly reports the references from them as dangling, so `CMakeLists.txt` turns `-Wdangling-gsl` off for the tests.
- The parts for the room are functions of their own now: `stepRoom`, `roomMusic` and `roomMusicVolume`. `stepRoom` is the old rest of `advance` and is still longer than 60 lines: its checks share one order and the values from before the step of the player.
- `saveCheckpoint` also replaces the same pair in `travel` and `setTrial`. The constructor and the choice of a mask save only the player, as before.

### 3. Hold flags of scenes and stages of the step

Medium risk. Review: ["Chains of conditions about scenes"](architecture-review.md#chains-of-conditions-about-scenes).

`WalkSession::stepWorld` in `src/scene/WalkSession.cpp` has three long expressions, `exposed`, `locked` and `onlyLooks`, and several more checks below them that name the scenes one by one. The same family of conditions is in `WalkSession::aimAt` (`src/scene/SessionView.cpp`) and in the argument `.story` inside `stepHud`.

Steps:

- [x] Before any change, make a table "condition → scene → meaning" for all chains in `stepWorld`, `aimAt` and `stepHud`. Write it in "Result". Derive the set of flags from it.
- [x] Add a structure of flags. The expected set: the player is locked; the player can only look around; bullets cannot hurt the player; the scene turns the player itself; combat is off; the camera stands still. Do not merge conditions with different meanings, even if they are equal now.
- [x] Every scene reports its flags from one function beside its own code. `vanHoldsPlayer`, `stationHoldsPlayer`, `wardrobeHoldsPlayer`, `hallHoldsPlayer`, `riderHeld`, `ritualHoldsPlayer`, `heldByOwner`, `safeInMansion` and the like move there.
- [x] `stepWorld` combines the flags of the scenes and no longer names a scene in a condition.
- [x] `aimAt` and `stepHud` use the same flags.
- [x] Split `stepWorld` into named stages: private methods that are called in order.

Traps:

- The conditions are computed at different moments of the step: `exposed` before the steps of the scenes; `locked` and `onlyLooks` after `stepStory`, `stepBar`, `stepHideout`, `stepPhoneRaid`, `stepJanitors` and `stepRitual`; the turn of the player after the movement. Collect the flags at the same moments. One collection at the start of the step changes the behavior.
- The code remembers that a dialog is open before the step of the dialog, so that the click that closes it does not become an attack. Keep such places.

Done when:

- [x] `stepWorld`, `aimAt` and `stepHud` have no conditions with the names of separate scenes.
- [x] Every stage of `stepWorld` fits the guideline for the length.
- [x] The table is written in "Result".
- [x] The tests pass without changes.

Result: commits `7194f84` (the table), `a58d432` (the flags) and `a516486` (the stages).

- `SceneHold` in `src/scene/SceneHold.hpp` has the flags. Every scene sets its own in one function, such as `vanHolds`, and `WalkSession::sceneHold` asks all of them.
- The flags are not kept during a step. Every stage asks again where the old condition was, so the moments are the same. One value needed more: `depositLocked` was read before the lid of the dumpster moved. `AlleyEncounter::deposits` remembers it now.
- `turned` and `keepsFacing` stay apart, because `stepWorld` and `aimAt` disagree about the police station. See "Found along the way".
- `showsCrosshair` and `seesDarkness` had chains of the same family and use the flags too.
- The conditions about the van, the police station, the dumpster and the club owner that choose the banner at the end of a stage are rules of the mission, not flags. They are in `stepOutcome` now, so task 4 can move that function as it is.
- The longest stage is `stepCamera` with 38 lines. `stepWorld` has 40.
- `WalkSession.hpp` has 712 lines now, 57 more than before: the declarations of the flags and the stages. Task 8 counts from 655.
- Checked with a temporary trace: a hash of the state, the view, the interface, the aim and the random numbers after every step of all tests, with the input of the tests and with a moving mouse, locked aim and an invulnerable player on top. About 3.1 million steps in 109 rooms are the same before and after. Every flag of every scene was set in them.

The table of all conditions, made before the change. "Step" is the chain in `stepWorld`: `exposed` (before the scenes), `locked` and `onlyLooks` (after them), then the walk, the turn, the combat and the view. "Aim" is `aimAt`. "Hud" is `stepHud` with `seesDarkness`, which it calls. The flags are the fields of `SceneHold`.

| Condition | Scene | Meaning where it was | Flags |
|---|---|---|---|
| `state_.train->controlsLocked()` | Subway train arrives | Step: locked without looking, the view goes to the train. Aim: no turn | `locked`, `keepsFacing`, `subject` |
| `depositingBriefcase()` before the lid moves, or now | Briefcase at the dumpster | Step: locked, and no other scene lets him look; the enemies wait; the view stays close | `locked`, `blind`, `enemiesWait`, `viewFixed` |
| `depositingBriefcase()` now | The same | Aim: no turn | `keepsFacing` |
| `vomitFrame_` | Sickness after the alley | Step: locked without looking, nothing moves the camera. Aim: no turn | `locked`, `keepsFacing`, `cameraStops` |
| `menu_` | Choice of a mask | Step: locked, looks around, the view stays close | `locked`, `looks`, `viewFixed` |
| `*dateSteps_ < dateHold` | Date on black | Step: locked without looking | `locked` |
| `state_.story` | Any story room | Hud: the interface of a story; Oscar sees | `storyHud`, `lit` |
| `story->over`, or a dream after its first stage | Dreams and the end of a story | Step: locked, looks around | `locked`, `looks` |
| `state_.murder` | Murderer in the apartment | Step: bullets kill also an invulnerable player. Hud: quiet | `mortal`, `quietHud` |
| `murder->phase != Waiting` | The same | Step: locked, looks around | `locked`, `looks` |
| `coma->patient()` | Dream in the coma | Step: walks slowly | `pace` |
| `coma->ends()` | The same | Step: locked, looks around, does not turn, nothing moves the camera. Aim: no turn, no crosshair | `locked`, `looks`, `turned`, `keepsFacing`, `cameraStops`, `hidesCrosshair` |
| `state_.producer` | Producer | Hud: the interface of a story; Oscar sees | `storyHud`, `lit` |
| `finishesProducer()` | The same | Step: locked without looking, stays in place, does not turn. Aim: no turn | `locked`, `pinned`, `turned`, `keepsFacing` |
| `carriesGirl()` | The same | Step: walks slowly | `pace` |
| `heldByOwner()` | Club owner | Step: safe from bullets, locked, looks around. Hud: the interface of a story; Oscar sees | `safe`, `locked`, `looks`, `storyHud`, `lit` |
| `finishesOwner()` | The same | Step: safe, locked without looking, stays in place, does not turn. Aim: no turn | `safe`, `locked`, `pinned`, `turned`, `keepsFacing` |
| `biker->holdsPlayer()` | Biker | Step: locked without looking, does not turn. Aim: no turn | `locked`, `turned`, `keepsFacing` |
| `finishesBiker()` | The same | Step: stays in place | `pinned` |
| `state_.van` | Van | Hud: the interface of a story; Oscar sees | `storyHud`, `lit` |
| `van->calm()` | The same | Step: no combat, the view rests at the player | `noCombat`, `centered` |
| `vanHoldsPlayer()` | The same | Step: locked, looks around | `locked`, `looks` |
| `hiddenByVan()` | The same | Aim: no turn | `keepsFacing` |
| `stationHoldsPlayer()` | Police station | Step: locked, looks around. Hud: Oscar sees | `locked`, `looks`, `lit` |
| `stranglesPrisoner()`, `prison->unlocking` | The same | Step: does not turn. Not in Aim, see "Found along the way" | `turned` |
| `wardrobeHoldsPlayer()` | Wardrobe | Step: locked, looks around | `locked`, `looks` |
| `wearsGown()` | The same | Step: walks slowly | `pace` |
| `state_.hall` | Mansion hall | Hud: the interface of a story; Oscar sees | `storyHud`, `lit` |
| `hall->holdsPlayer()` | The same | Step: safe, locked, looks around | `safe`, `locked`, `looks` |
| `hall->shotHimself` | The same | Step: safe | `safe` |
| `hiddenInHall()` | The same | Step: does not turn. Aim: no turn | `turned`, `keepsFacing` |
| `hall->calm()` | The same | Step: no combat, the view rests at the player | `noCombat`, `centered` |
| `hall->looksAtPhone()` | The same | Step: the view goes to the telephone without a talk | `showsSpeaker` |
| `state_.balcony` | Mansion balcony | Step: no combat. Hud: the interface of a story; Oscar sees | `noCombat`, `storyHud`, `lit` |
| `balcony->holdsPlayer()` | The same | Step: safe, locked, looks around, does not turn. Aim: no turn, no crosshair | `safe`, `locked`, `looks`, `turned`, `keepsFacing`, `hidesCrosshair` |
| `bar->phase != Over` | Bar of the biker | Step: locked, looks around; the view stays close, also during a talk | `locked`, `looks`, `viewFixed`, `viewReturns` |
| `hideout->held()` | Hideout | Step: safe, locked, looks around, the view stands | `safe`, `locked`, `looks`, `viewStands` |
| `helmetFrame_` | Biker puts on his helmet | Step: locked, looks around, the view stands | `locked`, `looks`, `viewStands` |
| `raidHoldsPlayer()` | Phone raid | Step: locked, looks around, the view stands | `locked`, `looks`, `viewStands` |
| Phase `Plea` or `Warning` | The same | Step: the view comes back, although he is held or listens | `viewReturns` |
| `raidTurnsPlayer()` | The same | Step: does not turn. Aim: no turn | `turned`, `keepsFacing` |
| `RoomId::PhoneRaidOffice` | The same | Hud: the interface of a story, and the sign for the cleaver | `storyHud`, `showsArms` |
| `janitorsHoldPlayer()` | Cleaner, terminal and janitors | Step: locked, looks around, the view stands | `locked`, `looks`, `viewStands` |
| `janitorsHoldAim()` | Terminal and janitors | Step: does not turn. Aim: no turn | `turned`, `keepsFacing` |
| `ritualHoldsPlayer()` | Ritual | Step: locked, looks around, the view goes to them also between their words. Aim: no crosshair. Hud: no sign to the car; Oscar sees | `locked`, `looks`, `showsSpeaker`, `hidesCrosshair`, `hidesWay`, `lit` |
| `telephone.call` | Call in Neighbors | Hud: Oscar sees | `lit` |
| `ledgeWalk_` | Ledge | Step: safe. Aim: no turn | `safe`, `keepsFacing` |
| `climb_`, `hatch.opening` | Hatch | Aim: no turn | `keepsFacing` |
| `car_.phase != Parked` | Car and motorcycle | Step: safe. Aim: no turn, no crosshair | `safe`, `keepsFacing`, `hidesCrosshair` |
| `hospital->talk` | Talk at the hospital bed | Aim: no turn, no crosshair | `keepsFacing`, `hidesCrosshair` |
| `!patientTurns()` | Hospital | Aim: no turn | `keepsFacing` |

Not scenes, so not flags: `talking()`, `dead()`, `executing()`, `shield_`, `maskSlip_`, the kind of the room and the mask.

### 4. Mission rules and masks

Low risk. Review: the last paragraph of ["`WalkSession` is responsible for everything"](architecture-review.md#walksession-is-responsible-for-everything).

Steps:

- [x] Move `stageClear`, `objectiveDone`, `completeMission` and the part of `stepHud` that decides the outcome of the mission from `src/scene/SessionHud.cpp` to a separate file of mission rules.
- [x] Move `wearMask`, `chooseMask`, `stepMask`, `takeStartWeapon` and `maskCovers` to the masks: `src/scene/Mask.cpp` or a new file beside it.
- [x] Add the new files to the project map in the README.

Do not change: the bodies of the functions. This only moves code between files.

Done when:

- [x] `SessionHud.cpp` has only the interface and its drawing.
- [x] The tests pass without changes.

Result: commits `148310f` and `0faf239`.

- The rules of the mission are in `src/scene/Mission.cpp`. The part of `stepHud` is the function `stepOutcome` since task 3, so it moved as it was.
- The masks are in the new file `src/scene/WornMask.cpp`. `Mask.cpp` describes the masks and does not know `WalkSession`, so it stays like that.
- Three functions that the task does not name moved with the masks: `maskMenuHolds`, and `seesDarkness` with `gloom`, the darkness of Oscar's mask.
- The bodies are the same: the three files together have exactly the lines of the old `SessionHud.cpp`, except for the includes and the comments at the top.

### 5. The main loop

Medium risk: no automatic test covered this code before this task. Review: ["The main loop"](architecture-review.md#the-main-loop).

`runWalkApp` in `src/macos/MacApp.mm` is one function of almost 300 lines.

Steps:

- [x] Turn the loop into a class: fields in place of local variables and lambdas.
- [x] Give every method one responsibility: events and input; the step of the main menu; the step of the pause menu; the step of the game; sound; the window title and the cursor; the frame.
- [x] One place decides the mode: menu, pause or game.
- [x] The choice of the renderer mode from task 1 (`showCurrent`) stays the only one.

Do not change: the timing. The step is 16 666 667 ns, a frame runs at most six steps, and the game continues from the moment of the pause.

Done when:

- [x] Every method of the class fits the guideline for the length.
- [x] The tests pass.
- [x] Tested: the main menu and the settings (`MenuSavesTheSettings`, `ExitLeavesTheGame`, `StorageTest`).
- [x] Tested: the start of a chapter, the pause, a restart from the pause menu and with the **R** key (`ChapterBeginsWithItsTitleAndThenTheRoom`, `PauseGoesOnFromTheSameMoment`, `PauseRestartsTheMissionFromItsFirstRoom`, `PauseRestartsATitle`, `RestartKeyGivesADeadPlayerAnotherTry`).
- [x] Tested: the results screen and the way to the next chapter (`ResultsLeadToTheNextChapter`).
- [x] Tested: the window loses the focus and gets it back (`GameFallsSilentBehindAnotherApp`).
- [x] Tested: the inspector on **F1**, its pause and its single steps (`InspectorStopsTheRoomAndMakesSingleSteps`, `InspectorTakesTheKeysAndTheMouse`).

These items asked for checks by hand at first. The maintainer decided that they have to be tests, so that everybody can repeat them.

Result: commits `8730e76` (the class), `100667a` (the saved data) and `9c77fc1` (the loop without the system).

- `GameLoop` in `src/scene/GameLoop.cpp` is the whole logic. It knows neither SDL nor Metal, and reaches the system through the interface `GameHost`. `MacGame` in `src/macos/MacApp.mm` implements it with the window, the renderer and the speakers.
- `GameLoop::mode` decides between the menu, the pause and the game. `showCurrent` is still the only place that picks the mode of the renderer. The longest method is `stepPause`.
- `tests/GameLoopTests.cpp` plays the loop with a host of its own. After every frame it checks that the renderer holds what the frame needs. 14 errors were put into the loop one by one, and the tests caught each of them.
- `tests/StorageTests.mm` checks the saved settings and the saved progress in an empty store.
- The tests do not cover `Window`: how macOS itself gives the focus and draws the cursor. This task did not change that code.

### 6. Drawing of the player

Low risk.

`WalkSession::appendPlayerDraws` has 223 lines and lies in `src/scene/PlayerCombat.cpp`, beside the rules of combat.

Steps:

- [x] Move the function to a separate file for the drawing of the player. Do not change its body.
- [x] In a separate commit, split it into two parts: which pose the player has now (sprite, frame, offset) and how to draw it.
- [x] Update the row of `PlayerCombat.cpp` in the project map in the README: it names the choice of the pose now.

Do not change: the rules of combat and the order of the draws.

Done when:

- [x] `PlayerCombat.cpp` has no drawing code.
- [x] The choice of the pose adds no sprites to the list, and the drawing does not decide the pose.
- [x] The tests pass, the offscreen frame test included.

Result: commits `ac5d4f2` (the move) and `563a4ba` (the split).

- `WalkSession::playerPose` in `src/scene/PlayerDraws.cpp` chooses the pose and returns a `PlayerPose`: the frames with their directions, the place of the mask and the light. `appendPose` draws it and chooses nothing.
- The biker, the human shield, the patient, the dreamer and the ledge have drawing functions of their own beside their scenes, as before. `appendPlayerDraws` only calls the right one. Task 9 asks this question for the scenes: "whether I draw the player myself".
- The balcony adds its pose in `addBalconyPose` and needs no `std::function` any more.
- The longest function is `scenePose`, inside the guideline for the length.
- Checked with the temporary trace of task 3: the draws of the player are the same after each of about 3.1 million steps, and the steps reached every branch in `PlayerDraws.cpp`.

### 7. The file of the enemies

Low risk.

`src/scene/Enemy.cpp` has 1383 lines: the behavior of the enemies, the bullets, the hits of the player, the choice of sprites, death and doors.

Steps:

- [x] Move the bullets (`stepBullets`) to their own file.
- [x] Move the hits and the damage (`playerMelee`, `finishEnemy`, `killEnemy`) to their own file.
- [x] Move the choice of the sprite (`EnemyState::sprite`) to its own file.
- [x] In a separate commit, split `stepEnemies` into the common handling of states (corpse, knocked out) and one function for each behavior.
- [x] Update the project map in the README.

Do not change: the data model. `EnemyState` stays a flat structure, and `EnemyKind` picks the behavior.

Done when:

- [x] `Enemy.cpp` has only the behavior of the enemies. "Result" gives its number of lines before and after.
- [x] `stepEnemies` fits the guideline for the length.
- [x] The tests pass without changes.

Result: commits `0096ecd` (the files) and `766cf2e` (`stepEnemies`). `Enemy.cpp` had 1383 lines and has 594 now.

- The bullets are in `Bullets.cpp`, the blows and the damage in `EnemyDamage.cpp`, and the sprites in `EnemySprites.cpp`.
- The task does not name two more parts that are not behavior either: the thrown weapons are in `ThrownWeapons.cpp`, and `spawnEnemy` is in `EnemySpawn.cpp`. What several of these files need, such as `lineClear` and `armed`, is in `EnemyRules.cpp`.
- `stepEnemies` has 21 lines. `stepStranger` has the kinds that do not inherit `objEnemy`, `behave` picks the behavior of the others, and `stepFighter` adds the doors and the blow.
- The task allows no change in the functions that moved, so some are still longer than 60 lines: `playerMelee`, `stepBullets`, `spawnEnemy`, `stepWeapons` and `stepUnarmed`.
- `scripts/compare_simulation.py` finds no difference after either commit: 3.1 million steps.


## Stage 2

This stage describes a direction, not a finished design. Until task 9 is done, nobody knows the final shape of the scene interface. So tasks 10–12 are refined from its result.

### 8. The player as a separate entity

Medium risk. Depends on tasks 3 and 6.

Steps:

- [x] List the fields of `WalkSession` that describe the player: position, speed, direction, step, inventory, mask, wounds, death, execution, human shield. Write in "Result" what goes to `Player` and what stays.
- [x] Move these fields to a structure `Player`.
- [x] Turn movement and collision into functions that get `Player`, the room and the state of the room explicitly.
- [x] Do the same for combat and executions.
- [x] Do the same for the camera, the crosshair and the target lock.

Do not change: `WalkSession` still owns the state of the room and the order of the step. The tests may follow a change of its public API, but their checks stay as strict as they are (decision of the maintainer, 2026-12-20).

Done when:

- [x] The rules of the player are not methods of `WalkSession` and are not its friends.
- [x] `src/scene/WalkSession.hpp` is clearly shorter than 655 lines. "Result" gives the number of lines before and after.
- [x] The tests pass. "Result" lists every change in them.

Result: commits `8f2daba` (the structure), `2cacb69` (movement), `7a15057` (combat), `45bcb7f` (executions) and `5e404b8` (camera and aim).

- `WalkSession.hpp` has 582 lines. It had 655 at the review and 740 before this task.
- The rules are functions in `PlayerMovement`, `PlayerCombat`, `PlayerExecution`, `Ambush`, `Shield`, `PlayerDeath`, `PlayerView` and `WornMask`. They get `Player` and `PlayerWorld`: the room, its state, the score and the interface.
- `WalkSession` keeps the order of the step (`stepWalk`, `stepCombat`, `stepCamera` and so on), and what needs a scene: `useRoom` asks the window, the cell, the keys and the dumpster before the player fights.
- The ways out of a room can open or close in the middle of a step. A hostage who falls closes the stairs, and the death of the hobo opens the car. So `Ground` keeps the state of the room and not the answer. `tests/PlayerMovementTests.cpp` checks both cases.
- `outsiders_` was the only field of the session that the collisions needed. It is in `WalkRoomState` now, beside `shutExits`, and every step computes it anew.
- The drawing of the player is still a part of the session, because most of his poses belong to scenes. Task 9 decides that.
- Changes in the tests: `DeadlineTests.cpp` calls `remainingEnemies(state)` without `WalkSession::`. Three tests are new.
- `scripts/compare_simulation.py` finds no difference to the commit before this task: 3.1 million steps.

| Part | Fields |
|---|---|
| `Player` | place, speed, direction, step; weapon, reload, attack and the held button; execution, human shield, target lock; mask, wounds, death, protection by the inspector; sickness after the first murder by hand |
| `PlayerView` | camera, crosshair and its reach, whether the view is away from him |
| Stays in `WalkSession` | room and its state, score, interface, talks, menu of the masks, date, darkness of Oscar's mask, stairs; the state of scenes, which is for task 10: car, climb, ledge, elevator, helmet, motorcycle, volume of the janitors |

### 9. The scene interface and two pilot scenes

High risk: this task decides whether the idea works. **Needs a decision of the maintainer** after the first step. Depends on tasks 3 and 8. Review: the table in ["`WalkSession` is responsible for everything"](architecture-review.md#walksession-is-responsible-for-everything).

A scene becomes a module that lies in its own files and answers one set of questions:

| Question | Where the answer is now |
|---|---|
| What are my state and my pictures | `optional` fields in `WalkRoomState` and `WalkRoom` |
| How to create me for a room | the constructor of `WalkSession` |
| What I do at every stage of the step | calls in `stepWorld` |
| What I forbid the player | the flags from task 3 |
| What I draw in the room, and whether I draw the player myself | `appendRoomDraws`, `appendPlayerDraws` |
| How to blend two of my states for a frame | `WalkSession::between` |
| Which layer depths I need | the constructor of `WalkRenderer` |
| Whether I change the music of the room | `WalkRun::music` |

Steps:

- [x] Write the design of the interface in "Result" of this task: the declarations, the storage, the list of the stages of the step. Do not change code yet. Show it to the maintainer and wait for an agreement.
- [x] Move the van (`src/scene/Van.cpp`): medium complexity, with its own projectiles and fire.
- [x] Move the hospital (`src/scene/Hospital.cpp`): it replaces the control of the player and the camera.
- [x] Write in "Result" which special cases were necessary, and refine the list of scenes in task 10.

The design must decide these points:

- **Stages of the step.** `stepWorld` calls the scenes in different places: before the player (van, station, telephone), together with the dialogs (bar, hideout, ritual), after the enemies (producer, biker, mansion hall). The hospital, the ledge and the hatch take the whole step of the player. The interface needs named stages, and the order of the scenes inside a stage must stay the same.
- **Copies.** Checkpoints and interpolation copy the state. A scene cannot live behind a plain pointer to a base class. Two options fit: a `std::variant` with the list of scenes in one place, or a polymorphic wrapper that can be copied. In C++26 this is `std::polymorphic`: check whether the libc++ of the SDK in use has it.
- **Access to the player.** A scene gets `Player` and the state of the room explicitly, not through `friend` and not as a method of `WalkSession`.

When to stop: if two scenes need clearly more methods than the table above has questions, or special cases for one scene, the idea does not work in this form. Write what was in the way and ask the maintainer before task 10.

Done when:

- [x] The maintainer agreed to the design of the interface.
- [x] The names `van` and `hospital` do not occur in `WalkSession.hpp`, `stepWorld`, `between` and the constructor of `WalkSession`.
- [x] To remove a pilot scene from the game, it is enough to delete its files and one line that registers it.
- [x] The tests pass. (Their access to the state of the two scenes changed, as agreed in the design. What they check did not.)

Result:

The design of the interface, 2026-12-20. The maintainer agreed to it on the same day.

**The idea.** A scene is two types in its own files. `VanArt` has the pictures and the places, is loaded once with the room and never changes. `VanScene` has the state, is copied with the state of the room, and answers the questions. The room knows a list of `SceneArt`, the state of the room knows a list of `Scene`, and nobody else knows the names of the scenes.

```cpp
// Scene.hpp. It knows WalkRoom and WalkRoomState only by name, so WalkRoom.hpp can include it.

// Where in the step a scene has its turn.
enum class SceneStage : u8 { Opening, Surroundings, Fixtures, Talks, Walk, Press, Opponents, Finale };
// Taken: the scene has done everything that was left, and the session goes no further.
enum class Turn : u8 { Open, Taken };

// What a scene can read while somebody asks it.
struct SceneFacts {
  const WalkRoom& room;
  const WalkRoomState& state;
  const Player& player;
  const PlayerView& view;
  const Talk& talk;
};

// What a scene can change in its turn.
struct SceneWorld {
  const WalkRoom& room;
  WalkRoomState& state;
  Player& player;
  PlayerView& view;
  MissionScore& score;
  Hud& hud;
  // The conversation, the interrogation and the talks of the bosses.
  Talk& talk;
  DateTitle& date;
  // The elevator that takes the player away.
  std::optional<usize>& ride;
  const WalkInput& input;

  PlayerWorld players() const;
};

class Scene {
public:
  virtual ~Scene() = default;
  virtual Turn step(SceneStage, const SceneWorld&) { return Turn::Open; }
  virtual void hold(SceneHold&, const SceneFacts&) const {}
  // Opens and closes ways through the room. The room asks for it in updateGeometry.
  virtual void reshape(RoomShape&) const {}
  virtual void draw(std::vector<SpriteDraw>&, const SceneFacts&) const {}
  // Over the room and below the interface, from the top-left corner of the view.
  virtual void drawOver(std::vector<SpriteDraw>&, const SceneFacts&, glm::vec2 viewSize) const {}
  // Empty: the scene leaves him alone. A pose without parts hides him.
  virtual std::optional<PlayerPose> playerPose(const SceneFacts&) const { return std::nullopt; }
  // The previous state is always of the same type.
  virtual void blend(const Scene& previous, f32 amount) {}
  virtual std::optional<Music> music() const { return std::nullopt; }
};

class SceneArt : public std::enable_shared_from_this<SceneArt> {
public:
  virtual ~SceneArt() = default;
  // The scene keeps a pointer to its pictures.
  virtual xyz::polymorphic<Scene> start(WalkRoomState&) const = 0;
  virtual void depths(std::vector<i32>&) const = 0;
};

// WalkRoom.hpp
std::vector<std::shared_ptr<const SceneArt>> scenes;  // in WalkRoom
std::vector<xyz::polymorphic<Scene>> scenes;          // in WalkRoomState, in the same order
```

The answers to the questions of the table:

| Question | Answer |
|---|---|
| State and pictures | the types `VanScene` and `VanArt` |
| Creation | `SceneArt::start` |
| Stages of the step | `Scene::step` with the name of the stage |
| What it forbids the player | `Scene::hold` |
| Drawing, also of the player himself | `Scene::draw`, `Scene::playerPose` |
| Blending | `Scene::blend` |
| Layer depths | `SceneArt::depths` |
| Music | `Scene::music` |
| New: the walls of the room | `Scene::reshape`. `WalkRoom::updateGeometry` asks eight scenes today. |
| New: pictures over the view | `Scene::drawOver`. The hospital has noise and bars, the ritual has bars. |

That is ten functions for a table with eight rows. The two new questions belong to several scenes each, so the condition to stop is not met.

**Storage: `xyz::polymorphic`.** The libc++ of the SDK (Apple clang 21) does not have `std::polymorphic`, also not with `-fexperimental-library`. Abseil has nothing that copies an object behind its base class. The port `jbcoe-value-types` 1.0.1 is in the vcpkg baseline of this project. It is the reference implementation of the same proposal and has only headers, so it suits iOS too. The declarations above compile with it.

The other option is `std::variant<VanScene, HospitalScene, …>`. It needs no library, and a new scene is one line as well. But `WalkRoomState` contains it by value, so `WalkRoom.hpp` would have to include the header of every scene, which task 10 forbids, and a change in one scene would rebuild the whole game.

A scene holds a `shared_ptr` to its pictures and not a pointer into the room: `WalkRun` keeps the states of floors that the player has left, while the rooms themselves are loaded anew.

**Stages.** The session asks all scenes of the room at each of these points, in the order of the list. The order of everything else in `stepWorld` stays.

| Stage | Place in the step | Pilots | Later |
|---|---|---|---|
| `Opening` | after the bullets, the water and the doors | hospital, which takes the whole step | car on its way out |
| `Surroundings` | before the exits are watched | | train, briefcase, alley, bomb; the ledge takes the step |
| `Fixtures` | goes on when the player is dead | van | telephone, station; the hatch takes the step |
| `Talks` | before the player loses or gets his control | | story, bar, hideout, phone raid, janitors, ritual |
| `Walk` | in place of his own steps | | hall, balcony |
| `Press` | before his combat; `Taken` means that the press belongs to the scene | | producer, telephone, station, last gun |
| `Opponents` | after the enemies, also when he is dead | | producer, biker, phone raid, club owner |
| `Finale` | after everybody else, also when he is dead | | raid, hall, balcony |

Task 9 adds only `Opening` and `Fixtures`. Each of the others comes in task 10 together with its first scene.

The order inside a stage is the order of one list, and it can be the same in all stages: 87 of the 109 rooms have at most one scene besides the car and the elevators, and no room has more than five. The van and the hospital never share a room with another scene.

**What moves to the common state,** because more than one scene needs it:

- `WalkRoomState::checkpoint`, a signal of one step like `sounds`. The van and the hospital set it now; in `WalkRun::stepRoom` it can replace the three other comparisons in task 10.
- `WalkRoomState::mercy`: nobody notices a player who has just come back to a checkpoint. It is in the hospital today.
- `WalkRoomState::crushedGlass` and its two pictures in `WalkRoom`. The glass belongs to the room; the van only runs over it.
- `Talk` and `DateTitle`: the fields and the functions for the conversation and for the date leave `WalkSession`. `startNoise`, `noticedFrom`, `appendLight` and `appendTiles` become free functions.

**New fields of `SceneHold`,** in place of questions by name: `shutsElevators`, `hidesWayOut`, `endsMission` (in place of `besieged()`), `keepsBars`, `speaker`, `sendsBack` (in place of `caught()`), `fadeSpeed`, `vision` (in place of `dizzyView()`).

**Where the design departs from the text of the task:**

1. "Delete its files and one line" is only true if the pilots are loaded in files of their own. Otherwise `WalkRoomLoader.mm` does not compile without them. So `placeVan` and `placeHospital` move to `src/gmx/` now, as the pilots of task 12, and the list of these loaders is the one line and also the order of the scenes.
2. "The tests pass without changes" is not possible: 34 lines in `DeadlineTests.cpp`, `TraumaTests.cpp` and `RoomTests.cpp` read `state.van` and `state.hospital`, the fields that have to go. They become `findScene<VanScene>(state)`, and `player().besieged()` becomes a helper of the tests. What the tests check and the numbers in them stay.
3. The check of a saved state in the constructor of `WalkSession` counts the enemies exactly and needs the men of the van for that. It becomes "not fewer enemies than the room has", which is weaker.

**The weak point.** `SceneHold` grows from 24 to 32 fields. They are data without names of scenes, but it is the place to watch in task 10: if every scene brings a field that only it sets, the list of scenes has only moved there.

The order of the work, each step a commit of its own, compared with `scripts/compare_simulation.py`:

1. Add the library.
2. Take `Talk`, `DateTitle` and the free functions out of `WalkSession`.
3. Move the glass, the checkpoint and the mercy to the common state, and add the fields of `SceneHold`.
4. Add `Scene`, `SceneArt` and the calls of the session, and move the van.
5. Move the hospital.

**What came out of it, 2026-12-20.** The idea works: both scenes fit the ten functions of the design, and no function exists for only one scene. `WalkSession.hpp` went from 582 to 537 lines, `WalkSession.cpp` from 792 to 754, `WalkRoomLoader.mm` from 2185 to 2053.

Checked:

- All 570 tests pass after every commit, and `scripts/compare_simulation.py` found every commit the same as the one before it, over 3.1 million steps.
- The script found one mistake on the way: at the entrance of the hospital the faint light of the player had moved to another depth.
- Without the four files of the van and without its entry in `SceneArtLoader.cpp`, the game still builds. The same is true for the hospital. The entry is two lines, because its header has to be included.
- `--profile` passes through all rooms. It does not show the fight with the van, so nobody has looked at its pictures on the screen since the change.

Differences from the design:

- `SceneArt::start` does not get the state of the room, because neither pilot needs it.
- `SceneHold` has 31 fields and not 32. `hidesWay` already had the meaning of the planned `hidesWayOut`.
- The picture of a crushed glass panel lies in the panel and not in the room.

Special cases that were necessary:

- `PlayerPose::lightDepth`: the patient has a light of his own at the entrance.
- `WalkRoom::dizzy`: the renderer needs to know before the first frame whether it has to prepare a second picture.
- Nobody but the hospital reads `WalkRoomState::mercy`. Only the hospital sets `sendsBack` and `vision`, and only the van sets `shutsElevators` and `speaker`. The last two get more scenes in task 10. The first three stay the price of the hospital.
- `WalkRun` still knows the rooms of the hospital by their `RoomId`. That is the way through the chapters and not the scene.

### 10. The other scenes

Medium risk, much work. Depends on task 9.

Move every scene in one commit, then build, run the tests and compare with `scripts/compare_simulation.py`. Split its long functions in a second commit. The list below comes from the fields of `WalkRoomState`. The order goes from the simple scenes to those that take the control.

What the pilots showed about the work:

- A scene brings its loader: move its `place*` function into a file beside `VanLoader.cpp`, and add it to the list in `SceneArtLoader.cpp`. This leaves only the rest of the loader for task 12. The depths of its layers move to `SceneArt::depths`, which is most of task 11.
- A stage of the design is added to `SceneStage` together with the first scene that needs it.
- Scenes that hurt the player (producer, biker, phone raid) need a place for the blow in `SceneWorld`.
- Some rules of the player and of the bullets look at a scene by name: the aim (`hall`), the bullets (`producer`), his death (`murder`), the knives of the biker (`phoneRaid`). Look for one question that answers them all, "who can be hit here", before the first of these scenes moves.
- `musicVolume` asks three scenes. It becomes a field or a function like `music`.
- No room has more than five of these scenes. The fullest are the sewer of the janitors (hatch, rider, motorcycle, cleaner, terminal) and the hotel suite (ledge, janitor, case of the axe).

- [x] Briefcase (`briefcase`): stays common, see "Result"
- [x] Subway train (`train`)
- [x] Alley (`alley`)
- [x] Story dialogs (`story`)
- [x] Bar (`bar`)
- [x] Hideout (`hideout`)
- [x] Phone raid (`phoneRaid`)
- [x] Cleaner and janitors (`cleaner`, `janitors`, file `Janitors.cpp`)
- [x] Ritual (`ritual`)
- [x] Producer (`producer`)
- [x] Biker (`biker`)
- [x] Raid (`raid`)
- [x] Club owner (`owner`)
- [x] Station (`prison`, file `Station.cpp`)
- [x] Wardrobe (`wardrobe`)
- [x] Mansion hall (`hall`)
- [x] Mansion balcony (`balcony`)
- [x] Bomb (`bomb`)
- [x] Delusion (`delusion`)
- [x] Murder and coma (`murder`, `coma`, file `Homecoming.cpp`)
- [x] The climb (`climb_`): `HatchScene`
- [x] The ledge (`ledgeWalk_`): `HotelScene` in `Ledge.cpp`
- [x] The interrogation (`interrogation_`): the questions belong to `Talk`, and `JanitorsScene` leads the talk
- [x] The telephone of Neighbors and the man in the sewer: `TelephoneScene` and `SewerScene`
- [x] The car (`car_`), the elevators (`ride_`) and the motorcycle (`mount_`): stay common, see "Result"

Done when:

- [x] `WalkRoomState` and `WalkRoom` have no fields of separate scenes.
- [x] `stepWorld`, `between`, `appendRoomDraws` and the constructor of `WalkSession` have no names of scenes.
- [x] `WalkRoom.hpp` does not include the headers of scenes.
- [x] The tests pass. Only their access to the state of the scenes may change.

Result: every scene lies in files of its own, 2026-12-20. The list in `SceneArtLoader.cpp` has 30 entries and is also the order in which they get their turn.

| File | Lines before | Lines after |
| --- | --- | --- |
| `WalkSession.hpp` | 537 | 315 |
| `WalkSession.cpp` | 754 | 567 |
| `WalkRoom.hpp` | 568 | 393 |
| `WalkRoomLoader.mm` | 2053 | 1155 |

`Story.cpp` was not one scene but several: the tutorial, the dreams, the apartment and the stores. Only the lights of a room and the end of its story stay in it. `Corpses.cpp` is gone, because each of its dead belongs to a scene.

**What stays common, and why.** These are parts of the game that many rooms have or that go with the player, not scenes of a few rooms:

- The briefcase is an item like a weapon: an enemy drops it, and the player carries it through the rooms.
- The car, the motorcycle, the elevators and the stairs are the ways out.
- The knives, the cleaver and the helmet belong to the biker as the player. His pictures are `WalkRoom::rider`.
- The dance floor, the steam and the banners are only scenery.
- The revolver of the last boss (`lastGun`) is shared by the hall and the balcony, and the player holds it.

So the items of "Done when" are ticked for the scenes only: `appendRoomDraws` still names the briefcase, the car, the elevators, the dance floor, the steam and the biker, and `WalkRoom.hpp` still includes `Rider.hpp`, `DanceFloor.hpp`, `Sauna.hpp` and `Elevator.hpp`. The constructor of `WalkSession` still asks for the kind of the room twice: whether its lights belong to a story, and whether the biker is at home.

**What the interface got.** The questions of the pilots have these answers:

- `SceneWorld::blow` takes the blow of a scene that hurts the player.
- `targets`, `stopBullet` and `stopKnife` say who can be hit here. The rules of the player and of the bullets no longer name the producer, the hall and the phone raid.
- `report` fills `Progress`: whether the mission is done, the car is ready, the stairs are open, the credits follow and so on.
- `reshape` opens and closes walls.
- `music` gives the track of the room, and `SceneHold::musicVolume` how loud it is.

**The weak point.** `SceneHold` grew from 31 to 39 fields, and 13 of them have only one scene that sets them: `blind`, `enemiesWait`, `mortal`, `subject`, `showsWay`, `glow`, `gone`, `legs`, `showsArms`, `showsBars`, `vision`, `alarm`, `sendsBack`. They name no scene, and the session does not know who sets them, but a new kind of scene may need a new field again.

**`SceneHold` after that.** A later change sorted it, so the names of the flags in the table of task 3 and in the text above are the old ones:

- It has three parts: `player`, `camera` and `picture`. They have 29 fields together instead of 39.
- `alarm`, `sendsBack` and `fadeSpeed` hold nothing, so they are in `Progress`. `musicVolume` is a function beside `Scene::music`, and the quietest scene counts.
- `PlayerControl` replaces `locked`, `looks` and `blind`, and `CameraMode` replaces `cameraStops`, `viewStands`, `viewFixed` and `centered`. The strictest scene counts, so no scene can give back what another one takes.
- `turned` replaces `keepsFacing` too. They were apart only because of the police station, which sets both now.
- `scripts/compare_simulation.py` finds three differences. Nobody can see two of them: the player does not turn to the mouse behind the black picture with the date, or while the pictures of the van show him together with the driver. The third is one step long: if the biker skips his threat, the view rests at the player for one step instead of looking ahead.

Checked:

- All 571 tests pass. They differ from the old ones in their access to the state of the scenes.
- `scripts/compare_simulation.py` found every commit the same as the one before it over 3.1 million steps, except for two. Those differ only in tests that set up what the game never does: a shooting range in the tutorial, where the beggar sits now, and a player in the middle of the hall of his house (`d2ce156`), and a test that silenced the metal detectors of the police station by loading a saved state (`2b2ef8e`).
- The script itself changed first (`214456e`, `2f6cfa5`): it ignores the order of two pictures if nobody can see it. A comparison with an older commit shows differences in the pictures.
- The game builds without the files of a scene and without its entry in the list. This was tried for all of them, with four exceptions. The delusion uses the pictures of the store, and the trials of the inspector start the train, the alley and the hall of the mansion by name.
- `--profile` passes through all rooms. It does not play the fights, so nobody has looked at the scenes on the screen since the change.

Functions with more than 60 lines that remain: `HallScene::act` (110) and `BalconyScene::act` (86) are a `switch` with a few lines for each phase, in the order of the story, and they read better in one piece. `HospitalLoader::place` (73), `HallScene::stepBoss` (71) and eight others with 63 to 69 lines are just above the limit.

### 11. Render layers without a list of scenes

Low risk. Depends on task 10.

The constructor of `WalkRenderer` in `src/render/StaticRenderer.mm` had 246 lines and listed the depths of the pictures of every scene.

Task 10 has done most of this: every scene gives its depths through `SceneArt::depths`, and the constructor names none of them. It still collects the depths of the common things one by one, and a missing depth is still found only when something is drawn there.

Steps:

- [x] Collect the depths when the pictures of the room are loaded, or ask the scenes for them through the interface from task 9.
- [x] The error `A sprite depth is missing from the walk render layers` occurs when the room is loaded, not in the middle of the game.

Done when:

- [x] The constructor of `WalkRenderer` has no names of scenes.
- [x] `--profile` passes through all rooms.
- [x] The tests pass.

Result: `WalkRoom::depths` has every depth of the room, 2026-12-20. The constructor of `WalkRenderer` went from 246 lines before task 10 to 69, and it only makes a layer for each of these depths.

- `Resources::animation` notes the depth of every picture that a loader asks for. Nobody has to list them, so `SceneArt::depths` from task 9 is gone again with its 28 functions. `Resources::addDepth` is for the few pictures that do not come from there: tiles that a scene takes out of the scenery, scenery at the edge of the room, a light, the lower half of the car, and weapons that lie still.
- The error is gone instead of earlier. A depth cannot be missing for a picture that was loaded the usual way. For the others `tests/LayerTests.cpp` looks at every step of every test and names the picture, its depth and the room. If one still slips through, the game draws it over the next scenery below and goes on.

Checked:

- All 572 tests pass, and `scripts/compare_simulation.py` finds the same game as before over 3.1 million steps.
- The new check also found nothing with the three changed inputs of the comparison script. Without the calls of `addDepth` for the van, the store and the edge of the room, it names the missing pictures.
- Two frames of every room from `--profile`, 214 in all, are the same in every pixel as before. The rooms need no more textures for their scenery.
- `--profile` passes through all rooms.

### 12. A loader split by scene

Low risk. Depends on task 10.

`WalkRoomBuilder` in `src/gmx/WalkRoomLoader.mm` took 2185 lines: 28 `place*` functions in one chain.

Tasks 9 and 10 have moved the scenes to loaders of their own, and 1155 lines are left. What remains is to check the names of objects that are still there: the people of the hotel and of the police station, `placeHotel`, `placeClub`, `placeSauna`, `placeRider`, and the shapes of the furniture.

Steps:

- [x] Every scene knows which GMX objects are its own: move its `place*` function to a file that loads this scene, in `src/gmx/`.
- [x] The common parts stay in the loader of the room: walls, doors, the player, enemies, weapons, scenery.

Do not change: the layers. `src/scene` still does not include `src/gmx`.

Done when:

- [x] `WalkRoomLoader.mm` has no names of the objects of separate scenes.
- [x] "Result" gives the number of lines of `WalkRoomLoader.mm` before and after.
- [x] `--profile` passes through all rooms, and the tests pass.

Result: `WalkRoomLoader.mm` went from 2185 lines before task 9, and 1159 before this one, to 358, 2026-12-20.

| File in `src/gmx/` | Contents |
| --- | --- |
| `WalkRoomLoader.mm` | The order in which an object looks for its loader, the player, walls, doors, glass, aquariums, weapons, lights, and the ways of the enemies |
| `RoomDraft.hpp` | The room that is being loaded. Every loader gets it |
| `EnemyLoader.cpp` | The enemies of all rooms, with the hotel and the police station, and their pictures |
| `ExitLoader.cpp` | Stairs, elevators, the car and the motorcycle |
| `DecorationLoader.cpp` | The dance floor, steam, banners, and the scenery that moves or glows |
| `Furniture.cpp` | The shapes of couches, desks and tables that are no box |
| `SecretLoader.cpp` | The hidden masks and letters |
| `RiderLoader.cpp` | The biker as the player |
| `PlayerArtLoader.cpp`, `EffectArtLoader.cpp`, `HudArtLoader.cpp` | The pictures that every room with a player needs |

- The scenes already had loaders of their own after task 10. The waiters, the guests, the policemen, the dance floor and the biker are no scenes (see "Result" of task 10), so they went to files by what they are and not by scene.
- `WalkRoomLoader.mm` still knows three rooms by their `RoomId`: the hall of the mansion, the alley and the sauna have a rule of their own for the start of the player, the street and the doors.
- The biker in the bar is placed by `BarLoader` now, so the loader of the biker does not name the barkeeper.
- The longest function, `placeDecoration` with more than 150 lines, is split into one for each kind of light. `RoomDraft::placed` replaces five copies of the same helper in the loaders of the scenes.

Checked:

- All 578 tests pass after both commits, and `scripts/compare_simulation.py` finds the same game as before over 3.1 million steps.
- Two frames of every room, 214 in all, are the same in every pixel as before.
- `--profile` passes through all rooms, and no file in `src/scene` includes `src/gmx`.

### 13. One file for each renderer

Low risk. Does not depend on other tasks.

Steps:

- [x] Split `src/render/StaticRenderer.mm` into files: `ScanlineRenderer`, `DarknessRenderer`, `PauseRenderer`, `DizzinessRenderer`, `TrailRenderer`, `SceneRenderer`, `WalkRenderer`.
- [x] Move the common code from the start of the file to a place that all renderers use.
- [x] Update the project map in the README if it names this file.

Do not change: the bodies of the functions.

Done when:

- [x] `StaticRenderer.mm` is gone, and every renderer has its own file.
- [x] The tests pass, the offscreen frame test included.

Result: `StaticRenderer.mm` with its 1088 lines is gone, 2026-12-20. The seven renderers have a header and a source file each. The longest one is `WalkRenderer.mm` with 269 lines.

The common code has five places, because no renderer needs all of it:

- `SpriteQuads`: the vertices of a sprite.
- `FrameVertices`: one vertex buffer for each frame in flight.
- `VignetteFlicker`: the dark edge of the picture.
- `Pipeline`: the pipelines and the pixel format.
- `StaticScene`: a scene in a texture, and the PNG files.

`FrameTime` lies beside `maxFramesInFlight` in `FramesInFlight.hpp`. The only functions that changed their form are `append` of the flicker and `upload` of the buffers: their bodies moved from the class to the source file.

Checked:

- The lines of the old file and of the new ones are the same, apart from declarations and includes.
- All 578 tests pass, the offscreen frame test included.
- Two frames of every room from `--profile`, 214 in all, are the same in every pixel as before. The profile does not draw the menus, the pause, the scanlines and the trail, so for these there are only the tests and the comparison of the lines.

### 14. Names

Low risk, many edits. **Needs a decision of the maintainer** about the new names. Do it after tasks 8–13.

Steps:

- [x] Propose new names to the maintainer for `WalkSession`, `WalkRun`, `WalkRoom`, `WalkRoomState`, `WalkRenderer`, `runWalkApp`, `WalkInput` and the test fixture `MetroTest`. A name says what the class has become. Wait for an agreement.
- [x] Rename one name in each commit, with no other changes.
- [x] Rename the files after their classes.
- [x] Update the README and the other documents.

Do not change: the save keys `MetroProgress.v1` and `Settings.v1` in `MacApp.mm`. The game finds the progress of the player by them.

Done when:

- [x] A search in `src/` and `tests/` does not find the old names from the first step.
- [x] The new build reads the progress that an old build saved.
- [x] The tests pass.

Result: the maintainer agreed to these names, 2026-12-20. "Walk" came from a time when the game could only walk through a room.

| Before | Now | What it is |
| --- | --- | --- |
| `WalkRoom`, `loadWalkRoom`, `walkRooms` | `Room`, `loadRoom`, `storyRooms` | A room as it is loaded |
| `WalkRoomState` | `RoomState` | What has changed in it |
| `WalkSession` | `RoomSession` | The player in one room |
| `WalkRun` | `GameRun` | The way through the rooms: stairs, retries, saved floors |
| `WalkInput` | `PlayerInput` | What the player presses in one step |
| `WalkRenderer` | `RoomRenderer` | The picture of a room |
| `runWalkApp`, `WalkAppOptions` | `runGame`, `GameOptions` | The start of the game |
| `MetroTest` | `GameTest` | The fixture of the tests |
| `WalkRoomBuilder`, `WalkRoomLoader.mm` | `RoomBuilder`, `RoomLoader.mm` | |
| `WalkGeometry` | `RoomGeometry` | |
| `WalkInspector` | `Inspector` | |
| `WalkTrials` | `Trials` | |

`WalkHome` keeps its name: it is the walk home from the hospital. The results above and the [review](architecture-review.md) describe their own time, so the old names stay there. This table translates them.

Checked:

- The tests pass after each of the commits, and a search in `src/` and `tests/` finds none of the old names.
- `scripts/compare_simulation.py` finds the same game as before the first renaming over 3.1 million steps. The fixture came last, because the script finds the tests by their names: it skips the tests of `MetroTest` in a comparison with an older commit. That commit changes nothing but the name.
- `Storage.mm` is the same file as before, and two new tests read a profile as older versions have saved it, with the keys `MetroProgress.v1` and `Settings.v1`.

### 15. Description of the architecture

No risk. Do it after task 10, when the things to describe exist.

Steps:

- [x] Write `docs/architecture.md`: the layers and what must not include what; the simulation step by stages; what a scene is and how to add a new one; checkpoints and interpolation; how the tests play the game.
- [x] Add a link from the README.
- [x] Move to the description what is still true in the review, and note in the review that it describes a past state.

Done when:

- [x] The description is enough to add a new scene without reading the other scenes.
- [x] Every name of a file and a class in the description exists in the code.

Result: [The architecture](architecture.md), 2026-12-20. It has the layers, the way from a key to a picture, the step in its order, the stages and the questions of a scene, a complete example of a new scene, checkpoints and interpolation, the renderer, the tests, and the decisions of the review that are still true. The README links to it in two places. The review says at its start that it describes a past state.

Checked:

- The example of the document, a jukebox that the player can turn off, was copied out of it into the tree. It compiled, and its test passed with all others. It is not a part of the game.
- An AI agent wrote another scene with the document and the headers alone, without a look at any existing scene: sinks that break off the wall, slide and kill. It compiled at the first try, and 8 of its 9 tests passed. The last one failed because the document did not say that an object has no picture yet when a loader gets it. The agent also named other gaps. They are filled now, and with one line changed as the document says, all tests passed.
- Every file, class and function that the document names exists in the code, apart from those of the example.

## Found along the way

Write here what you notice outside your task: a bug, a strange place, an idea. The format: the date, the file, what you noticed. The maintainer decides whether an entry becomes a task.

- 2026-12-20, `src/scene/Station.cpp`: while the player unlocked the cell or strangled the prisoner, a frame between two steps turned his picture to the cursor. The long condition in `aimAt` had forgotten the police station. Fixed on the same day: the station sets `keepsFacing` too.
