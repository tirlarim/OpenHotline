# Development

[The architecture](architecture.md) explains how the code is put together, and [Building](building.md) how to build it. [How the game plays](gameplay.md) describes what each chapter and screen does.

## Compare with an earlier commit

After a change that must not change the game, such as a refactoring, compare it with an earlier commit:

```sh
./scripts/compare_simulation.py HEAD
```

The script builds that commit beside the working tree, plays all tests in both versions, and names the first step that differs. It takes about a minute, and a few more the first time. It does not see the full-screen scenes and the menus.

## Edit rooms and sprites

The rooms are JSON files in [`resources/rooms/`](../resources/rooms/README.md). Edit one and rebuild:

```sh
./scripts/build.sh release-arm64-apple
```

CMake bakes the JSON into FlatBuffers. At runtime the loader verifies them and reads the fields directly, so the game parses no text. The sprites, objects, fonts, sounds and [words](../resources/README.md#words) have [JSON files](../resources/README.md) too.

## Metro inspector

Press **Tab** or **F1** to open the Dear ImGui inspector. It uses the upstream Metal 4 and SDL3 backends from v1.93.1. Inspect enemy positions, AI states, paths, attack frames, door angles, swing attribution, recovery timers, and dropped weapons. Pause the simulation, advance one step, or reset the current room. Closing the inspector resumes simulation. The **Invulnerable** checkbox permits testing pursuit and dodging without dying. **Show collisions** outlines everything that stops somebody: walls and furniture in green, the furniture that shots fly over in orange, doors in blue, the barriers of the exits and the closed stairs in yellow, the enemies in red and the player in white.

The AI trial buttons start paused. Use **Step** to inspect individual simulation steps or clear **Pause simulation** to let the trial run.

1. **Wall chase** at the entrance. The enemy starts in the bathroom with the player across the wall. The yellow path passes through the door and into the hall. Try moving the player while Invulnerable is enabled to observe route updates.
2. **Melee attack** at the entrance. Allow the enemy to approach and attack. The player dies when the forward or current body mask contacts the player. Press R to repeat the trial.
3. **Return to post** at the entrance. After the enemy kills the player, observe its return path and the At post state.
4. **Wall chase** on the lower floor. The enemy must navigate around the horizontal wall and locker rows to reach the player.
5. **Lost target** on the lower floor. A locked door separates the enemy and player. The enemy searches, then returns to its post.

At the entrance, the **Player combat trials** use the selected weapon in the combo box. Each trial starts paused with a fixed setup. Close the inspector with Tab to resume and aim at the target to the right of the player.

| Trial | Check |
| --- | --- |
| Strike | Select Fists and click LMB. The enemy falls and drops a club. Repeat with Club, Pipe, Bat and Knife to check lethal strikes. Aim away to check a miss. |
| Execution | Press Space. With fists, click between punches until the enemy dies. With a blunt weapon, click three times, waiting for each swing. With a knife, wait for the automatic animation. |
| Pickup | Tap RMB near the weapon on the floor, then tap again to throw it. Press R to repeat and hold RMB to drop the weapon after picking it up. |
| Throw | Select a blunt weapon and tap RMB. The target falls and drops its own weapon. Select Knife to test the knife impact. |

The door trial buttons remain available at the station entrance:

1. Select **Enemy opens** on the horizontal door at (288, 357) or the vertical door at (309, 96). The test starts paused. Clear **Pause simulation** and watch the enemy push the door and the swing attribution change to Enemy.
2. Select **Player slam (W)** on the horizontal entrance door. Close the inspector with Tab and hold W for about one third of a second. Open the inspector again and pause. The weapon should be on the floor or still moving, and the enemy should be knocked out.
3. Repeat **Player slam (D)** on the vertical door, using D instead of W. Resume simulation and watch the enemy recover after the 100–220 step wait and get-up animation.
4. Reset the room and defeat both entrance enemies. Walk into the stairs and observe the two mobile enemies, four stationary enemies and briefcase carrier downstairs.

To check stair travel from the station entrance, select **Stairs → Clear and return** in the inspector:

1. Close the inspector with **Tab** and hold **W** until the invisible gate stops you. The stair arrow is hidden while the guard is alive.
2. Aim right at the guard and click **LMB** once with the equipped bat. The guard drops a club and the stair arrow appears. Leave the club on the floor.
3. Hold **W** until the scene fades and the lower floor appears. Release **W**, then hold **S** to return up the cleared staircase.
4. Reopen the inspector. The guard should still be dead, the club should still be on the floor and the bat should still be equipped. Select **Reset room** to leave the trial.

To test the case, select **Stairs → Briefcase pickup** on either Metro floor. The trial starts paused downstairs, near the return stairs, with a bat equipped.

1. Close the inspector with **Tab**, aim down at the carrier and click **LMB**. One case drops and an arrow appears over it.
2. Walk toward the case and press **RMB** while touching it. The bat drops, and the inspector reports **Carrying briefcase**.
3. Walk south into the stairs with **S**. Check the carrying pose after the ascent and watch the train arrive. The stairs stay blocked while the train is present.

To inspect the arrival without clearing both floors, select **Subway → Train ambush** at the station entrance. The trial starts paused beside the left train with **Invulnerable** enabled. Close the inspector with **Tab** and watch the two doors open and release the fighters. Reopen the inspector and pause to advance individual steps. Use **R** to restart the arrival and **Reset room** to leave the trial.

The trial buttons set up the player, test weapons and, where applicable, one enemy. Other enemies are suspended for a repeatable test. Reset the room before returning to the normal walk-through.

Select **Car → Car departure** at the station entrance to start after the wave, near the car. Close the inspector with **Tab** and press **S** to walk into the open door. The player should board, the headlights should come on, and the car should move right during the fade. Check that the player arrives in **The Metro — Alley** with the briefcase.

In the alley, select **Alley → Dumpster ambush** to start beside the dumpster with the briefcase.

1. Close the inspector with **Tab**, aim up at the dumpster, and click **LMB**. Check that the lid moves, the arrow disappears, and the player puts away the case. The camera moves to the hobo, who speaks. Click **LMB**, or press **Space** or **Enter**, to answer, or hold **RMB** to skip.
2. Walk south to the cross street, then west around the building. The hobo approaches with a bat. Aim at him and punch with **LMB** when he is close. He falls and drops one bat.
3. Step up to him, press **Space**, and click **LMB** each time the fist animation returns to its ready pose. To check the bat variant, wait for the bat to settle, pick it up with **RMB**, then use **Space** and one **LMB** click. Both executions end with **Alley cleared**. About three seconds later the player takes his mask off and is sick, unless he has already reached the car. He cannot move for four seconds, and the weapon in his hands is gone.
4. Press **R** after the deposit to restart beside the dumpster with the case already deposited, at the words of the hobo. Select **Dumpster ambush** again to replay the deposit.

After the execution, return to the car at the north end of the alley. The barriers open and the car door opens as you approach. To test only this section, select **Car → Alley departure** in the alley inspector. Close the inspector with **Tab** and hold **W** to board. The car rolls left during the fade and the results screen opens. Press **R** on the results screen to replay from the current checkpoint. After the completion screen has saved the score, **R** restarts the mission from its first room.

Select **Score preview** in the Metro inspector to open the results directly. The fixed scenario has two defeated enemies, two distinct weapon pickups, one settled combo and an elapsed time of 20 seconds.

| Killings | Boldness | Combos | Time bonus | Flexibility | Mobility | Special | Total | Par | Grade |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | :--- |
| 800 | 2,180 | 1,100 | 8,400 | 1,000 | 328 | 0 | 13,808 | 13,000 | C- |

Watch the categories count up in order. Hold **LMB** to speed up the count. Once the large total appears, wait a moment, then release and click again to open the detailed results. Verify the 20-second time, feat list, play style and grade. Click again after the grade appears to continue.

Select **Recording preview** to compare the native results with the reference recording from 0:45 to 1:05. Let the rows count up at normal speed. The score settles at **23,417 / 13,000** with **76,583** points to the next weapon unlock. Continue to see **78 seconds**, **Combo Trainee**, and grade **B+**.

The GMX scanline tile is visible across the game and results. The original pattern shifts to a new random offset on every simulation step, so look for the uneven horizontal bands changing position over the sunset in **Recording preview**.

Select **Unlock preview** to repeat the same result with 45,000 career points and a previous high score of 16,200. Continue from the details once the **C-** grade appears. Click to reveal **Rasmus**, wait until the light has passed over the mask, then click again to see the weapon screen. These two pages have no prompts, as in the original. Reveal **Samurai Sword** and continue to the completion screen. It should show 58,808 career points and a high score of 16,200. Press **R** to return to the inspector checkpoint.

The game saves The Metro's completion, high score, best grade, and unlocked rewards in the local OpenHotline profile after the results sequence is complete. Inspector trials use temporary progress, and so does a mission that continues after **Reset room** in any room but the first.

The profile is in `~/Library/Application Support/OpenHotline/`: `settings.json`, `progress.json` and `window.json`. They are plain text, so you can copy them to another computer or edit them while the game is closed. A value that is missing stays as in a new game. If the game cannot read a file, it renames it to `settings.damaged.json` or `progress.damaged.json` and begins without it. Earlier versions kept the profile in the defaults of macOS. The game copies it into the files once and does not change the old one.

Use `--static` to inspect the full room. Use `--capture` to export the 640 × 512 room or the saved 480 × 270 GMX camera to PNG. Capture renders offscreen and keeps focus on the current app.

```sh
app=./cmake-build-release-arm64-apple/OpenHotline.app/Contents/MacOS/OpenHotline
"$app" --capture metro-entrance.png
"$app" --camera --capture metro-camera.png
```

The static and capture modes show the station entrance, or another room with `--room`. The walk-through supports `rmTutorial`, `rmDream1`, `rmSequence1`, `rmSequence1Downstairs`, `rmStore1`, `rmTrainstationEntrance`, `rmTrainstationDownstairs`, `rmAlley`, `rmSequence2`, `rmSequence2Downstairs`, `rmApartment1Entrance`, `rmApartment1Upstairs`, `rmPizzaHut1`, `rmSequence3`, `rmSequence3Downstairs`, `rmApartment2Entrance`, `rmApartment2Upstairs`, `rmVideoStore1`, `rmSequence4`, `rmSequence4Downstairs`, `rmHouse1Downstairs`, `rmHouse1Upstairs`, `rmBar1`, `rmDream2`, `rmSequence5`, `rmSequence5Downstairs`, `rmHouse5Downstairs`, `rmHouse5Upstairs`, `rmStore2`, `rmSequence6`, `rmSequence6Downstairs`, `rmHouse2Downstairs`, `rmHouse2Upstairs`, `rmSecretSewer`, `rmPizzaHut2`, `rmSequence7`, `rmSequence7Downstairs`, `rmHotelEntrance`, `rmHotelSuite`, `rmVideoStore2`, `rmSequence8`, `rmSequence8Downstairs`, `rmBuildingFloor1` to `rmBuildingFloor4`, `rmPhoneHomEntrance`, `rmPhoneHomUpstairs`, `rmBar2`, `rmDream3`, `rmSequence9`, `rmSequence9Downstairs`, `rmHouse3Downstairs`, `rmHouse3Basement`, `rmHouse3Upstairs`, `rmStore3`, `rmSequence10`, `rmSequence10Downstairs`, `rmSwatDownstairs`, `rmSwatUpstairs`, `rmPizzaHut3`, `rmSequence11`, `rmSequence11Downstairs`, `rmHouse4Middle`, `rmHouse4Left`, `rmHouse4Right`, `rmHouse4Upstairs`, `rmVideoStore3`, `rmSequence12`, `rmSequence12Downstairs`, `rmOfficeEntrance`, `rmOfficeFloor2`, `rmOfficeFloor3`, and `rmBar3`. It uses the room's collision bounds and presents the world through a following camera. Story progression is tracked in the Metro checklist.

## Measure the performance

```sh
"$app" --profile
"$app" --profile --room 12
```

The app loads each room in the order of the story and plays 300 frames of it without a window, or fewer if the player walks out of the room. It logs the time to load the atlas at the start. For each room it logs the time for the data and for the pictures of its layers, then the number of frames and the average cost of one: the simulation step, the encoding, the slowest of both together, and the time on the GPU at the size of the first window on a Retina display. Use a release build, and compare the numbers only on the same Mac.

## Project map

This is what each file is for. How they work together is in [the architecture](architecture.md).

| Path | Contents |
| --- | --- |
| [`src/AppOptions.cpp`](../src/AppOptions.cpp) | Command-line options |
| [`src/App.cpp`](../src/App.cpp) | Mode selection |
| [`src/gmx/SceneLoader.mm`](../src/gmx/SceneLoader.mm) | Room scenery: backgrounds, tiles, and placed instances |
| [`src/gmx/RoomLoader.mm`](../src/gmx/RoomLoader.mm) | Loading a room: the order in which its objects find their loaders, walls, doors, glass, weapons, lights and the ways of the enemies |
| [`src/gmx/RoomDraft.hpp`](../src/gmx/RoomDraft.hpp) | The room that is being loaded, for all loaders |
| [`src/gmx/EnemyLoader.cpp`](../src/gmx/EnemyLoader.cpp) | The enemies and their pictures |
| [`src/gmx/ExitLoader.cpp`](../src/gmx/ExitLoader.cpp) | The ways out: stairs, elevators, the car and the motorcycle |
| [`src/gmx/DecorationLoader.cpp`](../src/gmx/DecorationLoader.cpp) | Scenery that moves or glows |
| [`src/gmx/Furniture.cpp`](../src/gmx/Furniture.cpp) | The places that the furniture takes: the baked shapes of their masks, and the pieces that take another place on purpose |
| [`src/gmx/MaskShape.cpp`](../src/gmx/MaskShape.cpp) | The boxes of a precise mask, which the packer bakes from the pixels |
| [`src/gmx/SecretLoader.cpp`](../src/gmx/SecretLoader.cpp) | The hidden masks and letters |
| [`src/gmx/RiderLoader.cpp`](../src/gmx/RiderLoader.cpp) | The biker as the player |
| [`src/gmx/PlayerArtLoader.cpp`](../src/gmx/PlayerArtLoader.cpp), [`EffectArtLoader.cpp`](../src/gmx/EffectArtLoader.cpp), [`HudArtLoader.cpp`](../src/gmx/HudArtLoader.cpp) | The pictures of the player, of the blood and the smoke, and of the interface |
| [`src/gmx/SceneArtLoader.cpp`](../src/gmx/SceneArtLoader.cpp) | The list of all scenes. Each of them has a loader beside it, which takes its objects out of a room |
| [`src/gmx/`](../src/gmx) | The baked rooms and the catalog of sprites, objects, fonts and sounds, and the art of the menus |
| [`src/scene/RoomSession.cpp`](../src/scene/RoomSession.cpp) | Fixed-step movement, stair collision, and camera |
| [`src/scene/Effects.cpp`](../src/scene/Effects.cpp) | Blood, smoke, camera shake, and background flashes |
| [`src/scene/Hud.cpp`](../src/scene/Hud.cpp) | Crosshair, score, banners, hints, and prompts |
| [`src/scene/Mission.cpp`](../src/scene/Mission.cpp) | When a stage, a mission and its objective are done |
| [`src/scene/Mask.cpp`](../src/scene/Mask.cpp) | Mask positions for each animation |
| [`src/scene/Story.cpp`](../src/scene/Story.cpp) | The lights of a room where the player only follows a story, and the end of that story |
| [`src/scene/Tutorial.cpp`](../src/scene/Tutorial.cpp) | The beggar who explains the game |
| [`src/scene/Dream.cpp`](../src/scene/Dream.cpp) | The three people with masks and their words |
| [`src/scene/Home.cpp`](../src/scene/Home.cpp) | The apartment: the answering machine, the mail of the day and the papers |
| [`src/scene/Shop.cpp`](../src/scene/Shop.cpp) | The stores, the restaurant and the bar after a chapter: the man behind the counter, his gifts, and the dead in his place |
| [`src/scene/PartTitle.cpp`](../src/scene/PartTitle.cpp) | The typed title of a part |
| [`src/scene/ChapterTitle.cpp`](../src/scene/ChapterTitle.cpp) | The title of the chapter before the mission |
| [`src/scene/CityDrive.cpp`](../src/scene/CityDrive.cpp) | The city that passes the car, and the drive home |
| [`src/scene/Conversation.cpp`](../src/scene/Conversation.cpp) | Talking head, its text, and turning the pages |
| [`src/scene/Talk.cpp`](../src/scene/Talk.cpp) | Who speaks to the player now, the words in French, and what he has heard from the bosses |
| [`src/scene/DateTitle.cpp`](../src/scene/DateTitle.cpp) | The date on a black screen when a day begins |
| [`src/scene/LetterPuzzle.cpp`](../src/scene/LetterPuzzle.cpp) | The puzzle of the hidden letters in the pause menu |
| [`src/scene/SplashScreen.cpp`](../src/scene/SplashScreen.cpp) | The logos of the publisher and the studio when the program starts |
| [`src/scene/FrontEnd.cpp`](../src/scene/FrontEnd.cpp) | The way through the logos, the title, the chapter list and the exit credits |
| [`src/scene/TitleScreen.cpp`](../src/scene/TitleScreen.cpp), [`ChapterScreen.cpp`](../src/scene/ChapterScreen.cpp), [`CreditsScreen.cpp`](../src/scene/CreditsScreen.cpp) | The three pages of the front end |
| [`src/scene/Settings.cpp`](../src/scene/Settings.cpp), [`ControlsScreen.cpp`](../src/scene/ControlsScreen.cpp) | Volume and keys, and the page that changes the keys |
| [`src/scene/PauseMenu.cpp`](../src/scene/PauseMenu.cpp) | Pause menu over the frozen game |
| [`src/scene/WornMask.cpp`](../src/scene/WornMask.cpp) | Choosing and pulling on a mask, and what it changes in the game |
| [`src/scene/MaskMenu.cpp`](../src/scene/MaskMenu.cpp) | Mask selection at the start of the mission |
| [`src/scene/Scene.hpp`](../src/scene/Scene.hpp) | The questions that every scene of a room answers, such as the van: its turn in the step, its pictures, its music, and what it takes from the player |
| [`src/scene/SceneHold.hpp`](../src/scene/SceneHold.hpp) | What a scene takes from the player, from his view and from the picture: every scene sets its part beside its own code |
| [`src/scene/SessionView.cpp`](../src/scene/SessionView.cpp) | Motion between two simulation steps for drawing |
| [`src/scene/GameLoop.cpp`](../src/scene/GameLoop.cpp) | The main loop without the system: the menus, the pause, the 60 Hz steps, and what to show and to play |
| [`src/scene/GameRun.cpp`](../src/scene/GameRun.cpp) | Floor transitions, persistent room snapshots, retry, and the luck of each session |
| [`src/scene/Results.cpp`](../src/scene/Results.cpp) | Combat awards, combo timing, bonus totals, and grade thresholds |
| [`src/scene/ResultsPresentation.cpp`](../src/scene/ResultsPresentation.cpp) | Animated score, detailed results, and mask and weapon reveal screens |
| [`src/scene/Car.cpp`](../src/scene/Car.cpp) | Contact-triggered boarding, car animation, and departure motion |
| [`src/scene/Subway.cpp`](../src/scene/Subway.cpp) | Train arrival timing, door frames, enemy spawns, and completion gate |
| [`src/scene/Briefcase.cpp`](../src/scene/Briefcase.cpp) | Briefcase motion, contact pickup, and floor sprites |
| [`src/scene/Alley.cpp`](../src/scene/Alley.cpp) | Dumpster interaction, lid and marker sprites, hobo spawn, and the sickness after the fight |
| [`src/scene/Player.hpp`](../src/scene/Player.hpp) | The state of the player himself |
| [`src/scene/PlayerMovement.cpp`](../src/scene/PlayerMovement.cpp) | How the player walks, and what stands in his way |
| [`src/scene/PlayerView.cpp`](../src/scene/PlayerView.cpp) | The camera, the crosshair and the locked aim |
| [`src/scene/PlayerCombat.cpp`](../src/scene/PlayerCombat.cpp) | The hands of the player: attacks, weapons and hidden things |
| [`src/scene/PlayerExecution.cpp`](../src/scene/PlayerExecution.cpp) | Finishing somebody who lies on the floor |
| [`src/scene/PlayerDeath.cpp`](../src/scene/PlayerDeath.cpp) | How the player is hit and dies |
| [`src/scene/PlayerDraws.cpp`](../src/scene/PlayerDraws.cpp) | The pose of the player in each moment, and how to draw it |
| [`src/scene/PlayerPose.cpp`](../src/scene/PlayerPose.cpp) | The parts of a pose, from which the scenes build their own |
| [`src/scene/SpriteDraws.cpp`](../src/scene/SpriteDraws.cpp) | What the scenes draw again and again: a figure with its shadow, and the last frame of an animation |
| [`src/scene/Door.cpp`](../src/scene/Door.cpp) | Door rotation, player contact, and furniture rebounds |
| [`src/scene/Enemy.cpp`](../src/scene/Enemy.cpp) | How the enemies behave: idle, melee, unarmed and knocked out, and what they hear |
| [`src/scene/EnemyRules.cpp`](../src/scene/EnemyRules.cpp) | What all enemies share: sight, movement, paths and the search for the player |
| [`src/scene/EnemySpawn.cpp`](../src/scene/EnemySpawn.cpp) | How every kind of enemy begins |
| [`src/scene/EnemySprites.cpp`](../src/scene/EnemySprites.cpp) | The picture of an enemy in each of his states |
| [`src/scene/EnemyDamage.cpp`](../src/scene/EnemyDamage.cpp) | The blows of the player, and how an enemy falls, dies and loses his weapon |
| [`src/scene/Bullets.cpp`](../src/scene/Bullets.cpp) | What every bullet hits on its way |
| [`src/scene/ThrownWeapons.cpp`](../src/scene/ThrownWeapons.cpp) | Weapons that fly through the room, and whom they hit |
| [`src/scene/Collision.cpp`](../src/scene/Collision.cpp) | Shared rotated collision shapes |
| [`src/scene/CollisionWorld.cpp`](../src/scene/CollisionWorld.cpp) | The obstacles of a room in a Box2D world, which finds what a body may touch. The exact tests of the game decide |
| [`src/scene/NavigationGrid.cpp`](../src/scene/NavigationGrid.cpp) | 16-pixel grid, A* routes, diagonal clearance, and path smoothing |
| [`src/scene/Gunman.cpp`](../src/scene/Gunman.cpp) | Enemies with guns: wandering, attack, aiming over furniture, ambushes |
| [`src/scene/Dog.cpp`](../src/scene/Dog.cpp) | Dogs: walking along the walls, attack and bite |
| [`src/scene/Gunfire.cpp`](../src/scene/Gunfire.cpp) | How each gun fires, for the player and for enemies |
| [`src/scene/Bomb.cpp`](../src/scene/Bomb.cpp) | The room with the bomb: the explosion, its flames and its smoke |
| [`src/scene/Hatch.cpp`](../src/scene/Hatch.cpp) | The manholes of Full House and of the janitors, and the climb through them |
| [`src/scene/Sewer.cpp`](../src/scene/Sewer.cpp) | The man in the secret sewer, who speaks and dies |
| [`src/scene/Biker.cpp`](../src/scene/Biker.cpp) | The fight with the biker |
| [`src/scene/Van.cpp`](../src/scene/Van.cpp) | The fight with the van at the end of Deadline |
| [`src/scene/ClubOwner.cpp`](../src/scene/ClubOwner.cpp) | The man in the office at the end of Vengeance |
| [`src/scene/Ritual.cpp`](../src/scene/Ritual.cpp) | The two men at the pentagram at the end of Highball |
| [`src/scene/Telephone.cpp`](../src/scene/Telephone.cpp) | The call on the last floor of Neighbors |
| [`src/scene/DanceFloor.cpp`](../src/scene/DanceFloor.cpp) | The dance floor of the club and the lights above it |
| [`src/scene/Delusion.cpp`](../src/scene/Delusion.cpp) | The third visit to the store, with the man who disappears |
| [`src/scene/Homecoming.cpp`](../src/scene/Homecoming.cpp) | The murderer in the apartment and the dream in the coma |
| [`src/scene/Hospital.cpp`](../src/scene/Hospital.cpp) | Trauma: the dizzy patient, the doctors and the policemen, the window, the keycard and the way out |
| [`src/scene/WalkHome.cpp`](../src/scene/WalkHome.cpp) | The walk home from the hospital |
| [`src/scene/MansionHall.cpp`](../src/scene/MansionHall.cpp), [`MansionBalcony.cpp`](../src/scene/MansionBalcony.cpp) | The fights and the scenes at the end of the story |
| [`src/scene/EndCredits.cpp`](../src/scene/EndCredits.cpp) | The credits at the end of the first story |
| [`src/scene/Rider.cpp`](../src/scene/Rider.cpp) | The biker as the player, his motorcycle, and the people whom he asks |
| [`src/scene/Bar.cpp`](../src/scene/Bar.cpp) | The bar where the story of the biker begins |
| [`src/scene/Hideout.cpp`](../src/scene/Hideout.cpp) | The man who hides in the last room of the restaurant |
| [`src/scene/PhoneRaid.cpp`](../src/scene/PhoneRaid.cpp) | The people of the telephone company in Prank Call, and the fight with the first player |
| [`src/scene/Rewind.cpp`](../src/scene/Rewind.cpp) | The date that runs back before his story |
| [`src/scene/Janitors.cpp`](../src/scene/Janitors.cpp) | The two janitors of Resolution, their computer, and what the biker does to them |
| [`src/scene/Interrogation.cpp`](../src/scene/Interrogation.cpp) | The talk with them, with questions to choose from |
| [`src/scene/LastRide.cpp`](../src/scene/LastRide.cpp) | The way home of the biker, with the names of the authors |
| [`src/scene/Raid.cpp`](../src/scene/Raid.cpp) | The police in Crackdown: the kicked door, the officers and the sniper |
| [`src/scene/Station.cpp`](../src/scene/Station.cpp) | The police station in Assault: the metal detectors, the cell and the files |
| [`src/scene/Chief.cpp`](../src/scene/Chief.cpp) | The chief of the police, who fights with two guns |
| [`src/scene/Wardrobe.cpp`](../src/scene/Wardrobe.cpp) | The morning after the hospital: the gown, the tape and the clothes |
| [`src/scene/Sauna.cpp`](../src/scene/Sauna.cpp) | The steam in the sauna |
| [`src/scene/Decoration.cpp`](../src/scene/Decoration.cpp) | Scenery that moves in place, such as fire, laundry and cameras |
| [`src/scene/Elevator.cpp`](../src/scene/Elevator.cpp) | The elevators of the hotel and of the office |
| [`src/scene/HotelStaff.cpp`](../src/scene/HotelStaff.cpp) | The waiters, the guests and the guards of the hotel |
| [`src/scene/Ledge.cpp`](../src/scene/Ledge.cpp) | The way over the ledge, the janitors and the fire axe |
| [`src/scene/Producer.cpp`](../src/scene/Producer.cpp) | The fight with the producer and the rescue of the girl |
| [`src/scene/Water.cpp`](../src/scene/Water.cpp) | Boiling water from the pot |
| [`src/scene/Chapter.cpp`](../src/scene/Chapter.cpp) | The names, first rooms, music, par scores and rewards of the chapters |
| [`src/scene/Ambush.cpp`](../src/scene/Ambush.cpp) | Killing an enemy on his feet, and one who crawls |
| [`src/scene/Dying.cpp`](../src/scene/Dying.cpp) | Bodies that still move |
| [`src/scene/Shield.cpp`](../src/scene/Shield.cpp) | An enemy as a human shield |
| [`src/scene/Trials.cpp`](../src/scene/Trials.cpp) | Repeatable setups for the inspector and the tests |
| [`src/scene/Rooms.hpp`](../src/scene/Rooms.hpp) | One table of all rooms: file, name, title, chapter, kind and music |
| [`src/scene/RoomId.cpp`](../src/scene/RoomId.cpp) | Finding a room by its file, number or name |
| [`shaders/`](../shaders) | Metal 4 shaders, one file per pass. [`ShaderTypes.h`](../shaders/ShaderTypes.h) has the layouts shared with C++ |
| [`src/scene/ViewFit.hpp`](../src/scene/ViewFit.hpp) | How a window of any shape shows a scene |
| [`src/audio/`](../src/audio) | The sounds and the streamed music, mixed by `AVAudioEngine` |
| [`src/render/RoomRenderer.mm`](../src/render/RoomRenderer.mm) | A room in layers, with everybody in it and the interface |
| [`src/render/SceneRenderer.mm`](../src/render/SceneRenderer.mm) | A whole scene that is new in every frame, such as the menus and the results |
| [`src/render/DarknessRenderer.mm`](../src/render/DarknessRenderer.mm), [`DizzinessRenderer.mm`](../src/render/DizzinessRenderer.mm), [`PauseRenderer.mm`](../src/render/PauseRenderer.mm), [`TrailRenderer.mm`](../src/render/TrailRenderer.mm), [`ScanlineRenderer.mm`](../src/render/ScanlineRenderer.mm) | One effect each: dark rooms, the view of a dizzy player, the frozen game behind the pause menu, a picture that is drawn into itself, and the lines of an old screen |
| [`src/render/StaticScene.mm`](../src/render/StaticScene.mm) | A scene in a texture: the scenery of a room, and the PNG files |
| [`src/render/SpriteQuads.mm`](../src/render/SpriteQuads.mm) | The vertices of a sprite. All renderers use them |
| [`src/render/`](../src/render) | The atlas, the pipelines, the buffers of the frames in flight, and the profile |
| [`src/render/MetalView.mm`](../src/render/MetalView.mm) | Draws every frame of the game into the layer of the window |
| [`src/app/Game.mm`](../src/app/Game.mm) | Connects the game to the window, the renderer, the speakers and the saved files |
| [`src/app/GameWindow.hpp`](../src/app/GameWindow.hpp) | The window, the input and the refreshes of the display, which each system implements |
| [`src/macos/GameWindow.mm`](../src/macos/GameWindow.mm) | The window on macOS: full screen, the cursor and the mouse |
| [`src/macos/DisplayLink.mm`](../src/macos/DisplayLink.mm) | Display refresh notifications |
| [`src/macos/AboutWindow.mm`](../src/macos/AboutWindow.mm) | The About window behind the app menu, with the version and the number and the day of the build |
| [`src/macos/BugReport.mm`](../src/macos/BugReport.mm) | **Report a Bug…** in the app menu. It opens [the form of a new issue](../.github/ISSUE_TEMPLATE/bug_report.yml) on GitHub with the version, the system and the Mac filled in |
| [`src/macos/Updates.mm`](../src/macos/Updates.mm) | Sparkle: the check for updates, its menu item, and the window of a found update, which waits for a menu |
| [`src/ios/GameWindow.mm`](../src/ios/GameWindow.mm) | The window on iPadOS: the whole screen, the display link and the background |
| [`src/app/TouchControls.cpp`](../src/app/TouchControls.cpp) | The sticks and the buttons of the touch screen: what each finger does, and their pictures |
| [`src/app/HeldKeys.cpp`](../src/app/HeldKeys.cpp) | Walking and the further look from the keys that are down |
| [`src/storage/Storage.cpp`](../src/storage/Storage.cpp) | The saved settings and the saved progress, as JSON files |
| [`src/storage/OldProfile.mm`](../src/storage/OldProfile.mm) | Copies the profile of earlier versions out of the defaults of macOS |
| [`src/inspector/Inspector.mm`](../src/inspector/Inspector.mm) | Dear ImGui inspection, paths and collision outlines, and repeatable door, AI, combat, stair, briefcase, train, car, and alley scenarios |
| [`resources/`](../resources/README.md) | JSON, images, sounds and music of the game, the schemas, and the programs that bake the music and pack the app bundle |
| [`scripts/compare_simulation.py`](../scripts/compare_simulation.py) | Checks that the game plays the same after a change of the code |
| [`scripts/import_gmx.py`](../scripts/import_gmx.py) | Copies resources of the original game into `resources/` |
| [`scripts/join_includes.py`](../scripts/join_includes.py) | Removes the empty lines between the includes, and between `#pragma once` and the first one |
| [`scripts/check_update.py`](../scripts/check_update.py) | Lets a copy of the macOS app update itself through Sparkle, without GitHub |
| [`scripts/make_release.sh`](../scripts/make_release.sh) | Packs the macOS app for a release and writes the appcast of Sparkle, see [Releases](building.md#releases) |
| [`tests/`](../tests) | One file per area: doors, enemies, navigation, player combat, rooms, briefcase, subway, alley, and results. [`TestSupport.hpp`](../tests/TestSupport.hpp) has the shared fixture |
