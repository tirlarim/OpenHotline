# OpenHotline

OpenHotline is a native macOS and iPadOS port of Hotline Miami. The [checklist](metro-features-todo.md) tracks the remaining work. [The architecture](docs/architecture.md) explains how the code is put together and how to add a scene.

## Build the macOS target

Use Apple Silicon, macOS 26 or later, Xcode with its Metal Toolchain component, CMake 4.4 or later, and Ninja. The vcpkg preset also needs `VCPKG_ROOT` and access to the repositories listed in `.gitmodules` and `vcpkg-configuration.json`. CMake downloads the pinned SDL3, GLM, and Dear ImGui releases on the first configure.

```sh
git submodule update --init --recursive
./scripts/build.sh release-arm64-apple
ctest --test-dir cmake-build-release-arm64-apple --output-on-failure
```

The Git checkout includes the images, sounds and music in [`resources/`](resources/README.md). Use the [GMX importer](resources/README.md#import-from-the-original-game) to add resources from the original GameMaker project.

The build writes `cmake-build-release-arm64-apple/OpenHotline.app` with everything that the game needs in `Contents/Resources/Game`. The app loads these files regardless of its working directory.

All images go into one atlas, `atlas.ktx2`: a lossless KTX2 array texture with pages of 1024 × 1024 pixels. The packer leaves out the transparent edges and keeps equal pictures once, so more than 5000 images fit into 12 pages. The images stay RGBA8, because pixel art shows the errors of block compression such as ASTC or BC7.

CTest discovers the GoogleTest cases in [`tests/`](tests), checks the command-line help and the importer, and captures a frame offscreen. CMake fetches GoogleTest only with `BUILD_TESTING` enabled. The tests play the packed rooms and skip them if the images and sounds are absent.

## Build the iPad target

The iPad needs Metal 4, which means an M1 or newer chip, and iPadOS 26 or later. Xcode signs the app: sign in to Xcode with an Apple account once. The iPad app takes the packed images, sounds and music from the macOS build, so build that first:

```sh
./scripts/build.sh release-arm64-apple
./scripts/build.sh release-arm64-ipados
xcrun devicectl device install app --device <name or UDID> cmake-build-release-arm64-ipados/Release-iphoneos/OpenHotline.app
```

The preset uses the Xcode generator, because Xcode creates the certificate and the profile and registers a connected iPad. The team comes from the account that Xcode last used, or from `OPENHOTLINE_DEVELOPMENT_TEAM`. A free account signs an app for seven days, and the iPad starts it only after **Settings → General → VPN & Device Management** trusts the developer. [`build.sh`](scripts/build.sh) configures the iPad build before each build, because Xcode would configure it again in an environment where vcpkg cannot build the tools for the Mac.

The iPad plays with the touch screen, a keyboard, a mouse or a trackpad. A key or the mouse hides the controls of the screen until the next touch. The game stops in the pause menu when it goes into the background.

### Touch controls

Two thumbs play the game, one in each lower corner.

| Finger | What it does |
| --- | --- |
| Anywhere on the left | Walks. The stick begins under the finger and stays there |
| The large button on the right, with the weapon in your hands | Attacks the nearest enemy in sight. The crosshair lies on him. Pull the finger away from where it landed to aim by hand. Where it does something else, it lights up and shows what: a hand takes, an arrow into a box puts away, a receiver answers the telephone, a bubble speaks, a door opens and a finger uses a machine |
| The button with the hand or the thrown weapon | Takes the weapon at your feet, or throws the one in your hands. Pull to aim the throw. Rest the finger to drop the weapon. It also lights up for the briefcase, a letter or a mask in reach |
| The button with the skull | Finishes an enemy on the floor. It lights up when you stand over one |
| Anywhere else | Turns the player without an attack. Pull to the rim of the stick to look further |
| A tap on an enemy | Locks the aim on him. Tap him again to let him go |
| The button in the top left corner | Pauses, and leads back in the menus. In a room it is a faint shape that shows itself for three seconds after a touch |

Fists and blunt weapons hit when the finger lands. A gun is loud and brings the other enemies, so it fires only when the finger leaves the button: aim first, then let go. Bring the finger back to the middle to keep the shot. **Options → Gun fires** changes this to a gun that fires as soon as the finger lands. A gun that answers a telephone or opens a door does so as the finger lands and does not fire. The rounds stand below the buttons, in the corner where the original shows them on the left: the left thumb would cover them there.

After a death, a tap anywhere tries again. The menus have no stick: a tap on a line chooses it, and a finger that slides away before it leaves changes its mind. The list of chapters, the pages of the controls and the volume have an arrow on each side, which turns the page or changes the value while the finger rests on it. A tap beside the arrows opens a chapter. Talks and cut scenes show nothing but the pause, and the buttons of a fight come back half a second after them, so they do not flash between two lines. In a talk a finger points and clicks like the mouse, and a tap on a mask chooses it, and a second tap puts it on. A mouse click on a line of a menu chooses it on the Mac too.

The pictures of the buttons are the only sprites that do not come from the original game. [`scripts/draw_touch_controls.py`](scripts/draw_touch_controls.py) draws them.

After a change that must not change the game, such as a refactoring, compare it with an earlier commit:

```sh
./scripts/compare_simulation.py HEAD
```

The script builds that commit beside the working tree, plays all tests in both versions, and names the first step that differs. It takes about a minute, and a few more the first time. It does not see the full-screen scenes and the menus.

## Edit rooms and sprites

The rooms are JSON files in [`resources/rooms/`](resources/rooms/README.md). Edit one and rebuild:

```sh
./scripts/build.sh release-arm64-apple
```

CMake bakes the JSON into FlatBuffers. At runtime the loader verifies them and reads the fields directly, so the game parses no text. The sprites, objects, fonts, sounds and [words](resources/README.md#words) have [JSON files](resources/README.md) too.

## Walk through The Metro

The app shows the logos of Devolver Digital and Dennaton Games and then opens the title screen. **Enter**, **Space**, **Esc** or **LMB** skips a logo. The way back from a game to the title has no logos. Choose with **W** and **S** or the arrow keys and confirm with **Enter**, **Space** or **LMB**.

- **Start game** begins with the tutorial. The title of the first part, the dream, the apartment and The Metro follow.
- **Continue** lists the chapters. Turn the pages with **A** and **D**. The first confirmation shows the best score, the grade, the mask and the letter of a chapter, and the second one starts it. **A** and **D** choose there whether the chapter starts with its story: the dream before The Metro, Tension and Push It, the murder before Trauma, the bar before Safehouse, or the morning before the other chapters. A chapter opens when the one before it is cleared. Highball and Exposed, the two bonus chapters at the end of the list, open together with Showdown and start at once.
- **Options** has the volume, the language and the controls. The game speaks English and Russian, and begins with the first of them in the language settings of macOS. Hold **A** or **D** to change the volume of the music or the sounds. The game falls silent while you use another app, unless **Sound in background** is on. As in the original, a boss repeats what he says before his fight after each death of the player. Turn **Less talk** on, and the player hears it only once in a chapter. After that, less than half a second of noise takes its place, as if somebody had rewound a tape. What a boss says between two fights or after the last one always stays, so the player can catch his breath. The controls have a page for each action. Press **Enter** on the pages for walking, finishing, looking, locking and restarting, then press the new keys. A key that is already in use changes places with the old one, and **Esc** cancels. The arrow keys, **Esc**, **Enter** and the mouse buttons stay as they are. Hints in the game name the new keys, and the app remembers everything.
- **Exit game** plays the credits of the musicians and closes the app. Any key skips them. Closing the window quits at once.

With `--room ROOM` the app skips the logos and the title and starts in that room. `ROOM` is a number such as `7`, a name such as `alley`, or a level such as `no-talk`. `--help` lists them all. `--language ru` chooses the language for this run.

`--skip-boss-talk` and `--repeat-boss-talk` turn the line **Less talk** of the options on and off. The game remembers the choice.

The Metro starts at the station entrance. Walk with **WASD** or the **arrow keys**, aim with the **mouse**, and hold **Shift** to look further. Defeat the enemies on the current floor to reveal the stair arrow. Idle and knocked-out enemies count until defeated. Walk into the open stairway to change floors.

Walk into an ordinary door to push it open. Locked doors on the lower floor and in the alley block movement. Door angles and swing speeds persist when leaving and returning to a room.

Enemies patrol or stay at their posts, detect and pursue the player, navigate around walls and lockers using the 16-pixel grid, search after losing sight, and return to their posts. Armed melee enemies attack with the matching GMX animation and collision mask. A successful hit kills the player. Press **R** to retry from the room entry or current inspector trial.

A fast player-driven door swing can knock an enemy out and dislodge its weapon. The enemy recovers after its timer and can retrieve a settled weapon. Punch with **left mouse button** to knock out an enemy. With a club, pipe, bat or knife equipped, the same input swings the weapon and can kill. Hold the button to attack again after the cooldown. Attacks require a forward hit and a clear path to the target.

Lethal hits spill blood and shake the camera. Stains and pools stay on the floor when you return to it. The player wears the rooster mask of Richard and loses it on death. Effects only change the picture and never the outcome of a fight.

Press the **scroll wheel** or **E** with the crosshair over an enemy to lock on to him. The crosshair turns red and stays on him, and the player keeps aiming there while he moves. Press again to release. The lock ends when the enemy falls. The briefcase carrier and the hobo cannot be locked.

Press **Space** near a knocked-out enemy to begin an execution. With fists or a blunt weapon, click the left mouse button again between strikes until the execution finishes. With a knife, the execution completes automatically. Space also kills an enemy on his feet right in front of you, from any side. Your weapon falls to the floor, because it takes both hands. Now and then somebody crawls away after a blow. He is out of the fight, and **Space** beside him ends it.

Tap **right mouse button** to pick up a settled weapon within 32 world pixels. If you are holding a weapon, a tap throws it toward the cursor and picks up another nearby weapon if available. Hold the right button for 20 simulation steps (about one third of a second) to drop the held weapon to the side. Fast blunt throws knock out enemies. A knife throw can kill or knock out. Held weapons, enemy corpses, and dropped weapons persist through stair travel. The scripted mission encounters and mission progression are covered by the [remaining P0 tasks](metro-features-todo.md).

The downstairs carrier drops a briefcase when defeated. Get close enough to touch it and press **RMB**. Picking up the case drops your weapon and switches to the carrying animation. Walk up the stairs with the case. **LMB** still swings the briefcase while carrying it.

On returning with the briefcase, the left train appears at the platform. The camera pans to the train and pauses player input during the arrival. Two doors open, release one fighter each, then close. Defeat both fighters to unlock the car. Walk toward it at the south end of the station. The door opens as you approach and boarding starts on contact. The car lights turn on, it pulls away, and the scene fades to the alley. The player arrives at the alley entrance with the briefcase.

### Tutorial and dream

In the tutorial a man explains the game. Read his words with **LMB**, **Space** or **Enter**, or hold **RMB** to skip them. Kill one person with your fists, the second with the bat from the red room, and the third with the shotgun from the blue one. A colored light and an arrow show the next goal. The shotgun breaks the window to the yellow room, and the bottom of the view shows its rounds.

In the dream, walk up through the door and listen to the three masks. Hold **RMB** to wake up at once. Both rooms are dark except around people and under the spotlights. **R** starts the room again.

### Apartment

The player wakes up at home on April 3rd, 1989. Walk to the answering machine in the living room on the left, face it, and press **LMB**, **RMB** or **Space** to hear the message. Then leave through the front door. A package lies in the corridor. The first press opens it, and the second one takes the mask and the letter with the order. Go down the stairs, leave the house and walk into the car. It stays shut until the player has read the letter. The title of the chapter follows, and The Metro starts.

### Store

A click on the last page of the results opens the store. Walk up to the counter and press **LMB**, **RMB** or **Space** to talk to the clerk. After that he gives the beer on the left shelf away, and the same buttons take it. The car outside is open at any time. It drives home through the city, and the second chapter begins.

### No Talk

The second chapter starts at home on April 8th, 1989. A newsletter lies on the kitchen table. The message on the answering machine is the order, and the car stays shut until the player has heard it. Drive to the building on East 7th Street.

Choose a mask, go up the stairs, kill everybody and return to the car. The enemies here have rifles and shotguns. One bullet kills the player every other time, and two always do. Guards who hear a shot come to look, so a quiet weapon attracts fewer of them. Take any gun from the floor with **RMB** and hold **LMB** to fire. Furniture stops people but not bullets. A car stops bullets and thrown weapons too. With a loaded double-barrelled shotgun, **Space** lifts a knocked-out enemy as a shield. He stops bullets from the front, but the player walks and turns slowly, and two hits make the body too heavy to move. **RMB** breaks his neck and lets him go. A letter lies in the kitchen.

The results count for the profile like those of The Metro, with a record of their own. A good one unlocks the mask of Tony. A click on the last page leads to the pizza shop. Talk to the man behind the counter, take the pizza, and drive home to the third chapter.

### Overdose

The third chapter starts at home on April 16th, 1989. Two newspaper cuttings lie on the kitchen counter and on the living room table. Again the message on the answering machine opens the car. Drive to North West 184th Street.

The front door closes behind the player until everybody in the building is dead. Two stairways lead to the upper floor. The yellow walls there are thin: they stop people and thrown weapons, but bullets go through them. Whoever sees the victim comes for the player. Broken windows still block the way. The silenced pistol calls nobody, and it holds a human shield like the double-barrelled shotgun. A pot of boiling water steams in the kitchen. **LMB** pours it over whoever is in front of the player, **Space** over the face of somebody on the floor, and the empty pot is a blunt weapon. A dead man in the living room wears a mask. Face him and tap **RMB** to take it. The letter lies in the bathroom.

A good result unlocks the mask of Aubrey. The video store follows. Talk to the clerk, take the film from his desk, and drive home to the fourth chapter.

### Decadence

The fourth chapter starts at home on April 25th, 1989. A newspaper cutting lies on the kitchen counter, and the message on the phone opens the car. Drive to South West 53rd Place.

Kill everybody on both floors of the villa. A billiard cue lies on the table upstairs. It breaks on the first enemy, the splinter stays in the next one, and each half has its own execution. The letter lies upstairs as well.

On the way back the front door is locked, and the producer waits downstairs. He takes every weapon out of the hands of a player who swings it, and his fists kill. A single bullet only makes him laugh, but a load of shot knocks him down. Arrows show the shotguns. After the second load the player can walk up to him on the floor and finish him, and after the third one he does not get up any more. **R** repeats only this fight. Then talk to the girl, take her in your arms with **RMB**, and carry her to the car.

A good result unlocks the mask of Don Juan. The bar follows. Talk to the barkeeper, wait for the drink, and drive home to the second part of the game.

### Tension

The fifth chapter opens part two. After its title the three masks of the first dream ask four questions, and the player wakes up on May 5th, 1989. A newspaper cutting lies on the living room table, and the message on the phone opens the car. Drive to North East 24th Street.

A dog walks along the walls of the lower floor. It is faster than the player, hears shots, and kills with one bite. Fists, doors and thrown weapons do not hurt it, so use a weapon or a gun.

Upstairs two doors lead to a room with a bomb, and the first move of either one sets it off. Shoot at a door from a distance: the blast comes out of the doorways and kills whoever stands in front of them. The letter lies in this room. Behind it two men with rifles kneel behind barricades. They rise as soon as they see the player, and only a bullet kills them.

A good result unlocks the mask of Graham. The store follows. Most of the time three men threaten a fourth one in front of it. Talk to the clerk, take the bag from the shelf on the right, and drive home to the sixth chapter.

### Full House

The sixth chapter starts at home on May 11th, 1989. The girl is sick in the bathroom. A newspaper cutting lies on the kitchen counter, and the message on the phone opens the car. Drive to South West 104th Street.

Two dogs and many guards wait in the house. A crowbar lies on the red carpet, and a pan in the kitchen upstairs. Both are blunt weapons. The letter lies in the kitchen on the lower floor. The stairs are at the upper end of the long corridor: go up the steps and turn left. STAGE CLEAR on the screen tells that they are open.

The crowbar also opens a secret. When everybody is dead, leave through the front door with it and walk around the house. Behind the kitchen is a manhole: push against it from the right. A man dies in the sewer below, and a mask lies behind him. The ladder leads back after he has spoken. This works only once in a mission.

A good result unlocks the mask of Dennis. The pizza shop follows. Talk to the cook, take the pizza, and drive home to the seventh chapter.

### Clean Hit

The seventh chapter starts at home on May 13th, 1989. A newspaper cutting lies on the kitchen shelf, and the message on the phone opens the car. A janitor cleans the hall. He only looks at the player. Drive to the hotel at North West 151st Place.

Four guns lie on the table in the office on the right. The waiters in the restaurant carry wine and food, but each of them hides an uzi. Two guests sit at the tables and give up when they see the player. Only bullets kill the waiters and the guests. When everybody is dead, step into an elevator and wait until its door closes.

More guards wait in front of the suite and inside, and the last guest sits on the toilet. The letter lies in the suite behind the plants on the right. The suite has two secrets:

- An arrow points to a window in the room on the right. Click next to it: the player drops his weapon, climbs out, and walks along the ledge to the balcony with an MP5. Press down to go there.
- A fire axe hangs in a red case in the corridor. Touch the case and take the axe. It also kills the guest on the toilet.

A good result unlocks the mask of George. The video store follows. Talk to the clerk, take the film from the shelf at the door, and drive home to the eighth chapter.

### Neighbors

The eighth chapter starts at home on May 23rd, 1989. The girl sits on the couch. A newspaper cutting lies on the lower bed, and the message on the phone opens the car. Drive to South East 122nd Street.

The house has four floors. Kill everybody on a floor, and the stairs to the next one open. A red arrow shows the way, and a gray one leads back. A brute walks on every floor: his fists kill, and only bullets stop him. The letter lies on the first floor, in the room to the left of the kitchen.

When everybody on the last floor is dead, the telephone in the bedroom rings after a while. Answer it with a click, go down to the car, and drive to the telephone company.

A biker waits in the office upstairs, and the doors close behind the player. Take a golf club from the bag on the left. The biker attacks with his cleaver and throws it now and then. When it sticks in a wall, he needs some time to pull it out: hit him then. After the second hit he crawls away. Walk up to him with the club to end it. A player who has lost his club finds another one in the bag.

A good result unlocks the mask of Ted. The bar follows. Talk to the barkeeper, take the drink, and drive home to the third part of the game.

### Push It

The ninth chapter opens part three. After its title the three masks of the dreams speak once more, and the player wakes up on May 27th, 1989. The girl sleeps in the other bed, and nothing lies around to read. The message on the phone opens the car. Drive to North East 165th Street.

The club has three floors. Kill everybody on all of them. The entrance comes first: two dogs run around there, and three guards stand on the dance floor. Run through the front door, and it knocks out the man behind it. He drops a bat. Then the stairs on the left lead up and the stairs on the right lead down to the basement. The order of these two floors does not matter. A red arrow leads to the floors where somebody is left, and a gray one to a floor that is clear. When the last one is clear, go back to the car.

The dance floors are half dark, and their lights flash quickly, as in the original. They only change the picture. A man with a bottle sits in a corner of the entrance and of the basement, and another one talks on the phone upstairs. They look harmless, but they draw a weapon as soon as they see the player. The club has two secrets:

- A dead man lies on the dance floor at the entrance and wears a mask. Stand on him and tap **RMB** to take it.
- The letter lies in the basement, in the upper right corner of the dance floor on the right.

A good result unlocks the mask of Rufus. The store follows, but this time a man with a destroyed face lies in front of the counter. Talk to the clerk and listen to the end. He knows nothing about it when you talk to him again. The car is open at any time.

### Crackdown

The tenth chapter starts at home on May 31st, 1989. The player is alone this morning. The message on the phone opens the car. Drive to North East 24th Street.

The house belongs to drug dealers. Kill everybody on the lower floor and go up the stairs on the right. The letter lies in the long corridor upstairs, right next to the locked door.

When ten enemies are left upstairs, a siren starts. When only three are left, the police come: an officer kicks the locked door in, the music changes, and the mission is done. Everybody who is still alive drops his weapon and gives up, except the dog. Now the player has to get out alive.

- Nobody can kill the police. A blow sends an officer to the floor for two to four seconds. A shot or a slammed door only makes him stumble.
- Nine officers search the upper floor. They see the player from any distance, so stay behind walls and closed doors.
- A sniper aims through the three windows of the lower corridor. His red beam kills at once. The wall between two windows is safe.
- The stairs open when the police are in the house. Four more officers wait on the lower floor, and their cars stand in front of it. Run to the car.
- **R** upstairs starts the whole floor again. **R** on the lower floor starts at the stairs, with the police in the house.

A good result unlocks the mask of Rami. The pizza shop follows. Somebody else stands behind the counter, and there is no pizza tonight. The player can talk to him or drive home at once.

### Hot & Heavy

The eleventh chapter starts at home on June 3rd, 1989. No papers lie there this morning, and the message on the phone opens the car. Drive to East 7th Street.

The sauna has four parts: the hall with the car, a left wing, a right wing, and the upper floor. Kill everybody in the hall, and red arrows show the ways to the other three. Choose any order. An arrow turns gray when nobody is left behind it, and the mission ends when all four parts are clear.

- A brute walks in the black karaoke room of the left wing. Only bullets stop him, so bring a gun.
- A dead man lies in the room at the top of the left wing. Stand on him and tap **RMB** to take the mask of Jake.
- The letter lies in the right wing, in the lower left room with a pool, at the wall below the deck chairs.
- Steam fills the hot rooms upstairs. The enemies see through it.

A good result unlocks the mask of Willem. The video store follows. The clerk is tied up, and a stranger sits in his place. Talk to him or leave him alone: he has nothing to give away. Walk back to the car and drive home.

### Deadline

The twelfth chapter starts at home on June 8th, 1989. The girl eats on the couch, and a dead man sits in the kitchen. He speaks to a player who comes near. The message on the phone opens the car. Drive to South East 24th Street.

The office has three floors. Kill everybody on a floor, step into the elevator at its lower end, and wait until the door closes. The elevator goes from the entrance to the second floor, then to the third one, and back to the entrance. The letter lies on the second floor, in the dark room with the projector.

On the way back to the car a van breaks through the front door and runs over whoever stands in its way, so stay out of the middle of the hall. It stops in front of the elevator. Two men get out, and after them three more. Until the first two are dead, the driver shoots at a player who runs back to the elevator. Two of the five are brutes, and the others bring shotguns. Every few seconds the driver throws a burning bottle at the player. Its fire kills everybody except the brutes, and it burns until the end of the fight. When nobody is left, the driver gets out without a weapon. Walk up to him to end it, and then go to the car. **R** repeats only this fight.

A good result unlocks the mask of Peter. The bar follows. A stranger behind the counter sends the player away, so there is no drink this time, and one of the two dead men at a table has something to say on the way out. The car drives home.

### Trauma

Part four begins with the thirteenth chapter, and nothing in it is like the others: no masks, no weapons, no points and no results. The player comes home from the bar. The girl lies dead in the bathroom, and a man with the mask of a rat sits on the couch. Walk up to him. He shoots the player, and there is no other try: **R** leads into a dream.

In the dream the player walks through the dark apartment, past his own body, and listens to the man on the couch for the last time. After that the doors open. The way leads past the stairs to a hospital bed behind the next door. Then the title of the chapter follows.

A doctor and a policeman talk at the bed on July 21st, 1989. When they are gone, the player wakes up and has to leave the hospital unseen. He walks slowly, and the longer he walks, the more the picture leans, glows and doubles. After about four seconds without a rest he gets a headache and cannot move for two seconds. Stand still now and then, and the picture calms down.

- The doctors walk along the walls and see only what is in front of them. The two policemen read newspapers. They look up every few seconds, and they hear everybody who comes close.
- Whoever is seen hears a few words and starts again from the last moment that the game remembers: the bed, the lower ward, or the keycard.
- A policeman sits behind the door of the ward. The red arrow shows another way out: click at the window, go down along the wall to the open window, and click again.
- The keycard lies in the office with the arrow. Click to take it. It opens the locked door across the corridor, so the player can go through the rooms of the staff instead of the long corridor.
- The letter lies in the toilet near the elevator. The elevator is at the right end of the corridor.

On the lower floor the glass doors on the left side lead out. The player walks home with heavy eyelids, and the fourteenth chapter begins.

### Assault

The fourteenth chapter starts on July 22nd, 1989. The player comes home from the hospital in a gown and walks into the hall by himself. Nobody has called. Go up the stairs, walk against the yellow tape of the police until it tears, and go to the bathroom. Click at the laundry basket, and then at the jacket that falls out of it. In his own clothes the player knows where to go. Walk back down and drive to West 25th Street.

The police station has three floors. Kill everybody on a floor, step into the elevator, and wait until the door closes. The elevator goes up floor by floor, and from the third floor it goes back to the entrance. The letter lies in the washroom of the first floor, beside the toilet.

- The police carry rifles, shotguns and night sticks. They can be knocked out and finished on the floor. Nobody gets behind them to cut a throat, and they are no use as a shield.
- The black gates are metal detectors. A gun, a knife or a drill sets off an alarm, and the closest officers come to look. Bare hands, a bat, a billiard cue and a night stick pass.
- An inspector in a brown coat kills with an electric shocker. Blows and slammed doors do nothing to him, so bring a gun. Three of them are on the second floor.
- On the third floor the chief speaks to his men before the elevator opens. He has a gun in each hand, and his office has no door: shoot through the windows. It takes about seven bullets.
- The mask of Richter lies in the laboratory at the top of the third floor, on the right end of the table with the files.

When everybody is dead, take the keys from the table in the upper left room of the third floor. Walk up to the cell at the right side and click to unlock its door. The murderer of the girl sits inside. He talks when the player comes in, and he tells what he knows only after a blow or a shot. Then the files on the table of the laboratory get an arrow. Step on the man on the floor to kill him, or leave him there. Take the files with a click, and the mission is done. The elevator goes back to the entrance and the car. **R** starts the floor again.

A good result unlocks the mask of Zack. Nobody waits in a shop any more, so the next chapter follows the results at once.

### Vengeance

The fifteenth chapter starts at home on July 23rd, 1989. The girl is dead, the flat is in ruins, and nobody calls any more. The files of the police lie on the floor of the living room. Step on them and press **LMB**, **RMB** or **Space** to read them. They name a club on South 86th Street and open the car.

The club of the mafia has three floors, one above the other. Two men wait at the entrance. A monster truck stands in the middle of the second floor, and the third one has a stage, two bars and two rows of modern art. Each of the two upper floors has a brute, and only bullets stop him. The letter lies in the washroom on the third floor.

Nothing on the screen tells that the third floor is clear, as in the original. Go to the double door between the two white panthers. It opens when nobody is left, and the man who runs the club waits behind it. He speaks, falls to the floor and begs. Walk up to him to end it. He waits as long as the player likes, but the stairs stay closed until he is dead. Then go back to the car.

A good result unlocks the mask of Oscar. No shop follows. The title of the last chapter comes right after the results.

### Showdown

The final chapter has no morning. Its title follows the results of the chapter before it, and the game does not tell the street or the date. The player chooses a mask next to the wreck of his car. Two brutes and a man with a double-barrelled shotgun guard the entrance of the mansion. The letter lies in the left room. Only bullets stop the brutes, and the shotgun has two shells. **R** starts again if they are gone. Kill everybody and walk up the stairs.

The boss of the mafia sits behind a desk in the hall. The player walks up to him without his weapon, and the doors close. From here on **R** starts the fights in this hall again, with everything that the boss says. A line in **Options** spares the player the repeats. Arrows show everything that the player needs:

- Two panthers attack, one after the other. Take the trophy from the cabinet on the right side. Only blows with it hurt them. The first blow makes a panther angry. Step back, because it strikes after a moment, and then hit it again. Stay away from the desk, or the bodyguard throws a knife.
- The bodyguard runs at the player with a sword. Wait for her in the open with the trophy in your hands, and throw it at her. Nobody can hide from her knives. When she is on the floor, walk up to her, and again when she crawls away. Then click until she is dead.
- The boss gets up with two submachine guns. Three small knives lie around the bodyguard. Each knife that hits him while he shoots or reloads costs him one hand. He turns slowly, so stand beside the desk. A knife that misses can be picked up again.

The lock works on the panthers, the bodyguard and the boss. A weapon that falls into the pool drifts back to its edge. When the boss has lost, the telephone on his desk rings. Answer it with a click. Then take his revolver, and step into the elevator in the upper left corner.

An old man waits upstairs in front of his balcony. Walk into his room and listen. The rest happens without the player: a shot, a walk to the railing, a cigarette, and a photograph that flies away. The credits follow. **Esc** ends them, and so does a click when the whole list has passed. Then the story of the biker begins. The list of chapters shows no points and no mask for this chapter. In every room of it, the inspector has buttons for the bodyguard, the boss and the old man.

### Safehouse

The fifth part tells the story of the biker, two months earlier. A tape runs back from July 23rd to May 13th, 1989, and then he stands in a bar and shakes the man who brought him into all this. Click through their words, leave through the door at the bottom, and walk into the motorcycle.

The biker plays by his own rules:

- He runs faster and never lets go of his cleaver. **LMB** kills at once, but not a brute.
- **RMB** throws one of his three knives. They kill too, but fly past dogs. A knife that hits somebody is gone. Walk over the others to have them back.
- He takes no other weapons and no hostages. **Space** finishes somebody on the floor in one of three ways. One of them waits for clicks.
- He wears a helmet, so there is no choice of mask and no power.

The restaurant has one floor with ten people. When they are dead, the door of the room in the lower right corner opens. Somebody hides there. Walk up to him, listen, and go back to the motorcycle. A mask lies in the kitchen. Touch it with **RMB**.

A good result unlocks the mask of Rick. The biker finds no letters.

### Fun & Games

The chapter starts in the flat of the biker on May 16th, 1989. Stand behind the desk with the telephone in the living room and press **LMB** or **RMB** to hear the message. The newsletter lies on the glass table. Go down the stairs and out to the motorcycle. He puts on his helmet there.

The arcade has two floors in all colors. Kill everybody below, take the stairs at the top, kill everybody there, and ride away. A good result unlocks the mask of Brandon.

### Prank Call

A week later, on May 23rd, somebody is in the bathroom of the biker, and Jane has left a message. Listen to it as before, go down and ride away.

The way leads to the telephone company from [Neighbors](#neighbors), but this time the biker comes first. Nobody here fights. The people turn to him, back away, and die of one blow or one knife. They bring no points, and you can leave them alone. Take one of the elevators on the first floor, walk around the corridor, and go through the doors at the top into the big office.

The executive begs for his life when you come near. The computer is yours when he is dead: stand behind the desk below the red arrow and press **LMB** or **RMB**. The elevators wait until the end of this visit.

Then the first player comes in. Both chapters tell of the same meeting, and each one has its own end. The biker warns him, the doors close, and he runs to the golf bag for a club. He kills with one blow, but one blow of the cleaver or one knife brings him to his knees. Walk into him to finish him. **R** goes back to the moment when he comes in.

Go down again and out to the motorcycle. This chapter has no points, no results, no mask and no letter. The last chapter of the biker follows at once.

### Resolution

This is the end of the story of the biker. It starts in his flat on May 24th, 1989. Hear the message, go down the stairs, put on the helmet and ride to North 87th Place. The chapter has no enemies, no points and no letter.

A janitor cleans the hall of the house. He sees the biker, smiles and runs away. He leaves through the door on the left, which leads to a workroom. A computer stands at the lower wall there. Step up to it and press **LMB**, **RMB** or **Space**. It asks for a password. A manhole lies in the room below. Walk into it from the right side.

Two janitors wait in the sewer. Walk up to them, and they talk. What they say depends on the password:

- Without it, the biker asks five questions. Choose each of them with the mouse, or with **W** and **S** and **Space**.
- With it, they tell him who they are and what they want. The password is the secret sentence of the [puzzle](#pause). Find the sixteen letters in the chapters of the first player and solve it. Then come back here and use the computer before you climb down. If the biker has tried it before, it lets him try again.

Hold **RMB** to skip an answer. After the talk the biker has his cleaver again, and it is up to you what happens to the two. A mask lies on the table behind them. Touch it with **RMB**. Then climb up the ladder and ride away.

The names of the authors roll below the road. **Esc** ends the ride, and so does a click when the last line stands still. Each of the two ends has a mask of its own: Louie, or Nigel for whoever knew the password. The title screen follows.

### Highball

A bonus chapter with the first player and his masks. It belongs to no day of the story, so it opens in the list of chapters together with Showdown. It starts with its title and a choice of mask.

The whole mission happens on one large floor: a bowling alley with a bar, an arcade, a stage, two karaoke rooms and toilets. Eighteen people are there. The front doors are to the left of the car, behind the corner of the wall. The lanes have no walls at their left side, so the player can walk on them. The curtains and the bar are in the way, but bullets fly over the bar.

Two men chant at a pentagram in the middle, behind a door that never opens. When everybody else is dead and the banner is gone, the view goes to them and they talk. Click through their words. The car waits until they are done. If the player holds a hostage, they wait until he lets go of him.

Walk into the car to end the chapter. There are no results, no reward and no hidden letter. The title screen follows.

### Exposed

This special chapter belongs to no story. It opens together with Showdown, at the end of the list of chapters, and starts at once with its title. The first player is back with his masks. He stands at a games fair, next to his car.

The fair is one wide hall with 17 people, stands full of screens, and a hundred pieces of fence. Nobody climbs over a fence, but everybody sees and shoots over it. A yellow line on the floor marks the way into a stand. The stands with the screens stop bullets.

Five weapons lie around, and so do a few people from the other chapters. Three of the dead still have their masks: Carl between the first stands, Earl at the arcade machines, and Jake beside the logo of the fair. Whoever does not have them yet can take them here with **RMB**.

When everybody is dead, go back to the car. Nobody counts the points here, so the title screen follows without results.

### Masks

The mission starts with a choice of mask. Move with **W** and **S** or the arrow keys and confirm with **Space**, **Enter** or **LMB**. Richard is always available. Rasmus opens with the first good result and makes the hidden letter on the station move. Tony, the reward of No Talk, kills with one punch and finishes an enemy with one blow. Aubrey, the reward of Overdose, finds only guns where a random weapon lies. Don Juan, the reward of Decadence, kills with doors. Graham, the reward of Tension, walks faster. Dennis, the reward of Full House, starts with a knife. George, the reward of Clean Hit, looks twice as far with Shift. Dogs do not attack Ted, the reward of Neighbors, unless they hear a shot. Rufus, the reward of Push It, survives one single bullet. Rami, the reward of Crackdown, finds a third more ammunition in every gun. Willem, the reward of Hot & Heavy, keeps the weapon of an enemy whose throat he cuts. Only guards within 100 pixels hear the shots of Peter, the reward of Deadline. Oscar, the reward of Vengeance, sees almost nothing: only a dim red light in the middle of the view comes and goes. Zack, the reward of Assault, has a third more time for the next kill of a combo. One bullet of Rick, the reward of Safehouse, is always enough. Brandon, the reward of Fun & Games, walks even faster than Graham. Charlie, the mask from the restaurant, finds no guns where a random weapon lies. Louie and Nigel, the masks of the two ends of Resolution, change the enemies and the player: whoever stands sees Louie only within 100 pixels instead of 220, and Nigel walks in the opposite direction. People speak bad French to Phil, the mask from the sewer of the janitors. Earl, the mask of the dead man, survives two single bullets. Jones, the mask from the sewer, spills more blood. Carl, the mask from the club, starts with a drill. It knocks enemies out like a fist, and **Space** kills with it. With Jake, the mask from the sauna, every thrown weapon kills. Richter, the mask from the police station, starts with a silenced Uzi. At the police station Dennis takes a night stick instead of his knife. The masks that the player has not found yet stay black. The game remembers the last choice. **R** restarts a checkpoint with the same mask.

### Hidden letter

A small letter lies on the left platform of the station entrance, past the hall at the top of the steps. It moves when the player is within 32 pixels, or from any distance for a player in the Rasmus mask. Stand on it and tap **RMB** to take it. The game keeps it at once, so it does not return after a death. A trial of the inspector does not change the saved letters.

### Pause

Press **Esc** to stop the game at any moment, including the results. Choose with **W** and **S** or the arrow keys and confirm with **Space**, **Enter** or **LMB**. **Resume**, or **Esc** again, continues from the same moment. **Restart** begins the mission again from its first room. **Quit** returns to the title screen. The music plays at half volume meanwhile.

**Puzzle** opens after the first hidden letter. Drag the letters with **LMB** into the secret sentence. A letter in its right place starts to shine, and any other one can be moved again. **Esc** returns to the menu. The letters start loose each time until the whole sentence is there once. The game remembers that, and the biker can use it in Resolution. This chapter has one of the sixteen letters.

### Interface

The crosshair replaces the system cursor over the game, and the cursor comes back in the menus. As in the original, it belongs to the player and not to the screen: while he runs, it moves along with him, even if the mouse rests, so a moving aim needs both hands. **Shift** pushes it 1.8 times further out. Behind a human shield and in calm scenes the view rests near the middle of the room, and the crosshair is right under the mouse, so it reaches every edge. It disappears while somebody speaks or the view shows somebody else. The view looks a little ahead to the crosshair in missions. At home, in shops, dreams and scenes it stays where it is, and only **Shift** moves it while the player can walk. The mouse stays inside the window during the game, so a look far ahead does not lose it. **Esc** sets it free. It gains a sign when **Space** can finish an enemy or **RMB** can take a weapon. Points rise from every scoring hit and add up in the top-right corner. Taking a weapon in front of alerted enemies gives 60 points for each of them. Hints at the bottom show the controls that matter at the moment.

### Sound

Combat, doors, weapons, the train and the car play the original recordings from the app bundle on the default output device. Without an output device the game runs silently, logs a warning, and tries again every second. After a change of the output, such as new headphones, the music goes on where it would be by then. `--no-sound` starts the game without any sound.

The music follows the mission: **Paris2** in the station, **Static** in the alley, **Release** during the fight with the hobo, **Static** after it, **Miami2** on the results and **Daisuke** after the last results page. A track fades out with the picture before it changes with the room. The build turns the original Ogg Vorbis files into [AAC](resources/README.md), and Core Audio decodes it as it plays.

### Window size

The game fills a window of any shape with square pixels. It always shows at least the 480 × 270 GMX view, and more of the room in the longer direction. The full-screen pages, such as the title, the results and the credits, fill the window in the same way. The game opens in full screen the first time. After that it opens as it was closed: in full screen, or in a window with the same size and place. `--full-screen` and `--window` choose for one start and change nothing that the game remembers.

The game avoids a few problems of macOS in full screen, such as purple stripes. After an update of macOS run `./scripts/check_full_screen.sh` and follow [Workarounds for macOS](docs/macos-workarounds.md) to find out whether the game still needs that.

### Frame rate

The simulation advances in fixed steps, 60 per second of real time, because the GMX rules count in steps. Frames follow the refresh rate of the display, such as 120 Hz, and show the motion between the last two steps. Neither rate affects the other.

### Metro inspector

Press **Tab** or **F1** to open the Dear ImGui inspector. It uses the upstream Metal 4 and SDL3 backends from v1.93.1. Inspect enemy positions, AI states, paths, attack frames, door angles, swing attribution, recovery timers, and dropped weapons. Pause the simulation, advance one step, or reset the current room. Closing the inspector resumes simulation. The **Invulnerable** checkbox permits testing pursuit and dodging without dying.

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

### Measure the performance

```sh
"$app" --profile
"$app" --profile --room 12
```

The app loads each room in the order of the story and plays 300 frames of it without a window, or fewer if the player walks out of the room. It logs the time to load the atlas at the start. For each room it logs the time for the data and for the pictures of its layers, then the number of frames and the average cost of one: the simulation step, the encoding, the slowest of both together, and the time on the GPU at the size of the first window on a Retina display. Use a release build, and compare the numbers only on the same Mac.

## Project map

This is what each file is for. How they work together is in [the architecture](docs/architecture.md).

| Path | Contents |
| --- | --- |
| [`src/AppOptions.cpp`](src/AppOptions.cpp) | Command-line options |
| [`src/App.cpp`](src/App.cpp) | Mode selection |
| [`src/gmx/SceneLoader.mm`](src/gmx/SceneLoader.mm) | Room scenery: backgrounds, tiles, and placed instances |
| [`src/gmx/RoomLoader.mm`](src/gmx/RoomLoader.mm) | Loading a room: the order in which its objects find their loaders, walls, doors, glass, weapons, lights and the ways of the enemies |
| [`src/gmx/RoomDraft.hpp`](src/gmx/RoomDraft.hpp) | The room that is being loaded, for all loaders |
| [`src/gmx/EnemyLoader.cpp`](src/gmx/EnemyLoader.cpp) | The enemies and their pictures |
| [`src/gmx/ExitLoader.cpp`](src/gmx/ExitLoader.cpp) | The ways out: stairs, elevators, the car and the motorcycle |
| [`src/gmx/DecorationLoader.cpp`](src/gmx/DecorationLoader.cpp) | Scenery that moves or glows |
| [`src/gmx/Furniture.cpp`](src/gmx/Furniture.cpp) | The shapes of furniture that is no box |
| [`src/gmx/SecretLoader.cpp`](src/gmx/SecretLoader.cpp) | The hidden masks and letters |
| [`src/gmx/RiderLoader.cpp`](src/gmx/RiderLoader.cpp) | The biker as the player |
| [`src/gmx/PlayerArtLoader.cpp`](src/gmx/PlayerArtLoader.cpp), [`EffectArtLoader.cpp`](src/gmx/EffectArtLoader.cpp), [`HudArtLoader.cpp`](src/gmx/HudArtLoader.cpp) | The pictures of the player, of the blood and the smoke, and of the interface |
| [`src/gmx/SceneArtLoader.cpp`](src/gmx/SceneArtLoader.cpp) | The list of all scenes. Each of them has a loader beside it, which takes its objects out of a room |
| [`src/gmx/`](src/gmx) | The baked rooms and the catalog of sprites, objects, fonts and sounds, and the art of the menus |
| [`src/scene/RoomSession.cpp`](src/scene/RoomSession.cpp) | Fixed-step movement, stair collision, and camera |
| [`src/scene/Effects.cpp`](src/scene/Effects.cpp) | Blood, smoke, camera shake, and background flashes |
| [`src/scene/Hud.cpp`](src/scene/Hud.cpp) | Crosshair, score, banners, hints, and prompts |
| [`src/scene/Mission.cpp`](src/scene/Mission.cpp) | When a stage, a mission and its objective are done |
| [`src/scene/Mask.cpp`](src/scene/Mask.cpp) | Mask positions for each animation |
| [`src/scene/Story.cpp`](src/scene/Story.cpp) | The lights of a room where the player only follows a story, and the end of that story |
| [`src/scene/Tutorial.cpp`](src/scene/Tutorial.cpp) | The beggar who explains the game |
| [`src/scene/Dream.cpp`](src/scene/Dream.cpp) | The three people with masks and their words |
| [`src/scene/Home.cpp`](src/scene/Home.cpp) | The apartment: the answering machine, the mail of the day and the papers |
| [`src/scene/Shop.cpp`](src/scene/Shop.cpp) | The stores, the restaurant and the bar after a chapter: the man behind the counter, his gifts, and the dead in his place |
| [`src/scene/PartTitle.cpp`](src/scene/PartTitle.cpp) | The typed title of a part |
| [`src/scene/ChapterTitle.cpp`](src/scene/ChapterTitle.cpp) | The title of the chapter before the mission |
| [`src/scene/CityDrive.cpp`](src/scene/CityDrive.cpp) | The city that passes the car, and the drive home |
| [`src/scene/Conversation.cpp`](src/scene/Conversation.cpp) | Talking head, its text, and turning the pages |
| [`src/scene/Talk.cpp`](src/scene/Talk.cpp) | Who speaks to the player now, the words in French, and what he has heard from the bosses |
| [`src/scene/DateTitle.cpp`](src/scene/DateTitle.cpp) | The date on a black screen when a day begins |
| [`src/scene/LetterPuzzle.cpp`](src/scene/LetterPuzzle.cpp) | The puzzle of the hidden letters in the pause menu |
| [`src/scene/SplashScreen.cpp`](src/scene/SplashScreen.cpp) | The logos of the publisher and the studio when the program starts |
| [`src/scene/FrontEnd.cpp`](src/scene/FrontEnd.cpp) | The way through the logos, the title, the chapter list and the exit credits |
| [`src/scene/TitleScreen.cpp`](src/scene/TitleScreen.cpp), [`ChapterScreen.cpp`](src/scene/ChapterScreen.cpp), [`CreditsScreen.cpp`](src/scene/CreditsScreen.cpp) | The three pages of the front end |
| [`src/scene/Settings.cpp`](src/scene/Settings.cpp), [`ControlsScreen.cpp`](src/scene/ControlsScreen.cpp) | Volume and keys, and the page that changes the keys |
| [`src/scene/PauseMenu.cpp`](src/scene/PauseMenu.cpp) | Pause menu over the frozen game |
| [`src/scene/WornMask.cpp`](src/scene/WornMask.cpp) | Choosing and pulling on a mask, and what it changes in the game |
| [`src/scene/MaskMenu.cpp`](src/scene/MaskMenu.cpp) | Mask selection at the start of the mission |
| [`src/scene/Scene.hpp`](src/scene/Scene.hpp) | The questions that every scene of a room answers, such as the van: its turn in the step, its pictures, its music, and what it takes from the player |
| [`src/scene/SceneHold.hpp`](src/scene/SceneHold.hpp) | What a scene takes from the player, from his view and from the picture: every scene sets its part beside its own code |
| [`src/scene/SessionView.cpp`](src/scene/SessionView.cpp) | Motion between two simulation steps for drawing |
| [`src/scene/GameLoop.cpp`](src/scene/GameLoop.cpp) | The main loop without the system: the menus, the pause, the 60 Hz steps, and what to show and to play |
| [`src/scene/GameRun.cpp`](src/scene/GameRun.cpp) | Floor transitions, persistent room snapshots, retry, and the luck of each session |
| [`src/scene/Results.cpp`](src/scene/Results.cpp) | Combat awards, combo timing, bonus totals, and grade thresholds |
| [`src/scene/ResultsPresentation.cpp`](src/scene/ResultsPresentation.cpp) | Animated score, detailed results, and mask and weapon reveal screens |
| [`src/scene/Car.cpp`](src/scene/Car.cpp) | Contact-triggered boarding, car animation, and departure motion |
| [`src/scene/Subway.cpp`](src/scene/Subway.cpp) | Train arrival timing, door frames, enemy spawns, and completion gate |
| [`src/scene/Briefcase.cpp`](src/scene/Briefcase.cpp) | Briefcase motion, contact pickup, and floor sprites |
| [`src/scene/Alley.cpp`](src/scene/Alley.cpp) | Dumpster interaction, lid and marker sprites, hobo spawn, and the sickness after the fight |
| [`src/scene/Player.hpp`](src/scene/Player.hpp) | The state of the player himself |
| [`src/scene/PlayerMovement.cpp`](src/scene/PlayerMovement.cpp) | How the player walks, and what stands in his way |
| [`src/scene/PlayerView.cpp`](src/scene/PlayerView.cpp) | The camera, the crosshair and the locked aim |
| [`src/scene/PlayerCombat.cpp`](src/scene/PlayerCombat.cpp) | The hands of the player: attacks, weapons and hidden things |
| [`src/scene/PlayerExecution.cpp`](src/scene/PlayerExecution.cpp) | Finishing somebody who lies on the floor |
| [`src/scene/PlayerDeath.cpp`](src/scene/PlayerDeath.cpp) | How the player is hit and dies |
| [`src/scene/PlayerDraws.cpp`](src/scene/PlayerDraws.cpp) | The pose of the player in each moment, and how to draw it |
| [`src/scene/PlayerPose.cpp`](src/scene/PlayerPose.cpp) | The parts of a pose, from which the scenes build their own |
| [`src/scene/SpriteDraws.cpp`](src/scene/SpriteDraws.cpp) | What the scenes draw again and again: a figure with its shadow, and the last frame of an animation |
| [`src/scene/Door.cpp`](src/scene/Door.cpp) | Door rotation, player contact, and furniture rebounds |
| [`src/scene/Enemy.cpp`](src/scene/Enemy.cpp) | How the enemies behave: idle, melee, unarmed and knocked out, and what they hear |
| [`src/scene/EnemyRules.cpp`](src/scene/EnemyRules.cpp) | What all enemies share: sight, movement, paths and the search for the player |
| [`src/scene/EnemySpawn.cpp`](src/scene/EnemySpawn.cpp) | How every kind of enemy begins |
| [`src/scene/EnemySprites.cpp`](src/scene/EnemySprites.cpp) | The picture of an enemy in each of his states |
| [`src/scene/EnemyDamage.cpp`](src/scene/EnemyDamage.cpp) | The blows of the player, and how an enemy falls, dies and loses his weapon |
| [`src/scene/Bullets.cpp`](src/scene/Bullets.cpp) | What every bullet hits on its way |
| [`src/scene/ThrownWeapons.cpp`](src/scene/ThrownWeapons.cpp) | Weapons that fly through the room, and whom they hit |
| [`src/scene/Collision.cpp`](src/scene/Collision.cpp) | Shared rotated collision shapes |
| [`src/scene/NavigationGrid.cpp`](src/scene/NavigationGrid.cpp) | 16-pixel grid, A* routes, diagonal clearance, and path smoothing |
| [`src/scene/Gunman.cpp`](src/scene/Gunman.cpp) | Enemies with guns: wandering, attack, aiming over furniture, ambushes |
| [`src/scene/Dog.cpp`](src/scene/Dog.cpp) | Dogs: walking along the walls, attack and bite |
| [`src/scene/Gunfire.cpp`](src/scene/Gunfire.cpp) | How each gun fires, for the player and for enemies |
| [`src/scene/Bomb.cpp`](src/scene/Bomb.cpp) | The room with the bomb: the explosion, its flames and its smoke |
| [`src/scene/Hatch.cpp`](src/scene/Hatch.cpp) | The manholes of Full House and of the janitors, and the climb through them |
| [`src/scene/Sewer.cpp`](src/scene/Sewer.cpp) | The man in the secret sewer, who speaks and dies |
| [`src/scene/Biker.cpp`](src/scene/Biker.cpp) | The fight with the biker |
| [`src/scene/Van.cpp`](src/scene/Van.cpp) | The fight with the van at the end of Deadline |
| [`src/scene/ClubOwner.cpp`](src/scene/ClubOwner.cpp) | The man in the office at the end of Vengeance |
| [`src/scene/Ritual.cpp`](src/scene/Ritual.cpp) | The two men at the pentagram at the end of Highball |
| [`src/scene/Telephone.cpp`](src/scene/Telephone.cpp) | The call on the last floor of Neighbors |
| [`src/scene/DanceFloor.cpp`](src/scene/DanceFloor.cpp) | The dance floor of the club and the lights above it |
| [`src/scene/Delusion.cpp`](src/scene/Delusion.cpp) | The third visit to the store, with the man who disappears |
| [`src/scene/Homecoming.cpp`](src/scene/Homecoming.cpp) | The murderer in the apartment and the dream in the coma |
| [`src/scene/Hospital.cpp`](src/scene/Hospital.cpp) | Trauma: the dizzy patient, the doctors and the policemen, the window, the keycard and the way out |
| [`src/scene/WalkHome.cpp`](src/scene/WalkHome.cpp) | The walk home from the hospital |
| [`src/scene/MansionHall.cpp`](src/scene/MansionHall.cpp), [`MansionBalcony.cpp`](src/scene/MansionBalcony.cpp) | The fights and the scenes at the end of the story |
| [`src/scene/EndCredits.cpp`](src/scene/EndCredits.cpp) | The credits at the end of the first story |
| [`src/scene/Rider.cpp`](src/scene/Rider.cpp) | The biker as the player, his motorcycle, and the people whom he asks |
| [`src/scene/Bar.cpp`](src/scene/Bar.cpp) | The bar where the story of the biker begins |
| [`src/scene/Hideout.cpp`](src/scene/Hideout.cpp) | The man who hides in the last room of the restaurant |
| [`src/scene/PhoneRaid.cpp`](src/scene/PhoneRaid.cpp) | The people of the telephone company in Prank Call, and the fight with the first player |
| [`src/scene/Rewind.cpp`](src/scene/Rewind.cpp) | The date that runs back before his story |
| [`src/scene/Janitors.cpp`](src/scene/Janitors.cpp) | The two janitors of Resolution, their computer, and what the biker does to them |
| [`src/scene/Interrogation.cpp`](src/scene/Interrogation.cpp) | The talk with them, with questions to choose from |
| [`src/scene/LastRide.cpp`](src/scene/LastRide.cpp) | The way home of the biker, with the names of the authors |
| [`src/scene/Raid.cpp`](src/scene/Raid.cpp) | The police in Crackdown: the kicked door, the officers and the sniper |
| [`src/scene/Station.cpp`](src/scene/Station.cpp) | The police station in Assault: the metal detectors, the cell and the files |
| [`src/scene/Chief.cpp`](src/scene/Chief.cpp) | The chief of the police, who fights with two guns |
| [`src/scene/Wardrobe.cpp`](src/scene/Wardrobe.cpp) | The morning after the hospital: the gown, the tape and the clothes |
| [`src/scene/Sauna.cpp`](src/scene/Sauna.cpp) | The steam in the sauna |
| [`src/scene/Decoration.cpp`](src/scene/Decoration.cpp) | Scenery that moves in place, such as fire, laundry and cameras |
| [`src/scene/Elevator.cpp`](src/scene/Elevator.cpp) | The elevators of the hotel and of the office |
| [`src/scene/HotelStaff.cpp`](src/scene/HotelStaff.cpp) | The waiters, the guests and the guards of the hotel |
| [`src/scene/Ledge.cpp`](src/scene/Ledge.cpp) | The way over the ledge, the janitors and the fire axe |
| [`src/scene/Producer.cpp`](src/scene/Producer.cpp) | The fight with the producer and the rescue of the girl |
| [`src/scene/Water.cpp`](src/scene/Water.cpp) | Boiling water from the pot |
| [`src/scene/Chapter.cpp`](src/scene/Chapter.cpp) | The names, first rooms, music, par scores and rewards of the chapters |
| [`src/scene/Ambush.cpp`](src/scene/Ambush.cpp) | Killing an enemy on his feet, and one who crawls |
| [`src/scene/Dying.cpp`](src/scene/Dying.cpp) | Bodies that still move |
| [`src/scene/Shield.cpp`](src/scene/Shield.cpp) | An enemy as a human shield |
| [`src/scene/Trials.cpp`](src/scene/Trials.cpp) | Repeatable setups for the inspector and the tests |
| [`src/scene/Rooms.hpp`](src/scene/Rooms.hpp) | One table of all rooms: file, name, title, chapter, kind and music |
| [`src/scene/RoomId.cpp`](src/scene/RoomId.cpp) | Finding a room by its file, number or name |
| [`shaders/`](shaders) | Metal 4 shaders, one file per pass. [`ShaderTypes.h`](shaders/ShaderTypes.h) has the layouts shared with C++ |
| [`src/scene/ViewFit.hpp`](src/scene/ViewFit.hpp) | How a window of any shape shows a scene |
| [`src/audio/`](src/audio) | The sounds and the streamed music, mixed by `AVAudioEngine` |
| [`src/render/RoomRenderer.mm`](src/render/RoomRenderer.mm) | A room in layers, with everybody in it and the interface |
| [`src/render/SceneRenderer.mm`](src/render/SceneRenderer.mm) | A whole scene that is new in every frame, such as the menus and the results |
| [`src/render/DarknessRenderer.mm`](src/render/DarknessRenderer.mm), [`DizzinessRenderer.mm`](src/render/DizzinessRenderer.mm), [`PauseRenderer.mm`](src/render/PauseRenderer.mm), [`TrailRenderer.mm`](src/render/TrailRenderer.mm), [`ScanlineRenderer.mm`](src/render/ScanlineRenderer.mm) | One effect each: dark rooms, the view of a dizzy player, the frozen game behind the pause menu, a picture that is drawn into itself, and the lines of an old screen |
| [`src/render/StaticScene.mm`](src/render/StaticScene.mm) | A scene in a texture: the scenery of a room, and the PNG files |
| [`src/render/SpriteQuads.mm`](src/render/SpriteQuads.mm) | The vertices of a sprite. All renderers use them |
| [`src/render/`](src/render) | The atlas, the pipelines, the buffers of the frames in flight, and the profile |
| [`src/render/MetalView.mm`](src/render/MetalView.mm) | Draws every frame of the game into the layer of the window |
| [`src/app/Game.mm`](src/app/Game.mm) | Connects the game to the window, the renderer, the speakers and the saved files |
| [`src/app/GameWindow.hpp`](src/app/GameWindow.hpp) | The window, the input and the refreshes of the display, which each system implements |
| [`src/macos/GameWindow.mm`](src/macos/GameWindow.mm) | The window on macOS: full screen, the cursor and the mouse |
| [`src/macos/DisplayLink.mm`](src/macos/DisplayLink.mm) | Display refresh notifications |
| [`src/ios/GameWindow.mm`](src/ios/GameWindow.mm) | The window on iPadOS: the whole screen, the display link and the background |
| [`src/app/TouchControls.cpp`](src/app/TouchControls.cpp) | The sticks and the buttons of the touch screen: what each finger does, and their pictures |
| [`src/app/HeldKeys.cpp`](src/app/HeldKeys.cpp) | Walking and the further look from the keys that are down |
| [`src/storage/Storage.cpp`](src/storage/Storage.cpp) | The saved settings and the saved progress, as JSON files |
| [`src/storage/OldProfile.mm`](src/storage/OldProfile.mm) | Copies the profile of earlier versions out of the defaults of macOS |
| [`src/inspector/Inspector.mm`](src/inspector/Inspector.mm) | Dear ImGui inspection, path visualization, and repeatable door, AI, combat, stair, briefcase, train, car, and alley scenarios |
| [`resources/`](resources/README.md) | JSON, images, sounds and music of the game, the schemas, and the programs that bake the music and pack the app bundle |
| [`scripts/compare_simulation.py`](scripts/compare_simulation.py) | Checks that the game plays the same after a change of the code |
| [`scripts/import_gmx.py`](scripts/import_gmx.py) | Copies resources of the original game into `resources/` |
| [`scripts/join_includes.py`](scripts/join_includes.py) | Removes the empty lines between the includes, and between `#pragma once` and the first one |
| [`tests/`](tests) | One file per area: doors, enemies, navigation, player combat, rooms, briefcase, subway, alley, and results. [`TestSupport.hpp`](tests/TestSupport.hpp) has the shared fixture |

A C++26 application using CMake, precompiled headers and Conan
2 by default, with optional vcpkg compatibility and selectable Apple Clang or
Homebrew LLVM stable/trunk toolchains.

## Conan 2

Use the system-installed Conan 2.35.0 (LLVM 23 needs Conan 2.33 or newer)
and CMake 4.4 or newer. Authenticate the private `tlr-private` remote before the
first build; Conan downloads the private TLR
recipes and their sources from Cloudsmith when they are absent from the cache.

Select one stable compiler preset (Apple Clang is supported for headers only):

```sh
python3 external/cmake-helpers/conan/install.py --preset debug-native-apple-conan
cmake --fresh --preset debug-native-apple-conan
cmake --build --preset debug-native-apple-conan
ctest --test-dir cmake-build-debug-native-apple-conan --output-on-failure
```

Set `CONAN` to an explicit Conan executable if it is not on PATH.
Conan presets cover native/arm64/x86_64 and Debug/Release/RelWithDebInfo.
Their build directories are independent of the existing vcpkg presets.
The runtime baseline is macOS 26.0; compiler and SDK are resolved when installing.
The installed Apple SDK and LLVM keg must stay available for a configured build.

## Requirements

- macOS on Apple Silicon;
- CMake 4.4 or newer and Ninja;
- vcpkg through `VCPKG_ROOT`;
- GitHub access to the private `tirlarim/cmake-helpers` repository and vcpkg registry.

```sh
xcode-select --install
brew install cmake ninja llvm lld
```

LLVM trunk follows the same coexistence model and contains Clang,
`clang-scan-deps`, LLD, and the trunk libc++ runtimes:

```sh
brew tap tirlarim/llvm-trunk
brew install --HEAD tirlarim/llvm-trunk/llvm-trunk
```

The presets resolve exact Cellar paths; the compiler currently selected by
`PATH`, `ccache`, or `brew link` does not affect them.

Shared presets, toolchains, vcpkg triplets, and compiler setup come from the
pinned `cmake-helpers` submodule; this project does not keep local copies.

## Build

Choose one preset family:

```sh
cmake --preset debug-native-apple
cmake --preset debug-native-llvm
cmake --preset debug-native-llvm-trunk
cmake --preset debug-arm64-llvm-trunk
cmake --preset debug-x86_64-llvm
cmake --preset debug-x86_64-apple
```

Then use the preset with the same name, for example:

```sh
cmake --build --preset debug-x86_64-apple
./cmake-build-debug-x86_64-apple/openhotline
```

The public preset matrix contains LLVM stable and Apple Clang for `native`,
`arm64`, and `x86_64`, plus LLVM trunk for `native` and `arm64`. Every
combination has `Debug`, `Release`, and `RelWithDebInfo`: 24 configure presets
with matching build presets. The installed trunk compiler contains only the
AArch64 backend, so its x86_64 presets are hidden.

### Compile-time trace

Create one chronological Perfetto timeline from a clean LLVM trunk build:

```sh
build_preset=debug-native-llvm-trunk
trace_dir="cmake-build-${build_preset}/CMakeFiles/project_core.dir"
cmake --preset "$build_preset" --log-level=WARNING
find "$trace_dir" -type f -name '*.json' \
  ! -name CXXDependInfo.json ! -name CXXModules.json -exec trash {} +
cmake --build --preset "$build_preset" \
  --target project_core --clean-first -- --quiet
./external/cmake-helpers/scripts/merge_clang_time_traces.py "$trace_dir" \
  --output "cmake-build-${build_preset}/project-core-clang-trace.json"
```

`enable_clang_time_trace(project_core)` directly enables trace generation for
Clang builds; there is no cache toggle or separate trace preset. The shared
merger orders tracks by compiler start time, rejects traces mixed from separate
build sessions, and emits a minified JSON file for
[Perfetto UI](https://ui.perfetto.dev/).

Each public compiler/architecture pair has its own vcpkg triplet and installed
tree, which prevents architecture or ABI mixing between Apple Clang and the two
Homebrew LLVM channels.

The unsuffixed `*-native-llvm` preset names remain backward-compatible aliases
for LLVM stable. LLVM trunk always has the explicit `-llvm-trunk` suffix.

List all configure and build presets with:

```sh
cmake --list-presets
cmake --build --list-presets
```

Known-good paths, template workarounds, and limitations that should wait for an
upstream fix are indexed in [docs/compiler-notes](docs/compiler-notes/README.md).
