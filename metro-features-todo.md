# The Metro feature checklist

The first playable milestone is the complete Metro mission, from the station entrance through the lower floor, the return to the entrance, and the alley encounter through the results screen. The current OpenHotline build includes exploration, melee AI and player combat in these three rooms.

## Reference source

Use the GameMaker Studio 1.4 source at revision `d7dc51008f3cfe7e9dcf4def6b7b9e809a0a9362`.
The [pinned upstream tree](https://github.com/Pi0h1/HotlineMiami.gmx/tree/d7dc51008f3cfe7e9dcf4def6b7b9e809a0a9362/Source/GameMaker%20Studio%201.4) is the behavior reference. The local checkout is [external/HotlineMiami.gmx/Source/GameMaker Studio 1.4](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4>).

| Directory | What to inspect |
| --- | --- |
| [rooms/](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms>) | Instance positions, starting directions, creation code, room settings, and initial state |
| [objects/](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects>) | Create, Step, Alarm, Collision, input, Draw, animation end, room start, and room end events |
| [scripts/](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts>) | Shared movement, AI, collision, combat, and scoring logic |
| [sprites/](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/sprites>) | Animation frames, origins, masks, and bounding boxes |
| [sound/](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/sound>), [datafiles/](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/datafiles>) | Sound effects and streamed music |

The GMX links below refer to files in this checkout. In an object XML file, read the `events/event` entries and follow any GML script actions or inherited events. GameMaker event type 0 is Create, 2 is Alarm, 3 is Step, 4 is Collision, 6 is Mouse, 7 is Other, 8 is Draw, and 9 is Key Press. Other event numbers 4, 5, and 7 are Room Start, Room End, and Animation End respectively.

### Room references

| Room | Reference scene and important instances |
| --- | --- |
| [rmTrainstationEntrance](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmTrainstationEntrance.room.gmx>) | Player at (320, 472), three swinging doors, two idle enemies, stairs at (388, 160), two trains, four subway doors, one directional barrier, and a car |
| [rmTrainstationDownstairs](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmTrainstationDownstairs.room.gmx>) | Three locked vertical doors, two mobile and four stationary melee enemies, briefcase carrier at (152, 104), and return stairs at (388, 145) |
| [rmAlley](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmAlley.room.gmx>) | Player carrying a bag at (152, 16), dumpster at (391, 230), three locked doors, three directional barriers, car and the disabled mask of Russell |
| [rmScore](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmScore.room.gmx>) | Fixed 480 × 270 results view driven by objScoreStats |
| [rmScoreDetails](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmScoreDetails.room.gmx>), [rmUnlock](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmUnlock.room.gmx>), [rmWeaponUnlock](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmWeaponUnlock.room.gmx>) | Feats and grade, mask reveal, and career weapon rewards |

## Current baseline

- [x] Load the three GMX mission rooms and render their tiles, static objects, and shadows.
- [x] Move the player with keyboard input at 60 simulation steps per second, independently of display refresh.
- [x] Block movement against static wall and solid-object bounding boxes.
- [x] Render body and leg frames and follow the player with the 480 × 270 camera, mouse aim, and Shift look-ahead.
- [x] Keep the crosshair at a fixed distance from the player, 1.8 times as far with Shift, as `global.mousex` in [objEffector](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objEffector.object.gmx>).
- [x] Travel by contact at open stairs and board the car after clearing the station wave to reach the alley.

Existing code is in [Room.hpp](src/scene/Room.hpp), [RoomSession.cpp](src/scene/RoomSession.cpp), [GameRun.cpp](src/scene/GameRun.cpp), [Door.cpp](src/scene/Door.cpp), [RoomLoader.mm](src/gmx/RoomLoader.mm), [RoomRenderer.mm](src/render/RoomRenderer.mm), and [MacApp.mm](src/macos/MacApp.mm). The [tests](tests) cover static and door collision, door motion, stair gates, round-trip persistence, and camera easing.

## P0 · Shared runtime and doors

Build these features first. Enemies, weapons, and mission progression depend on mutable instances and collision queries.

- [ ] **Mutable room instances**. Load an instance's object type, origin, position, depth, visibility, solidity, parent, sprite, animation frame, alarms, and creation overrides. Support creating, replacing, and destroying instances during simulation and preserving room state when leaving a persistent room.
  - [x] Keep door, enemy, weapon, and random-number generator state in the persistent room snapshot.
  - GMX reference — The three room files above, [objGame](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objGame.object.gmx>), [objEffector](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objEffector.object.gmx>), [objTransitioner](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objTransitioner.object.gmx>)

- [ ] **Dynamic Metal 4 rendering**. Draw doors, actors, projectiles, and other moving sprites at their current position, rotation, frame, alpha, tint, and depth. Keep static tiles and immutable scenery cached. Check that moving an object leaves no old sprite and that walls still occlude actors correctly.
  - [x] Draw rotating doors and their moving shadows at the GMX depth, with scenery cached between dynamic layers.
  - [x] Draw dynamic enemy body and leg frames, get-up frames, dropped weapons, and shadows at their GMX depths.
  - [x] Draw the four melee attack and search animations and the player's blunt or cut death frame.
  - [x] Draw held weapon poses, player attack animations, composite execution sprites and enemy corpses at the GMX depths.
  - GMX reference — Draw events in [objDoorH](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objDoorH.object.gmx>) and [objPlayerMouse](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objPlayerMouse.object.gmx>), [sprDoorH](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/sprites/sprDoorH.sprite.gmx>)

- [ ] **Collision and masks**. Add entity overlap and line-of-sight queries, rotated door masks, parent-type filtering, and the distinction between solid walls and other collision targets. Verify horizontal, vertical, and diagonal contacts with room geometry and moving entities.
  - [x] Test player contact with rotated rectangular door masks and use furniture bounds for swing rebounds.
  - [x] Share rotated bounding-mask overlap tests for enemies and doors. Check enemy movement against solid room geometry and sample sight lines against walls and doors.
  - [x] Check the two forward melee probes and sample the combat line at four-pixel spacing. Sweep moving weapon masks against geometry and derive separate hit bounds from each melee weapon frame. Full pixel-mask collision parity remains open.
  - GMX reference — [scrCollisionLineExt](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrCollisionLineExt.gml>), [scrMoveSolidOn](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrMoveSolidOn.gml>), [scrMoveSolidOff](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrMoveSolidOff.gml>), [sprMask](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/sprites/sprMask.sprite.gmx>)

- [x] **Swinging doors**. Make unlocked horizontal and vertical doors swing away when the player or an enemy contacts them. Use their sprite origin and updated collision shape. In the source, player contact starts a swing at ±7 or ±8 degrees per step, angular speed decays in 0.25 increments, and the swing bounces at ±135 degrees or on furniture. Test both sides of a door, its rebound, and its eventual stop.
  - [x] Player-driven horizontal and vertical swings, speed decay, angle limits, furniture rebounds, near-closed snap, and saved door state on return to persistent rooms. Tests cover both swing directions and the GMX resting angles.
  - [x] Enemy-driven contact, swing attribution, and nonlethal door slams with weapon drops. The default mask behavior is covered by automated and inspector trials.
  - GMX reference — [objDoorH](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objDoorH.object.gmx>) and [objDoorV](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objDoorV.object.gmx>) (Create, Step, Collision, Draw), [sprDoorV](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/sprites/sprDoorV.sprite.gmx>)

- [ ] **Locked doors and directional barriers**. Respect instance creation overrides such as `solid=1` on downstairs and alley doors. Implement the one-way entrance and alley barriers with their `ylimit` rules and completion flag. Compare movement from both directions before and after stage completion.
  - [x] Load the six locked doors from GMX and block player movement through them.
  - [ ] Directional barriers and mission completion gates.
  - GMX reference — Door objects above, [objHorBarrier](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objHorBarrier.object.gmx>), and room instance creation code

- [ ] **Player movement parity**. Match acceleration, diagonal speed limiting, door/corner navigation, stair speed, and camera-look rules in the original script. Verify input at matching simulation steps and test against both open and locked doors.
  - [x] Apply the source's 8-pixel side probe to slide past door jambs during single-axis movement.
  - [x] Slow the player to 2.25 on the shadows of the stairs, after the speeds of the masks and the bike, and move his legs a third faster there.
  - GMX reference — [scrPlayerMoveKeyboard](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrPlayerMoveKeyboard.gml>), [objPlayerMouse](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objPlayerMouse.object.gmx>) Step and Draw

## P0 · Enemies and basic combat

- [x] **Idle enemies at the station**. Animate the smoking and urinating enemies. Their periodic checks detect the player within 220 pixels when the line of sight is clear. At the entrance they are replaced by alerted stationary melee enemies. Verify that a wall or door blocks the alert and that an exposed enemy reacts and pursues.
  - GMX reference — [objEnemyIdlePee](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objEnemyIdlePee.object.gmx>), [objEnemyIdleSmoke](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objEnemyIdleSmoke.object.gmx>), [scrCollisionLineExt](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrCollisionLineExt.gml>)

- [x] **Mobile and stationary melee AI**. Give the six downstairs enemies their correct initial patrol or stationary behavior, weapon choice, facing, alert delay, chase, and return behavior. Mobile enemies patrol at speed 1. Stationary enemies start at speed 0. Verify that stationary actors remain at their posts before detection and that alerted enemies approach the player.
  - [x] Spawn the two mobile and four stationary melee enemies from the room, use the GMX weapon choices and initial movement states, and implement basic patrol, detection and direct pursuit.
  - [x] Grid-based chase at speed 2, direct charge with acceleration 0.5 and speed cap 3, periodic route checks, search animation, and return to patrol or the stationary post.
  - GMX reference — [objEnemyMelee](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objEnemyMelee.object.gmx>), [objEnemyMeleeStationary](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objEnemyMeleeStationary.object.gmx>), [scrEMeleeInit](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrEMeleeInit.gml>), [scrEMeleeStationaryInit](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrEMeleeStationaryInit.gml>), [scrEMeleeStep](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrEMeleeStep.gml>), [scrEMeleeStationaryStep](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrEMeleeStationaryStep.gml>)

- [ ] **AI navigation and detection**. Build the 16 × 16 navigation grid with the obstacle types used by the source. Rebuild it when train solidity or doors change. Handle patrol, sight, search, pursuit, and paths around walls and lockers. Compare grid occupancy and several blocked and reachable routes.
  - [x] Build the native A* grid from solid room geometry and body-mask clearance. Open doors remain traversable. Locked doors block routes. Diagonal edges and smoothed routes are checked against obstacles.
  - [x] Port the melee sight states, notice delay, chase checks, moving-target replanning, search and return. The scripted trials cover both Metro floors and an unreachable target across a locked door.
  - [x] Switch between navigation grids with and without the train body as its solidity changes during the wave.
  - [ ] Compare exact path traces with the GameMaker runtime when available.
  - GMX reference — [scrInitPathFinding](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrInitPathFinding.gml>), [scrPatrol](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrPatrol.gml>), [scrLook](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrLook.gml>), [scrMeleeSearch](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrMeleeSearch.gml>), [scrChargeSearch](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrChargeSearch.gml>), [scrChase](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrChase.gml>), [scrMeleeChaseSearch](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrMeleeChaseSearch.gml>), [scrReturn](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrReturn.gml>), [scrSearchSprite](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrSearchSprite.gml>)

- [x] **Player punches and melee weapons**. Add attack input, directional hit ranges, windup, active frames, cooldown, recovery, weapon-specific outcomes, and returning to movement animations. Test hits and misses at different ranges and directions. Cover the bat, knife, pipe, and club used by Metro's melee enemies.
  - [x] Match the five attack sprites, initial frames, animation speeds and reload times (20, 19, 22, 25 and 10 steps for fists, club, pipe, bat and knife). The two player mask probes at 12 and 24 pixels are active during the attack sprite. Fists knock out, armed strikes kill, and the target drops its weapon.
  - GMX reference — [objPlayerMouse](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objPlayerMouse.object.gmx>) Step, Mouse and Animation End, [scrPlayerShoot](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrPlayerShoot.gml>), [scrPlayerAnimationEnd](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrPlayerAnimationEnd.gml>)

- [ ] **Knockouts, recovery, and executions**. Implement temporary knocked-out enemy state, recovery timers, execution input, body creation, and weapon drops. Verify that an unfinished knockout can get up and that a finished enemy stays dead across room transitions. Include the subway-specific knockout behavior.
  - [x] Default door knockout, knockback, friction, 100–220 step recovery wait after stopping, get-up animation, and unarmed recovery.
  - [x] Player punch and thrown-weapon knockouts, lethal armed strikes, Space execution, repeated fist and blunt strike animations, automatic knife execution, and persistent dead bodies.
  - [ ] Special carrier knockouts, get-up-against-wall execution variants, rare crawling and cracked-corpse variants, gore and score feedback.
  - Execution references — [scrKillShield](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrKillShield.gml>), [objEnemyBash](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objEnemyBash.object.gmx>), [objPBluntKill](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objPBluntKill.object.gmx>), [objPKnifeKill](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objPKnifeKill.object.gmx>)
  - GMX reference — [objKnockedOut](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objKnockedOut.object.gmx>), [objSubwayKnockedOut](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objSubwayKnockedOut.object.gmx>), [scrEnemyDieMelee](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrEnemyDieMelee.gml>), [objDeadBody](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objDeadBody.object.gmx>)

- [x] **Door slams as combat**. A rapidly swinging door can knock out an enemy, drop its weapon, and award a door-slam bonus. Compare player-driven and enemy-driven collisions, including the source's speed threshold of 3.5 and swinger state. Implement mask-dependent lethal slams with mask support.
  - [x] Normal player-driven door knockouts, enemy-driven safe swings, speed threshold, and the Metro-specific idle enemy bat/knife drops.
  - [x] Lethal mask powers, score bonuses, camera shake and hit audio.
  - GMX reference — Collision with `objEnemy` in [objDoorH](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objDoorH.object.gmx>) and [objDoorV](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objDoorV.object.gmx>)

- [x] **Pick up, drop, and throw weapons**. Transfer a dropped weapon to the player's hands, exchange melee weapons, and handle thrown-weapon movement, impacts, and settling. Verify that inventory state, visible weapon, and ground objects agree after each action.
  - [x] Weapons dropped by a door slam retain their GMX frame and ammunition, tumble, rebound, settle, and can be retrieved by unarmed enemies.
  - [x] Right mouse tap pickup within 32 pixels, exchanging weapons, forward throw at speed 8, 20-step hold to drop sideways, recovery and ammo transfer.
  - [x] Moving weapon impacts above speed 2.5, blunt knockout, reflected weapon motion, probabilistic lethal knife impact and knife consumption, including [scrKnifeThrowHits](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrKnifeThrowHits.gml>).
  - [x] Player inventory persists through room travel and is restored on room-entry retry.
  - GMX reference — [scrPlayerPickUp](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrPlayerPickUp.gml>), [scrPlayerPickUp2](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrPlayerPickUp2.gml>), [scrCurrentWeaponExt](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrCurrentWeaponExt.gml>), [scrGoGetWeapon](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrGoGetWeapon.gml>), [objWeapon](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objWeapon.object.gmx>), [objWeaponThrow](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objWeaponThrow.object.gmx>)

- [x] **Enemy attacks and player death**. Implement the melee approach, attack animation and hit, cooldown, player death, and halted player input. In the melee step scripts the attack starts within 18 pixels with a 30-step reload. The enclosing Step event also decrements reload. Check the enemy mask at its position and eight pixels ahead as in the source. Verify a missed collision and a successful hit for the Metro melee weapons.
  - GMX reference — [scrAttack](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrAttack.gml>), [scrGetAttack](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrGetAttack.gml>), [scrEMeleeStep](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrEMeleeStep.gml>), [scrPlayerDieMelee](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrPlayerDieMelee.gml>), [objPlayerDead](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objPlayerDead.object.gmx>)

## P0 · Mission progression

- [x] **Mask selection and start**. Set up the selected mask, player initial state, mask animation, and camera. Match the default Richard mask and prevent movement while selecting it.
  - [x] Draw the mask of Richard on the player in every walk, attack, execution and deposit frame, and throw it off on death.
  - [x] Choose a mask in the menu at the start of the mission, pull it on, save the choice and keep it between rooms. Locked masks stay black.
  - [x] Let Rasmus notice the hidden letter from any distance.
  - [x] Apply the powers of the masks that later chapters unlock. Rami fills the guns of the enemies too, and Zack has more time while `objEffectorHouse` counts the score. The bonus of Don Juan for an enemy who leans on a wall waits for that get-up, see the knockouts above.
  - GMX reference — [objMaskMenu](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objMaskMenu.object.gmx>), [scrDrawMaskMenu](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrDrawMaskMenu.gml>), [scrDrawMask](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrDrawMask.gml>)

- [x] **Floor clear and stair transitions**. A solid gate spans the stairwell while any counted enemy remains, including idle and knocked-out enemies and the briefcase carrier. A visible train also blocks the entrance stairs. The GMX arrow bobs above an open trigger. Contact starts the automatic transition.
  - [x] Fade out over 18 steps and fade in over 36 steps using a black overlay. Carry the stair lane, weapon and ammo into the destination. Preserve corpses, dropped weapons, and door state in each persistent room.
  - [x] Verify the gate, automatic travel both ways, and persistence with GoogleTest. The inspector's **Clear and return** trial starts with one guard and a cleared lower floor.
  - GMX reference — [objTransitioner](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objTransitioner.object.gmx>) Step, Collision and Draw, [objEffector](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objEffector.object.gmx>) Step and Draw, [objPlayerMouse](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objPlayerMouse.object.gmx>) Step and Room Start, and both Metro rooms' stair creation code

- [x] **Briefcase carrier, pickup and transport**. Defeat the downstairs carrier and recover the dropped briefcase. Carry it up the stairs. Keep one instance of the objective during the ascent and in the arrival snapshot.
  - [x] Use the carrier's melee hit probes and corpse frames. Drop the case six pixels beside the carrier with the GMX slide, spin and friction. Show the pickup arrow when the floor is clear.
  - [x] Pick up the case on RMB press with overlapping masks. Drop the held weapon with its ammo and use the GMX bag walk, attack and execution poses. Carry the case into the destination room.
  - [x] Verify the weapon drop and objective persistence in the **Briefcase pickup** trial and GoogleTest.
  - GMX reference — [objESubwayStatic](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objESubwayStatic.object.gmx>), [objBriefcase](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objBriefcase.object.gmx>) Step, Mouse and Draw, [scrPlayerShoot](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrPlayerShoot.gml>)

- [x] **Subway train and animated subway doors**. A return with the briefcase reveals the left train. The camera pans to the platform and player control pauses from step 40 through step 139. The train stays visible after the wave.
  - [x] Load the four GMX door placements and the `on` overrides. The two eligible doors wait 100 steps, open at 0.5 frames per step, and spawn one melee fighter each at `x - 20` after reaching frame 12. They close after the 100-step hold.
  - [x] Make the left train passable while fighters emerge and restore its collision when they leave. Block the car during the wave and count knocked-out enemies. Retry restores the arrival snapshot.
  - [x] Verify the sequence in **Train ambush**, GoogleTest, and offscreen Metal 4 captures.
  - GMX reference — [objTrain](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objTrain.object.gmx>) Room Start, Step and Alarms, [objSubwayDoor](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objSubwayDoor.object.gmx>), [objPlayerMouseHouse](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objPlayerMouseHouse.object.gmx>) camera Step, [sprSubwayDoor](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/sprites/sprSubwayDoor.sprite.gmx>)

- [x] **Car transitions and driving animation**. Board after the mission gate opens, animate the departure, and switch rooms through the transition fade.
  - [x] Station to alley. Keep the door closed until the train wave is clear. Animate the GMX approach and boarding frames, then roll the car forward during the fade. Recreate the alley player at the GMX spawn with the briefcase.
  - [x] Alley to results. Release the directional barriers after the hobo execution. Board from the south, roll the 180-degree car left, and fade into rmScore. Add the **Alley departure** inspector trial.
  - GMX reference — [objPlayerCarEnter](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objPlayerCarEnter.object.gmx>), [objCarBottom](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objCarBottom.object.gmx>), [objHorBarrier](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objHorBarrier.object.gmx>), [sprPlayerCar](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/sprites/sprPlayerCar.sprite.gmx>), [scrCarNextRoom](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrCarNextRoom.gml>)

- [x] **Alley objective and encounter**
  - [x] Deposit the case with LMB and the 12-pixel forward contact probe. Play the deposit and lid animations, remove the marker, and spawn one hobo at (52, 304).
  - [x] Run the hobo's pursuit and bat attack. Allow fists or the bat to knock him out, release his bat, and let him recover and rearm. Set the alley clear flag after either execution.
  - [x] Restore the post-deposit checkpoint on R. Cover the approach from the alley entrance, both executions, and the retry snapshot with GoogleTest. Add the **Dumpster ambush** trial for manual checks.
  - [x] Apply the clear flag to the car and directional exit barriers.
  - [x] Make the player sick 180 steps after the execution with fists, or 160 with the bat, unless he has reached the car. He takes the mask off, loses the weapon, and leaves a puddle.
  - [x] Add the GMX pre-fight conversation, music and combat effects. The camera moves to the hobo, the player can only look around, and the mission clock stops. A click turns the page, and RMB held for half a second skips the conversation.
  - GMX reference — [objDumpster](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objDumpster.object.gmx>), [objHobo](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objHobo.object.gmx>), [scrHoboStep](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrHoboStep.gml>), [scrHoboGetWeapon](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrHoboGetWeapon.gml>), [objHoboKnockedOut](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objHoboKnockedOut.object.gmx>), [objPHoboBash](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objPHoboBash.object.gmx>), [objPHoboBlunt](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objPHoboBlunt.object.gmx>)

- [x] **Checkpoints, restart, and pause**. Capture room instances, player state, mission flags, timers, inventory, and score. Restore the correct checkpoint on death or R, including after briefcase pickup, the train sequence, and the dumpster encounter. Verify that repeated restarts do not duplicate enemies or objectives.
  - [x] R restores the current room-entry, inspector-trial or post-deposit alley snapshot after death.
  - [x] Esc pauses the game with the GMX menu: resume, restart the mission, or quit. The frozen picture changes its tint and circles behind the menu.
  - [x] Add the letter puzzle to the pause menu. It opens with the first letter, and each letter locks only into its own place.
  - [x] Show the glow of the finished sentence and save it. All sixteen letters hide in the rooms of the chapters.
  - GMX reference — [scrCheckpoint](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrCheckpoint.gml>), [objCheckpoint](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objCheckpoint.object.gmx>), [objEffector](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objEffector.object.gmx>), [objEffectorHouse](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objEffectorHouse.object.gmx>)

- [x] **Mission results**. Track kills, combos, bonuses, score and completion, and open the results screen after the final car transition. Compare event-by-event score deltas and the final summary.
  - [x] Open the 480 × 270 results view after the final car transition. Show defeated enemies, base melee and execution points, the GMX time bonus, and their total. Freeze the tally on arrival and restore the alley checkpoint on R.
  - [x] Apply the GMX kill and boldness awards for the supported combat events. Advance and settle story combos, count distinct weapon pickups and calculate mobility from the recorded combat positions. The Metro has zero special points in the source. The factor of an award is 1 plus the number of armed enemies and dogs that hunt the player, as in the project of version 1.1. Brutes and the chief do not count. `scrGetFactor` forgets the 1 and the dogs.
  - [x] Calculate seven score categories and display the six GMX rows, the 13,000-point par and the letter grade. Derive the grade from the unrounded 28,000-point scale. Preserve the score and active combo through room transitions and checkpoint retries. Add the **Score preview** inspector scenario.
  - [x] Count the score categories in order with the GMX increments and LMB fast-forward. Reveal the total before accepting continuation. Show time, high score, feats, play style, and grade on the details page.
  - [x] Reveal Rasmus from C- and show eligible career weapons at the GMX 50,000-point intervals. Reveal the mask first when both are earned. Save the completed results and rewards to the local profile. Add an isolated **Unlock preview**.
  - [x] Match the results layout in the 0:45–1:05 reference clip. Use the moving foreground buildings, palms, cycling sunset, animated layered type, weapon progress stripes, scanlines, and subtractive transitions. Use **Recording preview** to compare the 23,417-point run at fixed frames.
  - [x] Use the persistent Draw GUI scanline effect from [objScanlines](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objScanlines.object.gmx>). Tile [sprScanlines](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/sprites/sprScanlines.sprite.gmx>) with independent random offsets on both axes and subtract it after the scene and fades. Sample the vignette radius and edge tint on each draw as in [drawVignette](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/drawVignette.gml>).
  - GMX reference — [objPlayerMouse](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objPlayerMouse.object.gmx>), [objWeaponThrow](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objWeaponThrow.object.gmx>), [scrKnifeThrowHits](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrKnifeThrowHits.gml>), [scrGetFactor](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrGetFactor.gml>), [scrScoreDrawStory](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrScoreDrawStory.gml>), [scrGetWeapon](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrGetWeapon.gml>), [scrCountFlexibilityScore](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrCountFlexibilityScore.gml>), [scrCountMobilityScore](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrCountMobilityScore.gml>), [scrGetMaxpoints](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrGetMaxpoints.gml>), [objScoreStats](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objScoreStats.object.gmx>), [objScoreDetails](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objScoreDetails.object.gmx>)
  - GMX reward references — [objMaskUnlock](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objMaskUnlock.object.gmx>), [objWeaponUnlock](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objWeaponUnlock.object.gmx>), [scrSaveUnlocked](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrSaveUnlocked.gml>)

## P1 · Presentation and feature parity

- [x] **Audio**. Port door, swing, hit, train, car, and pickup sounds. Stream mission music and switch tracks at the source's transition points. Compare trigger order, repeated playback, and fades.
  - [x] Play the GMX recordings with their volumes for swings, hits, cuts, throws, pickups, doors, the subway doors, the passing train, the car and the end of the mission.
  - [x] Stream the mission music. Change the track in the alley, at the hobo encounter, after the fight, on the results and at the end of the chapter, with a fade before room changes.
  - [x] Reward sounds on the unlock screens: every new weapon shines with `sndSplashFace`, as in `objWeaponUnlock`. `objMaskUnlock` and the score pages have no sounds.
  - GMX reference — [sndDoorOpen](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/sound/sndDoorOpen.sound.gmx>), [sndSubwayDoor](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/sound/sndSubwayDoor.sound.gmx>), [sndTrain](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/sound/sndTrain.sound.gmx>), [sxeasy_play](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/sxeasy_play.gml>), [datafiles/](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/datafiles>)

- [x] **Animated lighting and effects**. Add the changing background gradient, character light circles, sprite shadows, smoke, blood, impact effects, train shake, and the original subtractive fade colors. Compare fixed-time captures at the logical 480 × 270 resolution.
  - [x] Spill blood on lethal strikes, knife hits, executions and the player's death. Stains and pools stay on the floor and persist between floors. Shake the camera with the GMX strengths. A passing train shakes it after the briefcase pickup.
  - [x] Light standing characters with the flickering 48-pixel circle and flash the background after bold kills, combos, and far shots or shots through a wall that hit.
  - [x] Blend shadows, scanlines, the dark edge and the colored room fades like the GMX `bm_subtract`, which multiplies by one minus the color.
  - [x] Draw the pulsing background gradient. Animate burning trash cans, open trash bags and clotheslines, and apply the random frames and angles of the Create events.
  - [x] The white glow on weapons, the briefcase, the package and the beer while the player can take them.
  - [x] Let one enemy in eleven crawl away after a blow on his back until the player ends it with Space, and show the rare deaths of blows and shots.
  - [x] The gore of the Jones mask, from the sewer of the sixth chapter.
  - GMX reference — [objBackgroundColor](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objBackgroundColor.object.gmx>), [objGoreSurface](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objGoreSurface.object.gmx>), [objBloodDrop](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objBloodDrop.object.gmx>), [objTrainshake](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objTrainshake.object.gmx>), Draw events in actors and effectors

- [x] **HUD and feedback**. Show the mission title, aim cursor, weapon state, contextual arrows, stage-clear feedback for briefcase pickup and wave completion, death/restart prompt, and score popups. Match visibility gates and animation timing.
  - [x] Draw the crosshair with its execution and pickup signs, the running score, rising points and combos, control hints, the chapter title, the stage and chapter banners, and the prompts after death and at the end.
  - [x] Draw the crosshair additively and lock on to an enemy with the middle mouse button. A crosshair that holds an enemy in a fight is red and plain, as in `scrLockInEffectStep`.
  - GMX reference — [objEffector](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objEffector.object.gmx>) Draw, [objCheckpoint](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objCheckpoint.object.gmx>), [objScore](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objScore.object.gmx>)

- [x] **Collectibles and optional masks**. Implement the station's token (letter 13). Track pickup and unlock state and apply the mask powers available for this mission.
  - [x] Take the letter "U" on the station platform with RMB, play its sound, show it, and keep it in the profile.
  - The secret mask in the alley is not missing. It is Russell, who is [exclusive to the console versions](https://hotlinemiami.fandom.com/wiki/Russell_Mask). GMX turns it off with `isRussellAvailable`, and its sprites are empty.
  - GMX reference — [objToken](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objToken.object.gmx>), [objSecretMask](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objSecretMask.object.gmx>), [scrPlayerPickUp](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrPlayerPickUp.gml>), [scrGetMaskPowers](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrGetMaskPowers.gml>)

## P2 · Story and optional controls

- [x] Fire the shotgun of the tutorial. Eight pellets hit enemies, doors and walls, break windows, and use one of six shells.
  - [x] Let go of a gun to finish off a knocked-out enemy with the fists. GMX kicks only an enemy who leans on a wall, which this port does not have.
  - [x] Let the three closest guards within 300 pixels come to look where a shot was fired.
- [x] Add the assault rifle and the double-barrelled shotgun. No room of the Metro has them; they are for the next chapter. A single bullet leaves one armed enemy in four standing.
- [x] Open the app with the GMX title screen. Start a game, continue from the list of chapters, or leave through the credits of the musicians. The pause menu and the drive home from the store return to the title.
- [x] Show the logos of the publisher and the studio before the title screen, with their sounds. They come only when the program starts, and a key skips each of them. See [objDevolver](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objDevolver.object.gmx>) and [objSplash](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objSplash.object.gmx>).
- [x] Add the options of the title screen: the volume of music and sounds, and new keys for every action on the keyboard. Hints name the bound keys.
- [x] Rewind what a boss says before his fight if the player has already heard it in this chapter. In GMX the checkpoint comes before these words, so they repeat after each death. A line in **Options** changes it, as well as `--skip-boss-talk` and `--repeat-boss-talk`. The original behavior is the default. The noise is the one with which GMX cuts out time that the player forgets.

  | Boss | Rewound after a death | Always spoken |
  | --- | --- | --- |
  | The hobo in the alley, The Metro | His threat at the dumpster | |
  | The producer, Decadence | His greeting at the gate | He begs for his life; the girl |
  | The biker, Neighbors | His threat in the office | He gives up |
  | The chief of the police, Assault | His order to his men | The prisoner |
  | The boss, Showdown | His greeting at the desk | The bodyguard steps in; the boss is impressed; he gives up; the telephone |
  | The first player, Prank Call | The warning of the biker | The biker mocks him |
  | The man in the van, Deadline | | He gives up |
- [x] Start a new game with the GMX tutorial, the title of part one and the first dream. The rooms are dark except around people and under the spotlights of the story.
  - [x] Lock on to an enemy with the scroll wheel, or with E on a trackpad. The tutorial explains it.
- [x] Add the pre-mission apartment, phone message, travel to the station, and chapter title. See [rmSequence1](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmSequence1.room.gmx>), [rmSequence1Downstairs](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmSequence1Downstairs.room.gmx>), [objAnsweringMachine](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objAnsweringMachine.object.gmx>), and [scrLoadLevel](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrLoadLevel.gml>).
- [x] Open the store after the results. The clerk talks, gives beer away, and the car drives home through the city. See [rmStore1](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmStore1.room.gmx>), [objNicklasStore](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objNicklasStore.object.gmx>), and [scrCarNextInterlude](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrCarNextInterlude.gml>).
- [x] Go on from the drive home to the next chapter. Every chapter below follows the one before it.
- [x] Add controller movement, aim, interaction, restart, and input remapping through SDL3. See [scrXboxPlayerMove](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrXboxPlayerMove.gml>), [scrXboxPlayerLook](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrXboxPlayerLook.gml>), and [scrXboxPlayerMouse](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrXboxPlayerMouse.gml>).
  - [x] Walk at any angle, aim with the right stick, attack, take, throw, finish, lock on, pause, restart and choose in the menus with any gamepad of SDL3, on the Mac and the iPad.
  - [x] Name the buttons of the gamepad in the hints at the bottom and after a death, as `scrScoreDrawStory` does. The talks of the tutorial and the results still name the keys.
  - [x] Bind the buttons of the five actions of a fight anew in **Options → Gamepad**. Start, the pad, the sticks and the buttons of the menus stay.
  - [x] Drag the letters of the puzzle with the gamepad, as `objPuzzle` does: the left stick moves the crosshair, and the button of the attack carries a letter.

## Later · Text rendering

- [x] Keep text in batches. Never issue a draw call for each character: a large window can reach a thousand calls, which made an earlier OpenGL text renderer slow.
  - Every letter is a quad in the shared vertex buffer. All fonts and sprites lie in one atlas, so neighboring quads go into one draw call. Only a change of the blend mode, or the scenery of the room between them, starts a new one.
  - If a vector font replaces the bitmap fonts, evaluate an algorithm that draws glyph outlines on the GPU, such as Slug, and keep the same batching.

## Verification scenarios

For each milestone, run the same input sequence in the reference GMX game when a runnable GameMaker build is available. Otherwise inspect the linked GML events and test their state changes against the native simulation. Record the starting room, mask, instance positions, RNG seed where controllable, input per simulation step, expected result, and actual result. The runtime source contains random choices, so compare state invariants when the random sequence differs.

1. **Door behavior.** Push the entrance horizontal and vertical doors from either side. Repeat with a downstairs locked door. Record the angle, angular speed, solid state, and player position per step. Add an enemy in the swing path when combat is available.
2. **Enemy AI.** Approach the entrance enemies with an obstruction, then expose the player. Record visibility checks, alert state, object replacement, chase path, and attack timing. Repeat for one mobile and one stationary downstairs enemy.
3. **Combat and restart.** Use the inspector's Strike, Execution, Pickup and Throw trials with the weapon selector. Compare punches, each armed strike, misses, wall obstruction, body and weapon counts, repeated execution input, pickup, exchange, throw and sideways drop. Check recovery and the player death/retry snapshot. Repeat on a normal run across the stairs to check corpse and inventory persistence.
4. **Stair round trip.** Select **Clear and return** at the entrance. Walk into the closed gate, defeat the guard, then walk downstairs and back up. Verify that the arrow appears after the kill, the room switches on contact, and the guard's corpse, dropped club and held bat survive the return.
5. **Briefcase transport.** Start **Briefcase pickup**. Defeat the carrier, check the pickup arrow, and pick up the case by contact and RMB. Check that the equipped bat drops once. Carry the case upstairs and verify that the player keeps it as the train appears.
6. **Train ambush.** Start the inspector trial at the entrance. Check the camera pan, frames 0–12, two spawns, train collision, and closing doors. Defeat the fighters to enable the car. Retry and confirm the wave starts once.
7. **Car departure.** Start the inspector trial near the car. Walk south into it, check the boarding pose, headlights, movement and fade, and verify that the alley player still holds the briefcase.
8. **Dumpster ambush.** Start beside the dumpster and aim up. Use LMB to deposit the case. Walk south, then west around the building. Knock out the hobo and compare both execution variants. Check that R restores a single armed hobo and an already used dumpster.
9. **Alley departure.** Select **Alley departure**, resume and walk north into the car. Check the boarding animation, leftward roll, fade and results. Press R to return to the trial checkpoint and verify the total starts from the same run state.
10. **Score preview.** Compare the category animation, LMB fast-forward, 13,808 total and 13,000 par. Continue to details and verify the displayed time, feats, play style, and C- grade.
11. **Unlock preview.** Start with 45,000 career points. After the grade, reveal Rasmus and then Samurai Sword. Verify the saved-profile values remain unchanged.
12. **Mission sequence.** Clear the entrance, descend, recover the briefcase, return upstairs, observe the train and enemy wave, leave by car, deposit the bag, resolve the alley encounter, and complete the results sequence. Verify gates, live instance counts, objective state, and the saved score and rewards.

Run the existing checks with `ctest --test-dir cmake-build-release-arm64-apple --output-on-failure`. Use GoogleTest for deterministic checks of the simulation. Use offscreen captures with Metal API Validation for rendering checks, and manual GUI runs for animation, input feel, audio, and timing. Keep a capture or short trace of each completed scenario for comparison.

The [Metro inspector trials](docs/development.md#metro-inspector) reproduce player combat, enemy pursuit, doors, the train wave, the alley encounter, and the results sequence. GoogleTest covers scoring, result and reward transitions, combat, navigation, collision, and the mission gates. The native simulation uses a fixed random seed and a collision-checked A* grid. Mask powers, audio, effects, and the post-mission interlude are still open. Rare corpse and wall-leaning execution variants and exact GameMaker mask comparisons remain open.

P0 is complete when the station-to-alley mission can be completed and restarted from its checkpoints through the normal controls. All linked P0 source behaviors are implemented and their scenarios pass.

## Next chapter · No Talk

The second chapter starts at home, has two floors of an apartment building, and ends in the pizza shop. See [rmSequence2](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmSequence2.room.gmx>), [rmSequence2Downstairs](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmSequence2Downstairs.room.gmx>), [rmApartment1Entrance](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmApartment1Entrance.room.gmx>), [rmApartment1Upstairs](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmApartment1Upstairs.room.gmx>) and [rmPizzaHut1](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmPizzaHut1.room.gmx>).

- [x] Let enemies wander, patrol and sit with guns, shoot at the player, aim over furniture, look for him, and take guns from the floor. Bullets kill the player. See [objEnemy](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objEnemy.object.gmx>), [objEnemyPatrol](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objEnemyPatrol.object.gmx>), [objEnemySit](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objEnemySit.object.gmx>) and [scrEnemyShoot](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrEnemyShoot.gml>).
- [x] Load both floors of the building, with the stairs, the car, the mask menu, the letter "T" and a random weapon on the floor.
  - [x] Break the aquarium with a shot or a thrown weapon. See [objAquarium](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objAquarium.object.gmx>).
- [x] Add the second morning at home: the letter on the table, the phone message and the way to the car.
- [x] Show the chapter title, count the results of the chapter, unlock it in the list of chapters, and give the mask of Tony for a good result.
- [x] Add the visit to the pizza shop before the drive home.
- [x] Take a knocked-out enemy as a human shield with a loaded double-barrelled shotgun. See [scrKillShield](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrKillShield.gml>).
- [x] Kill an enemy on his feet with Space from 12 pixels, with empty hands or with a weapon, which falls. See [scrThroatEnemy](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrThroatEnemy.gml>).

## Third chapter · Overdose

The chapter starts at home again, has two floors with two stairways between them, and ends in the video store. See [rmSequence3](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmSequence3.room.gmx>), [rmSequence3Downstairs](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmSequence3Downstairs.room.gmx>), [rmApartment2Entrance](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmApartment2Entrance.room.gmx>), [rmApartment2Upstairs](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmApartment2Upstairs.room.gmx>) and [rmVideoStore1](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmVideoStore1.room.gmx>).

- [x] Load both floors of the building. Both stairways lead to their counterparts, and the front door closes behind the player until everybody is dead.
- [x] Let bullets go through thin walls, which stop everybody and everything else. Whoever sees the victim comes for the player. See [objWallSoftH](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objWallSoftH.object.gmx>) and [objBullet](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objBullet.object.gmx>).
- [x] Add sentries, who keep their place, and the silenced pistol, which nobody hears and which holds a human shield. See [objEnemyStationary](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objEnemyStationary.object.gmx>) and [scrPlayerShoot](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrPlayerShoot.gml>).
- [x] Boil water in the kitchen. The pot burns whoever is in front of the player, and then it is an ordinary blunt weapon. GMX gives no points for the water, only for an execution with it. See [objPWater](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objPWater.object.gmx>) and [objPBoilingPotKill](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objPBoilingPotKill.object.gmx>).
- [x] Take the mask of Earl from the dead man in the living room. It survives two single bullets, and the results show it after the mask of the chapter. See [objWalrusDead](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objWalrusDead.object.gmx>).
- [x] Add the third morning at home: the phone message, the newspaper cuttings and the way to the car. See [objKitchenCounterClip3](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objKitchenCounterClip3.object.gmx>) and [objLivingRoomClip1](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objLivingRoomClip1.object.gmx>).
- [x] Show the chapter title, count the results of the chapter, open it in the list of chapters, and give the mask of Aubrey for a good result.
- [x] Add the visit to the video store before the drive home. See [objNicklasVHS](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objNicklasVHS.object.gmx>) and [objVHSTake](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objVHSTake.object.gmx>).

## Fourth chapter · Decadence

The chapter starts at home, has two floors of a villa with a fight at the end, and ends in the bar. See [rmSequence4](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmSequence4.room.gmx>), [rmSequence4Downstairs](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmSequence4Downstairs.room.gmx>), [rmHouse1Downstairs](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmHouse1Downstairs.room.gmx>), [rmHouse1Upstairs](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmHouse1Upstairs.room.gmx>) and [rmBar1](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmBar1.room.gmx>).

- [x] Load both floors of the villa with cameras that turn, the gate, and a weapon that is different in every session.
- [x] Add the billiard cue, which breaks, and the executions with both halves. See [objPPoolKill](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objPPoolKill.object.gmx>) and [objPBrokenPoolKill](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objPBrokenPoolKill.object.gmx>).
- [x] Fight the producer after the mission. He parries, laughs, gets up twice and begs for his life. See [objBoss1](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objBoss1.object.gmx>), [objBoss1Down](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objBoss1Down.object.gmx>) and [objBoss1Die](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objBoss1Die.object.gmx>).
- [x] Talk to the girl and carry her to the car. See [objGirlfriend](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objGirlfriend.object.gmx>).
- [x] Add the fourth morning at home, the chapter title, the results and the mask of Don Juan.
- [x] Add the visit to the bar before the drive home. See [objNicklasBar](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objNicklasBar.object.gmx>) and [objDrink](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objDrink.object.gmx>).
- [x] Show the title of part two after the drive home. It belongs to the start of the fifth chapter.

## Fifth chapter · Tension

The chapter starts with the second dream, has two floors of a house with a bomb, and ends in the store. See [rmDream2](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmDream2.room.gmx>), [rmSequence5](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmSequence5.room.gmx>), [rmSequence5Downstairs](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmSequence5Downstairs.room.gmx>), [rmHouse5Downstairs](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmHouse5Downstairs.room.gmx>), [rmHouse5Upstairs](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmHouse5Upstairs.room.gmx>) and [rmStore2](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmStore2.room.gmx>).

- [x] Show the title of the part and the dream with its four questions. See [objPartTitle](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objPartTitle.object.gmx>) and [objLightingEngine](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objLightingEngine.object.gmx>).
- [x] Load both floors of the house. The stairs lie at different places in the two rooms. See [objTeleporter](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objTeleporter.object.gmx>).
- [x] Add dogs, which follow the walls, rush at the player and eat him. See [objDogPatrol](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objDogPatrol.object.gmx>), [scrDogStep](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrDogStep.gml>) and [objDogBite](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objDogBite.object.gmx>).
- [x] Add ambushers, who rise behind their barricades. See [objEHideM16](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objEHideM16.object.gmx>).
- [x] Set off the bomb when a trapped door moves. The flames kill in front of the doorways, and the smoke covers the room for a while. See [objExplosion](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objExplosion.object.gmx>).
- [x] Add the fifth morning at home, the chapter title, the results and the mask of Graham.
- [x] Add the visit to the store before the drive home, with the men in front of it. See [objVictimWall](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objVictimWall.object.gmx>) and [objChipsBag](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objChipsBag.object.gmx>).

## Sixth chapter · Full House

The chapter starts at home, has two floors of a house with a sewer below it, and ends in the pizza shop. See [rmSequence6](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmSequence6.room.gmx>), [rmSequence6Downstairs](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmSequence6Downstairs.room.gmx>), [rmHouse2Downstairs](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmHouse2Downstairs.room.gmx>), [rmHouse2Upstairs](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmHouse2Upstairs.room.gmx>), [rmSecretSewer](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmSecretSewer.room.gmx>) and [rmPizzaHut2](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmPizzaHut2.room.gmx>).

- [x] Load both floors of the house with their dogs, and let a guard carry a shotgun.
- [x] Add the crowbar and the pan. See [objPBluntKill](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objPBluntKill.object.gmx>).
- [x] Open the manhole with the crowbar after the mission, and climb down and back. See [objSecretSewer](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objSecretSewer.object.gmx>), [objPlayerOpenGrate](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objPlayerOpenGrate.object.gmx>) and [objPlayerClimbDown](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objPlayerClimbDown.object.gmx>).
- [x] Let the man in the sewer speak and die, and hide the mask of Jones behind him. See [objCrocodileMan](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objCrocodileMan.object.gmx>) and [objSecretMask](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objSecretMask.object.gmx>).
- [x] Spill more blood with the mask of Jones.
- [x] Add the sixth morning at home, the chapter title, the results and the mask of Dennis, who starts with a knife.
- [x] Add the second visit to the pizza shop before the drive home.

## Seventh chapter · Clean Hit

The chapter starts at home, has two floors of a hotel with elevators between them, and ends in the video store. See [rmSequence7](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmSequence7.room.gmx>), [rmSequence7Downstairs](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmSequence7Downstairs.room.gmx>), [rmHotelEntrance](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmHotelEntrance.room.gmx>), [rmHotelSuite](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmHotelSuite.room.gmx>) and [rmVideoStore2](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmVideoStore2.room.gmx>).

- [x] Add the uzi, the MP5 and the axe, also with a human shield and an execution. See [objPAxeKill](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objPAxeKill.object.gmx>).
- [x] Ride the elevators between the floors. See [objElevator](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objElevator.object.gmx>).
- [x] Let the waiters drop their trays and fire. See [objWaiter](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objWaiter.object.gmx>).
- [x] Let the three guests give up and die. See [objFatmanEating](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objFatmanEating.object.gmx>), [objFatmanTelephone](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objFatmanTelephone.object.gmx>) and [objFatmanShit](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objFatmanShit.object.gmx>).
- [x] Wake the guards of the hotel with every loud shot. See [objEnemyIdleGuard](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objEnemyIdleGuard.object.gmx>).
- [x] Climb out of the window and over the ledge to the balcony. See [objPWalkWindow](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objPWalkWindow.object.gmx>).
- [x] Take the fire axe out of its case. See [objFireAxe](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objFireAxe.object.gmx>).
- [x] Let the two janitors look at the player. See [objJanitorClean](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objJanitorClean.object.gmx>) and [objJanitorVacuum](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objJanitorVacuum.object.gmx>).
- [x] Add the seventh morning at home, the chapter title, the results and the mask of George, who looks further.
- [x] Add the second visit to the video store before the drive home.

## Eighth chapter · Neighbors

The chapter starts at home, has four floors of a house and then a telephone company with a boss, and ends in the bar. See [rmSequence8](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmSequence8.room.gmx>), [rmBuildingFloor1](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmBuildingFloor1.room.gmx>), [rmBuildingFloor4](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmBuildingFloor4.room.gmx>), [rmPhoneHomEntrance](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmPhoneHomEntrance.room.gmx>), [rmPhoneHomUpstairs](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmPhoneHomUpstairs.room.gmx>) and [rmBar2](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmBar2.room.gmx>).

- [x] Add the brutes, who die only of bullets. See [objEnemyFat](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objEnemyFat.object.gmx>).
- [x] Connect four floors, and mark the way on and the way back. See [objTeleporter](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objTeleporter.object.gmx>).
- [x] Let the telephone ring on the last floor, and open the car with the call. See [objPhone](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objPhone.object.gmx>).
- [x] Drive from the house to the telephone company in the same mission.
- [x] Fight the biker: his clock, the cleaver that sticks or bounces, the two hits and the last blow. See [objBoss2](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objBoss2.object.gmx>), [objCleaver](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objCleaver.object.gmx>), [objBoss2Pry](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objBoss2Pry.object.gmx>), [objBoss2Crawl](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objBoss2Crawl.object.gmx>) and [objPClubBoss2](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objPClubBoss2.object.gmx>).
- [x] Take the club from the golf bag, and another one when it is lost. See [objGolfBag](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objGolfBag.object.gmx>).
- [x] Add the eighth morning at home, the chapter title, the results and the mask of Ted, whom the dogs trust.
- [x] Add the second visit to the bar before the drive home.

## Ninth chapter · Push It

The chapter starts with the third dream, has three floors of a club, and ends in the store. See [rmDream3](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmDream3.room.gmx>), [rmSequence9](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmSequence9.room.gmx>), [rmSequence9Downstairs](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmSequence9Downstairs.room.gmx>), [rmHouse3Downstairs](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmHouse3Downstairs.room.gmx>), [rmHouse3Basement](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmHouse3Basement.room.gmx>), [rmHouse3Upstairs](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmHouse3Upstairs.room.gmx>) and [rmStore3](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmStore3.room.gmx>).

- [x] Show the title of part three and the dream with its three predictions. Broken glass lies under the table. See [objLightingEngine](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objLightingEngine.object.gmx>).
- [x] Load the three floors, and end the mission when all of them are clear, in any order. See [scrCheckMissionComplete](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrCheckMissionComplete.gml>).
- [x] Color the dance floor, and light it with lamps and spotlights that flash. See [objDanceFloor](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objDanceFloor.object.gmx>), [objDiscoLights](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objDiscoLights.object.gmx>), [objDiscoLight](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objDiscoLight.object.gmx>) and [objSpotlight](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objSpotlight.object.gmx>).
- [x] Add the man with the bottle and the man on the phone. See [objEnemySitDrink](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objEnemySitDrink.object.gmx>) and [objEnemyPhone](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objEnemyPhone.object.gmx>).
- [x] Take the mask of Carl from the dead man on the dance floor, and add his drill. See [objLocustDead](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objLocustDead.object.gmx>) and [objPDrillKill](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objPDrillKill.object.gmx>).
- [x] Add the ninth morning at home, the chapter title, the results and the mask of Rufus, who survives one bullet.
- [x] Add the third visit to the store: the clerk, the dying man who disappears, the man in the toilet, and the noise over the picture. See [objNicklasStoreSpecial](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objNicklasStoreSpecial.object.gmx>), [objBoss2Corpse](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objBoss2Corpse.object.gmx>) and [objAssassinWait](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objAssassinWait.object.gmx>).

## Tenth chapter · Crackdown

The chapter starts at home, has two floors that the police storm at the end, and ends in the pizza shop. See [rmSequence10](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmSequence10.room.gmx>), [rmSequence10Downstairs](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmSequence10Downstairs.room.gmx>), [rmSwatDownstairs](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmSwatDownstairs.room.gmx>), [rmSwatUpstairs](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmSwatUpstairs.room.gmx>) and [rmPizzaHut3](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmPizzaHut3.room.gmx>).

- [x] Start the siren and then the raid when few enemies are left upstairs, and kick the door in. See [objSwatOpenDoor](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objSwatOpenDoor.object.gmx>) and [objSwatSpawn](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objSwatSpawn.object.gmx>).
- [x] Let the officers follow the walls, find the player and shoot. A blow stuns them, and a shot or a door makes them stumble. See [objSwat](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objSwat.object.gmx>) and [objSwatKnockedOut](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objSwatKnockedOut.object.gmx>).
- [x] Let the last enemies give up. See [objEGiveUp](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objEGiveUp.object.gmx>).
- [x] Aim the beam of a sniper through the windows. See [objLaser](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objLaser.object.gmx>).
- [x] Open the stairs when the police are inside, and wait for the player on the lower floor. See [objTeleporter](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objTeleporter.object.gmx>) and [objSwatVan](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objSwatVan.object.gmx>).
- [x] Add the tenth morning at home, the chapter title, the results and the mask of Rami, who finds more ammunition.
- [x] Add the third visit to the pizza shop before the drive home. See [objAssassinPizza](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objAssassinPizza.object.gmx>) and [objDogPetCorpse](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objDogPetCorpse.object.gmx>).

## Eleventh chapter · Hot & Heavy

The chapter starts at home, has four parts of a sauna, and ends in the video store. See [rmSequence11](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmSequence11.room.gmx>), [rmSequence11Downstairs](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmSequence11Downstairs.room.gmx>), [rmHouse4Middle](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmHouse4Middle.room.gmx>), [rmHouse4Left](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmHouse4Left.room.gmx>), [rmHouse4Right](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmHouse4Right.room.gmx>), [rmHouse4Upstairs](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmHouse4Upstairs.room.gmx>) and [rmVideoStore3](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmVideoStore3.room.gmx>).

- [x] End the mission when all four parts are clear, in any order. See [scrCheckMissionComplete](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrCheckMissionComplete.gml>).
- [x] Move the fountains, the lanterns, the fish tanks, the heaters and the sunbeds.
- [x] Let the steam drift through the hot rooms. See [objSaunaSteam](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objSaunaSteam.object.gmx>).
- [x] Leave the middle of the karaoke rooms free. See [objKaraokeCouchBlack](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objKaraokeCouchBlack.object.gmx>).
- [x] Lock the doors behind the stairs, so nobody gets out of the house. See [objTeleporter](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objTeleporter.object.gmx>).
- [x] Hide the mask of Jake on a dead man. See [objCobraDead](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objCobraDead.object.gmx>). With it every thrown weapon kills.
- [x] Add the eleventh morning at home, the chapter title, the results and the mask of Willem, who keeps the weapon of his victim. See [objPAttackThroat](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objPAttackThroat.object.gmx>).
- [x] Add the visit to the video store, where a stranger sits in the place of the clerk. See [objAssassinVHS](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objAssassinVHS.object.gmx>) and [objNickeTiedUp](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objNickeTiedUp.object.gmx>).

## Twelfth chapter · Deadline

The chapter starts at home, has three floors of an office, and ends in the bar. See [rmSequence12](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmSequence12.room.gmx>), [rmOfficeEntrance](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmOfficeEntrance.room.gmx>), [rmOfficeFloor2](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmOfficeFloor2.room.gmx>), [rmOfficeFloor3](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmOfficeFloor3.room.gmx>) and [rmBar3](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmBar3.room.gmx>).

- [x] Load the three floors, whose elevators go in a circle, and end the mission when all of them are clear. See [objElevator](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objElevator.object.gmx>) and [scrCheckMissionComplete](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrCheckMissionComplete.gml>).
- [x] Darken the room with the projector, where the letter lies. See [objProjectorLight](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objProjectorLight.object.gmx>).
- [x] Let a van break in when the player comes back. It crushes the door and the windows, runs the player over, and blocks the way to the elevator. See [objBoss3Spawn](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objBoss3Spawn.object.gmx>) and [objVan](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objVan.object.gmx>).
- [x] Let the driver shoot and throw burning bottles while his five men get out. See [objMolotov](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objMolotov.object.gmx>), [objBottleExplosion](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objBottleExplosion.object.gmx>) and [objBurningGuy](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objBurningGuy.object.gmx>).
- [x] Let the driver give up and die. See [objBoss3](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objBoss3.object.gmx>), [objBoss3Kneel](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objBoss3Kneel.object.gmx>) and [objBoss3Dead](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objBoss3Dead.object.gmx>).
- [x] Add the twelfth morning at home, with the dead man in the kitchen, the chapter title, the results and the mask of Peter, whose shots are quiet. See [objFatCorpseEat](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objFatCorpseEat.object.gmx>) and [scrHearPlayer](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrHearPlayer.gml>).
- [x] Add the third visit to the bar, where nobody gives the player a drink and one of the dead men at the table speaks. See [objAssassinBar](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objAssassinBar.object.gmx>) and [objDeadTable](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objDeadTable.object.gmx>).

## Thirteenth chapter · Trauma

The chapter starts at home after the murder of the girl, goes on in a dream, and has two floors of a hospital. Nobody fights, and there are no results. See [rmSequence12bDownstairs](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmSequence12bDownstairs.room.gmx>), [rmSequence12b](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmSequence12b.room.gmx>), [rmSequence12c](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmSequence12c.room.gmx>), [rmHospitalTitle](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmHospitalTitle.room.gmx>), [rmHospitalCutscene](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmHospitalCutscene.room.gmx>), [rmHospitalTopFloor](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmHospitalTopFloor.room.gmx>), [rmHospitalEntrance](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmHospitalEntrance.room.gmx>) and [rmHospitalTransition](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmHospitalTransition.room.gmx>).

- [x] Let the murderer on the couch speak and shoot the player. The key to restart leads into the dream. See [objAssassinSitUzi](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objAssassinSitUzi.object.gmx>) and [objGirlfriendDead](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objGirlfriendDead.object.gmx>).
- [x] Light the dream with two lamps, put the body of the player on the floor, open the doors after the speech, and let the player turn into the patient. See [objDreamPlayer](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objDreamPlayer.object.gmx>) and [objSequence12Light](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objSequence12Light.object.gmx>).
- [x] Show the title with its own colors and tips. See [objHospitalTitle](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objHospitalTitle.object.gmx>).
- [x] Let the doctor and the policeman talk at the bed. See [objHospitalTalk](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objHospitalTalk.object.gmx>).
- [x] Let the patient limp, lose his balance and get a headache, and show the picture as he sees it. See [objPlayerHospital](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objPlayerHospital.object.gmx>), [scrPlayerHospitalMove](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrPlayerHospitalMove.gml>) and [objDizzy](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objDizzy.object.gmx>).
- [x] Let the doctors walk and the policemen read, and send a player back whom they see. See [objDoctorPatrol](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objDoctorPatrol.object.gmx>), [scrDPatrolStep](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrDPatrolStep.gml>) and [objPoliceRead](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objPoliceRead.object.gmx>).
- [x] Let the patient climb from one window to the other, and open the locked door with the keycard. See [objPlayerOpenWindow](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objPlayerOpenWindow.object.gmx>), [objPWalkWindow](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objPWalkWindow.object.gmx>), [objKeycard](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objKeycard.object.gmx>) and [objLockedDoor](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objLockedDoor.object.gmx>).
- [x] Go down by the elevator and out through the glass doors. See [objHospitalElevator](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objHospitalElevator.object.gmx>) and [objHospitalEntranceDoors](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objHospitalEntranceDoors.object.gmx>).
- [x] Walk home with heavy eyelids, and open the next chapter with the best grade. See [objHospitalTransition](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objHospitalTransition.object.gmx>).

## Fourteenth chapter · Assault

The chapter starts in the hall below the flat, has three floors of a police station, and ends without a shop. See [rmSequence13Downstairs](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmSequence13Downstairs.room.gmx>), [rmSequence13](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmSequence13.room.gmx>), [rmPoliceHQFloor1](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmPoliceHQFloor1.room.gmx>), [rmPoliceHQFloor2](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmPoliceHQFloor2.room.gmx>) and [rmPoliceHQFloor3](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmPoliceHQFloor3.room.gmx>).

- [x] Let the player come home in a gown, tear the tape of the police and find his clothes. See [objPlayerMouseHouse](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objPlayerMouseHouse.object.gmx>), [objPoliceTape](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objPoliceTape.object.gmx>), [objLaundryBasket](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objLaundryBasket.object.gmx>) and [objPlayerJacket](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objPlayerJacket.object.gmx>).
- [x] Show the pale background until he wears his own clothes. See [objBackgroundColorClear](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objBackgroundColorClear.object.gmx>).
- [x] Add the police with their own pictures, weapons, hats and bodies. See [objPolice](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objPolice.object.gmx>), [objPolicePatrol](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objPolicePatrol.object.gmx>), [objPoliceStationary](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objPoliceStationary.object.gmx>), [objPoliceMelee](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objPoliceMelee.object.gmx>), [objPoliceMeleeStationary](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objPoliceMeleeStationary.object.gmx>) and [objPoliceHat](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objPoliceHat.object.gmx>).
- [x] Add the night stick for both sides. See [scrPlayerShoot](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrPlayerShoot.gml>) and [scrPoliceGetWeapon](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrPoliceGetWeapon.gml>).
- [x] Add the inspectors, whom only bullets stop. See [objInspector](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objInspector.object.gmx>).
- [x] Let the metal detectors ring and call the police. See [objMetalDetector](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objMetalDetector.object.gmx>).
- [x] Let the chief speak, draw two guns and shoot over his barricades. See [objChief](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objChief.object.gmx>).
- [x] Open the cell with the keys, and let the prisoner talk, fall and die. See [objKeys](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objKeys.object.gmx>), [objCellDoor](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objCellDoor.object.gmx>), [objPrisoner](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objPrisoner.object.gmx>), [objAssassinGround](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objAssassinGround.object.gmx>) and [objAssassinDie](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objAssassinDie.object.gmx>).
- [x] End the mission with the files, and let the elevator go in a circle. See [objFiles](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objFiles.object.gmx>) and [scrCheckMissionComplete](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrCheckMissionComplete.gml>).
- [x] Hide the mask of Richter, who starts with a silenced Uzi. See [objSecretMask](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objSecretMask.object.gmx>).
- [x] Add the chapter title, the results and the mask of Zack, who waits longer for the next kill of a combo. See [scrScoreDrawStory](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrScoreDrawStory.gml>).

## Fifteenth chapter · Vengeance

The chapter starts at home and has three floors of a club. No shop follows. See [rmSequence14](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmSequence14.room.gmx>), [rmSequence14Downstairs](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmSequence14Downstairs.room.gmx>), [rmBossClubFloor1](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmBossClubFloor1.room.gmx>), [rmBossClubFloor2](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmBossClubFloor2.room.gmx>) and [rmBossClubFloor3](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmBossClubFloor3.room.gmx>).

- [x] Add the morning after the murder. The phone is silent, and the files of the police on the floor open the car. See [objInvestigationFileSpread](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objInvestigationFileSpread.object.gmx>).
- [x] Load the three floors with their bars, booths, fences and statues. See [objGoldenBarBooth](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objGoldenBarBooth.object.gmx>), [objTruckFence](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objTruckFence.object.gmx>), [objStatueFence](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objStatueFence.object.gmx>) and [objClubSafe](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objClubSafe.object.gmx>).
- [x] Give no guns to the man at the entrance and to the one in the washroom. See [objEnemySit](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objEnemySit.object.gmx>) and [objEnemyIdlePee](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objEnemyIdlePee.object.gmx>).
- [x] Open the office when nobody is left, and let the man who runs the club speak, fall and beg. See [objClubOwner](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objClubOwner.object.gmx>).
- [x] Let the player beat him to death, which ends the mission. See [objPKillOwner](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objPKillOwner.object.gmx>).
- [x] Add the mask of Oscar, who sees almost nothing. See [objEffector](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objEffector.object.gmx>).
- [x] Go from the results to the next chapter without a shop. See [scrGetSequence](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrGetSequence.gml>).
## Final chapter · Showdown

The chapter starts with its title, has three rooms of a mansion, and ends with the credits. See [rmMansionEntrance](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmMansionEntrance.room.gmx>), [rmMansionMainHall](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmMansionMainHall.room.gmx>), [rmMansionBalcony](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmMansionBalcony.room.gmx>) and [rmCredits](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmCredits.room.gmx>).

- [x] Load the entrance with the wreck of the car, and let its stairs lead into a hall without a way back. See [objTeleporter](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objTeleporter.object.gmx>).
- [x] Let the player walk up to the boss without his weapon, and shut the doors behind him. See [objBoss4](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objBoss4.object.gmx>).
- [x] Let two panthers attack one after the other. Only the trophy hurts them. See [objPanther](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objPanther.object.gmx>) and [objPantherBite](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objPantherBite.object.gmx>).
- [x] Let the bodyguard throw knives and run at the player until a thrown weapon stops her. See [objBodyguard](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objBodyguard.object.gmx>), [objPKillBodyguard](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objPKillBodyguard.object.gmx>), [objBodyguardCrawl](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objBodyguardCrawl.object.gmx>) and [objPBodyguardBash](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objPBodyguardBash.object.gmx>).
- [x] Let the boss shoot, reload, and lose one hand after the other to throwing knives, and then shoot himself. See [objThrowingWeapon](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objThrowingWeapon.object.gmx>).
- [x] Bring the trophy and the knives back when they fall out of reach.
- [x] Let the telephone ring, and open the elevator when the player has the revolver. See [objBossPhone](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objBossPhone.object.gmx>) and [objBossgun](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objBossgun.object.gmx>).
- [x] Play the last scene with the old man and the photograph. See [objOldman](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objOldman.object.gmx>) and [objPicture](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objPicture.object.gmx>).
- [x] Roll the credits over a picture that is drawn into itself again and again. See [objCredits](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objCredits.object.gmx>) and [objSpread](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objSpread.object.gmx>).

## Sixteenth chapter · Safehouse

The player is the biker now. The chapter opens part five with a date that runs back, and has a bar and a restaurant. See [objDateRewind](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objDateRewind.object.gmx>), [rmMCBar](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmMCBar.room.gmx>) and [rmNoodleShop](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmNoodleShop.room.gmx>).

- [x] Go on from the credits to the title of part five, and run the date back from July 23rd to May 13th. June has 30 days here and 31 in GMX.
- [x] Let the biker walk, strike with his cleaver, throw three knives and pick them up again. See [objPlayerBiker](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objPlayerBiker.object.gmx>) and [objThrowingKnife](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objThrowingKnife.object.gmx>).
- [x] Finish people on the floor with his boot, his cleaver or a knife. See [scrMCKill](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrMCKill.gml>).
- [x] Give him his own pictures of death, a helmet that flies off, and the signs for his knives and his motorcycle.
- [x] Let him ask the man in the bar and the one who hides in the restaurant. See [objMCBartender](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objMCBartender.object.gmx>), [objSushiGuy](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objSushiGuy.object.gmx>) and [objBikerSushi](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objBikerSushi.object.gmx>).
- [x] Get on the motorcycle. See [objMCBike](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objMCBike.object.gmx>).
- [x] Swing the curtains of the restaurant. See [objBannerV](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objBannerV.object.gmx>).
- [x] Show the title of the chapter in its own colors, with tips for the biker. See [objMCLevelTitle](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objMCLevelTitle.object.gmx>).
- [x] Add the masks of Rick and Charlie with their powers.

## Seventeenth chapter · Fun & Games

The chapter starts in the flat of the biker and has two floors of an arcade. See [rmMCSequence2](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmMCSequence2.room.gmx>), [rmArcadeDownstairs](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmArcadeDownstairs.room.gmx>) and [rmArcadeUpstairs](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmArcadeUpstairs.room.gmx>).

- [x] Let the telephone in his flat open the way to the motorcycle, and let him put on his helmet there. See [objPimpPhone](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objPimpPhone.object.gmx>) and [objPlayerBikerHouse](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objPlayerBikerHouse.object.gmx>).
- [x] Light both floors of the arcade in changing colors. See [objArcadeLight1](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objArcadeLight1.object.gmx>).
- [x] Add the mask of Brandon.

## Eighteenth chapter · Prank Call

The biker visits the telephone company of Neighbors and meets the first player there. See [rmMCSequence3](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmMCSequence3.room.gmx>), [rmPhoneHomEntranceBiker](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmPhoneHomEntranceBiker.room.gmx>) and [rmPhoneHomUpstairsBiker](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmPhoneHomUpstairsBiker.room.gmx>).

- [x] Show the flat on another morning, with a woman in the bathroom and a bottle in the aquarium. See [objMCDate](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objMCDate.object.gmx>) and [objMCBottle](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objMCBottle.object.gmx>).
- [x] Let the people of the company wander, turn to the biker, back away and die. See [objEmployee](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objEmployee.object.gmx>) and [objWorker](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objWorker.object.gmx>). Here nobody walks through a closed door, and a knife stops everybody.
- [x] Let the executive beg for his life. See [objCEO](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objCEO.object.gmx>).
- [x] Find the address in the computer, and keep the elevators closed until the fight is over. See [objCeoTable](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objCeoTable.object.gmx>) and [objPlayerBikerHack](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objPlayerBikerHack.object.gmx>).
- [x] Let the first player come in, take a golf club and attack, with a checkpoint at the door. See [objPlayerBoss](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objPlayerBoss.object.gmx>). Here he goes around the desk.
- [x] Kick him to the floor and finish him. See [objPlayerBikerKick](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objPlayerBikerKick.object.gmx>).
- [x] Go from the motorcycle to the next chapter without results. See [scrGetRoom](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrGetRoom.gml>).

## Nineteenth chapter · Resolution

The end of the biker has his flat, the house of two janitors, a sewer below it, and a ride into the evening. See [rmMCSequence4](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmMCSequence4.room.gmx>), [rmJanitors](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmJanitors.room.gmx>), [rmHideout](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmHideout.room.gmx>) and [rmBikeEnding](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmBikeEnding.room.gmx>).

- [x] Let a janitor see the biker in the hall and run away, with the view on him. See [objJanitorNotice](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objJanitorNotice.object.gmx>) and [objJanitorFlee](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objJanitorFlee.object.gmx>).
- [x] Let the biker use the computer. Remember a solved puzzle in the profile, because its sentence is the password. See [objJanitorComputer](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objJanitorComputer.object.gmx>) and [objPuzzle](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objPuzzle.object.gmx>).
- [x] Climb down the manhole, and climb up again after the talk. See [objManhole](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objManhole.object.gmx>) and [objLadder](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objLadder.object.gmx>).
- [x] Load the sewer with its water, falls and shadow.
- [x] Let the player pick five questions, or hear the truth with the password. See [objFinalDialogue](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objFinalDialogue.object.gmx>) and [objFinalDialogue2](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objFinalDialogue2.object.gmx>).
- [x] Let the cleaver end both janitors. See [objJanitor](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objJanitor.object.gmx>), [objJanitorDennisDie](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objJanitorDennisDie.object.gmx>) and [objBikerKillJonatan](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objBikerKillJonatan.object.gmx>).
- [x] Let him ride away over an endless road while the names roll, and show the mask of this end. See [objBikeEnding](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objBikeEnding.object.gmx>).
- [x] Add the masks of Louie, Phil and Nigel with their powers. GMX has lost the accents of its French, so they are added again, and it has no French for the man in the secret sewer. See [scrGetMessageFrench](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrGetMessageFrench.gml>).

## Bonus chapter · Highball

The first player again, in a bowling alley with one floor. See [rmHighballer](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmHighballer.room.gmx>).

- [x] Open the chapter together with Showdown, start it with its title, and go back to the title screen without results. See [objLevelSelect](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objLevelSelect.object.gmx>) and [scrCarNextRoom](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrCarNextRoom.gml>).
- [x] Furnish the alley: lanes, booths, tables, the bar, the stage, the karaoke machines, the candles and the curtains, which are walls. See [objHighballCurtain](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objHighballCurtain.object.gmx>) and [objSquareTable](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objSquareTable.object.gmx>).
- [x] Give no gun to the man at the bar. See [objEnemySitDrink](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objEnemySitDrink.object.gmx>).
- [x] End the mission when everybody is dead. See [scrCheckMissionComplete](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrCheckMissionComplete.gml>).
- [x] Let the two men at the pentagram talk after that, and keep the car closed until they are done. See [objSacrifice](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objSacrifice.object.gmx>), [objBrandon](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objBrandon.object.gmx>) and [objWileyWiggins](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objWileyWiggins.object.gmx>).

## Special chapter · Exposed

The first player visits a games fair. The chapter has one room, and no story, date, points or reward. See [rmEurogamer](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/rooms/rmEurogamer.room.gmx>).

- [x] Open the chapter together with Showdown, and start it from the list at once. See [objLevelSelect](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objLevelSelect.object.gmx>).
- [x] Build the stands with their flickering screens, the fences, the bins and the logos on the floor. See [objEuroPodV](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objEuroPodV.object.gmx>), [objEuroFenceV](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objEuroFenceV.object.gmx>) and [objEuroTrash](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/objects/objEuroTrash.object.gmx>).
- [x] Let people see and shoot over the fences, but not through the stands.
- [x] Let the player take the masks of Carl, Earl and Jake from the three dead men in this room. See [scrPlayerPickUp](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrPlayerPickUp.gml>).
- [x] End the mission when everybody is dead. See [scrCheckMissionComplete](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrCheckMissionComplete.gml>).
- [x] Drive from the fair to the title screen without results. See [scrCarNextRoom](<external/HotlineMiami.gmx/Source/GameMaker Studio 1.4/scripts/scrCarNextRoom.gml>).
