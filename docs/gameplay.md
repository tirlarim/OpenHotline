# How the game plays

The app shows the logos of Devolver Digital and Dennaton Games and then opens the title screen. **Enter**, **Space**, **Esc** or **LMB** skips a logo. The way back from a game to the title has no logos. Choose with **W** and **S** or the arrow keys and confirm with **Enter**, **Space** or **LMB**.

- **Start game** begins with the tutorial. The title of the first part, the dream, the apartment and The Metro follow.
- **Continue** lists the chapters. Turn the pages with **A** and **D**. The first confirmation shows the best score, the grade, the mask and the letter of a chapter, and the second one starts it. **A** and **D** choose there whether the chapter starts with its story: the dream before The Metro, Tension and Push It, the murder before Trauma, the bar before Safehouse, or the morning before the other chapters. A chapter opens when the one before it is cleared. Highball and Exposed, the two bonus chapters at the end of the list, open together with Showdown and start at once.
- **Options** has the volume, the language and the controls. The game speaks English, French, German, Spanish, Brazilian Portuguese, Polish, Russian and Japanese, and begins with the first of them in the language settings of macOS. Hold **A** or **D** to change the volume of the music or the sounds. The game falls silent while you use another app, unless **Sound in background** is on. As in the original, a boss repeats what he says before his fight after each death of the player. Turn **Less talk** on, and the player hears it only once in a chapter. After that, less than half a second of noise takes its place, as if somebody had rewound a tape. What a boss says between two fights or after the last one always stays, so the player can catch his breath. The controls have a page for each action. Press **Enter** on the pages for walking, finishing, looking, locking and restarting, then press the new keys. A key that is already in use changes places with the old one, and **Esc** cancels. The arrow keys, **Esc**, **Enter** and the mouse buttons stay as they are. Hints in the game name the new keys, and the app remembers everything.
- **Exit game** plays the credits of the musicians and closes the app. Any key skips them. Closing the window quits at once.

With `--room ROOM` the app skips the logos and the title and starts in that room. `ROOM` is a number such as `7`, a name such as `alley`, or a level such as `no-talk`. `--help` lists them all. `--language ru` chooses the language for this run.

`--skip-boss-talk` and `--repeat-boss-talk` turn the line **Less talk** of the options on and off. The game remembers the choice.

The Metro starts at the station entrance. Walk with **WASD** or the **arrow keys**, aim with the **mouse**, and hold **Shift** to look further. Defeat the enemies on the current floor to reveal the stair arrow. Idle and knocked-out enemies count until defeated. Walk into the open stairway to change floors.

Walk into an ordinary door to push it open. Locked doors on the lower floor and in the alley block movement. Door angles and swing speeds persist when leaving and returning to a room.

Enemies patrol or stay at their posts, detect and pursue the player, navigate around walls and lockers using the 16-pixel grid, search after losing sight, and return to their posts. Armed melee enemies attack with the matching GMX animation and collision mask. A successful hit kills the player. Press **R** to retry from the room entry or current inspector trial.

A fast player-driven door swing can knock an enemy out and dislodge its weapon. The enemy recovers after its timer and can retrieve a settled weapon. Punch with **left mouse button** to knock out an enemy. With a club, pipe, bat or knife equipped, the same input swings the weapon and can kill. Hold the button to attack again after the cooldown. Attacks require a forward hit and a clear path to the target.

Lethal hits spill blood and shake the camera. Stains and pools stay on the floor when you return to it. The player wears the rooster mask of Richard and loses it on death. Effects only change the picture and never the outcome of a fight.

Press the **scroll wheel** or **E** with the crosshair over an enemy to lock on to him. The crosshair turns red and stays on him, and the player keeps aiming there while he moves. Press again to release. The lock ends when the enemy falls. The briefcase carrier and the hobo cannot be locked.

Press **Space** near a knocked-out enemy to begin an execution. With fists or a blunt weapon, click the left mouse button again between strikes until the execution finishes. **Space** strikes as well, which the original leaves to the mouse. With a knife, the execution completes automatically. Bullets pass you until the end of an execution, but blows and dogs still kill you. A door that you touch meanwhile swings as if you walked into it, and with bare hands, a knife or a drill your victim moves it too. It can knock out somebody behind it. Space also kills an enemy on his feet right in front of you, from any side. Your weapon falls to the floor, because it takes both hands. Now and then somebody crawls away after a blow. He is out of the fight, and **Space** beside him ends it.

Tap **right mouse button** to pick up a settled weapon within 32 world pixels. If you are holding a weapon, a tap throws it toward the cursor and picks up another nearby weapon if available. Hold the right button for 20 simulation steps (about one third of a second) to drop the held weapon to the side. Fast blunt throws knock out enemies. A knife throw can kill or knock out. Held weapons, enemy corpses, and dropped weapons persist through stair travel.

The downstairs carrier drops a briefcase when defeated. Get close enough to touch it and press **RMB**. Picking up the case drops your weapon and switches to the carrying animation. The stairs stay shut and show no **GO** until you have it. Walk up the stairs with the case. **LMB** still swings the briefcase while carrying it.

On returning with the briefcase, the left train appears at the platform. The camera pans to the train and pauses player input during the arrival. Two doors open, release one fighter each, then close. Defeat both fighters to unlock the car. Walk toward it at the south end of the station. The door opens as you approach and boarding starts on contact. The car lights turn on, it pulls away, and the scene fades to the alley. The player arrives at the alley entrance with the briefcase.

## Tutorial and dream

In the tutorial a man explains the game. Read his words with **LMB**, **Space** or **Enter**, or hold **RMB** to skip them. Kill one person with your fists, the second with the bat from the red room, and the third with the shotgun from the blue one. A colored light and an arrow show the next goal. The shotgun breaks the window to the yellow room, and the bottom of the view shows its rounds.

In the dream, walk up through the door and listen to the three masks. Hold **RMB** to wake up at once. Both rooms are dark except around people and under the spotlights. **R** starts the room again.

## Apartment

The player wakes up at home on April 3rd, 1989. Walk to the answering machine in the living room on the left, face it, and press **LMB**, **RMB** or **Space** to hear the message. Then leave through the front door. A package lies in the corridor. The first press opens it, and the second one takes the mask and the letter with the order. Go down the stairs, leave the house and walk into the car. It stays shut until the player has read the letter. The title of the chapter follows, and The Metro starts.

## Store

A click on the last page of the results opens the store. Walk up to the counter and press **LMB**, **RMB** or **Space** to talk to the clerk. After that he gives the beer on the left shelf away, and the same buttons take it. The car outside is open at any time. It drives home through the city, and the second chapter begins.

## No Talk

The second chapter starts at home on April 8th, 1989. A newsletter lies on the kitchen table. The message on the answering machine is the order, and the car stays shut until the player has heard it. Drive to the building on East 7th Street.

Choose a mask, go up the stairs, kill everybody and return to the car. The enemies here have rifles and shotguns. One bullet kills the player three times out of four, and two always do. Guards who hear a shot come to look, so a quiet weapon attracts fewer of them. Take any gun from the floor with **RMB** and hold **LMB** to fire. Furniture stops people but not bullets. A car stops bullets and thrown weapons too. With a loaded double-barrelled shotgun, **Space** lifts a knocked-out enemy as a shield. He stops bullets from the front, but the player walks and turns slowly, and two hits make the body too heavy to move. **RMB** breaks his neck and lets him go. A letter lies in the kitchen.

The results count for the profile like those of The Metro, with a record of their own. A good one unlocks the mask of Tony. A click on the last page leads to the pizza shop. Talk to the man behind the counter, take the pizza, and drive home to the third chapter.

## Overdose

The third chapter starts at home on April 16th, 1989. Two newspaper cuttings lie on the kitchen counter and on the living room table. Again the message on the answering machine opens the car. Drive to North West 184th Street.

The front door closes behind the player until everybody in the building is dead. Two stairways lead to the upper floor. The yellow walls there are thin: they stop people and thrown weapons, but bullets go through them. Whoever sees the victim comes for the player. Broken windows still block the way. The silenced pistol calls nobody, and it holds a human shield like the double-barrelled shotgun. A pot of boiling water steams in the kitchen. **LMB** pours it over whoever is in front of the player, **Space** over the face of somebody on the floor, and the empty pot is a blunt weapon. A dead man in the living room wears a mask. Face him and tap **RMB** to take it. The letter lies in the bathroom.

A good result unlocks the mask of Aubrey. The video store follows. Talk to the clerk, take the film from his desk, and drive home to the fourth chapter.

## Decadence

The fourth chapter starts at home on April 25th, 1989. A newspaper cutting lies on the kitchen counter, and the message on the phone opens the car. Drive to South West 53rd Place.

Kill everybody on both floors of the villa. A billiard cue lies on the table upstairs. It breaks on the first enemy, the splinter stays in the next one, and each half has its own execution. The letter lies upstairs as well.

On the way back the front door is locked, and the producer waits downstairs. He takes every weapon out of the hands of a player who swings it, and his fists kill. A single bullet only makes him laugh, but a load of shot knocks him down. Arrows show the shotguns. After the second load the player can walk up to him on the floor and finish him, and after the third one he does not get up any more. **R** repeats only this fight. Then talk to the girl, take her in your arms with **RMB**, and carry her to the car.

A good result unlocks the mask of Don Juan. The bar follows. Talk to the barkeeper, wait for the drink, and drive home to the second part of the game.

## Tension

The fifth chapter opens part two. After its title the three masks of the first dream ask four questions, and the player wakes up on May 5th, 1989. A newspaper cutting lies on the living room table, and the message on the phone opens the car. Drive to North East 24th Street.

A dog walks along the walls of the lower floor. It is faster than the player, hears shots, and kills with one bite. Fists, doors and thrown weapons do not hurt it, so use a weapon or a gun.

Upstairs two doors lead to a room with a bomb, and the first move of either one sets it off. Shoot at a door from a distance: the blast comes out of the doorways and kills whoever stands in front of them. The letter lies in this room. Behind it two men with rifles kneel behind barricades. They rise as soon as they see the player, and only a bullet kills them.

A good result unlocks the mask of Graham. The store follows. Most of the time three men threaten a fourth one in front of it. Talk to the clerk, take the bag from the shelf on the right, and drive home to the sixth chapter.

## Full House

The sixth chapter starts at home on May 11th, 1989. The girl is sick in the bathroom. A newspaper cutting lies on the kitchen counter, and the message on the phone opens the car. Drive to South West 104th Street.

Two dogs and many guards wait in the house. A crowbar lies on the red carpet, and a pan in the kitchen upstairs. Both are blunt weapons. The letter lies in the kitchen on the lower floor. The stairs are at the upper end of the long corridor: go up the steps and turn left. STAGE CLEAR on the screen tells that they are open.

The crowbar also opens a secret. When everybody is dead, leave through the front door with it and walk around the house. Behind the kitchen is a manhole: push against it from the right. A man dies in the sewer below, and a mask lies behind him. The ladder leads back after he has spoken. This works only once in a mission.

A good result unlocks the mask of Dennis. The pizza shop follows. Talk to the cook, take the pizza, and drive home to the seventh chapter.

## Clean Hit

The seventh chapter starts at home on May 13th, 1989. A newspaper cutting lies on the kitchen shelf, and the message on the phone opens the car. A janitor cleans the hall. He only looks at the player. Drive to the hotel at North West 151st Place.

Four guns lie on the table in the office on the right. The waiters in the restaurant carry wine and food, but each of them hides an uzi. Two guests sit at the tables and give up when they see the player. Only bullets kill the waiters and the guests. When everybody is dead, step into an elevator and wait until its door closes.

More guards wait in front of the suite and inside, and the last guest sits on the toilet. The letter lies in the suite behind the plants on the right. The suite has two secrets:

- An arrow points to a window in the room on the right. Click next to it: the player drops his weapon, climbs out, and walks along the ledge to the balcony with an MP5. Press down to go there.
- A fire axe hangs in a red case in the corridor. Touch the case and take the axe. It also kills the guest on the toilet.

A good result unlocks the mask of George. The video store follows. Talk to the clerk, take the film from the shelf at the door, and drive home to the eighth chapter.

## Neighbors

The eighth chapter starts at home on May 23rd, 1989. The girl sits on the couch. A newspaper cutting lies on the lower bed, and the message on the phone opens the car. Drive to South East 122nd Street.

The house has four floors. Kill everybody on a floor, and the stairs to the next one open. A red arrow shows the way, and a gray one leads back. A brute walks on every floor: his fists kill, and only bullets stop him. The letter lies on the first floor, in the room to the left of the kitchen.

When everybody on the last floor is dead, the telephone in the bedroom rings after a while. Answer it with a click, go down to the car, and drive to the telephone company.

A biker waits in the office upstairs, and the doors close behind the player. Take a golf club from the bag on the left. The biker attacks with his cleaver and throws it now and then. When it sticks in a wall, he needs some time to pull it out: hit him then. After the second hit he crawls away. Walk up to him with the club to end it. A player who has lost his club finds another one in the bag.

A good result unlocks the mask of Ted. The bar follows. Talk to the barkeeper, take the drink, and drive home to the third part of the game.

## Push It

The ninth chapter opens part three. After its title the three masks of the dreams speak once more, and the player wakes up on May 27th, 1989. The girl sleeps in the other bed, and nothing lies around to read. The message on the phone opens the car. Drive to North East 165th Street.

The club has three floors. Kill everybody on all of them. The entrance comes first: two dogs run around there, and three guards stand on the dance floor. Run through the front door, and it knocks out the man behind it. He drops a bat. Then the stairs on the left lead up and the stairs on the right lead down to the basement. The order of these two floors does not matter. A red arrow leads to the floors where somebody is left, and a gray one to a floor that is clear. When the last one is clear, go back to the car.

The dance floors are half dark, and their lights flash quickly, as in the original. They only change the picture. A man with a bottle sits in a corner of the entrance and of the basement, and another one talks on the phone upstairs. They look harmless, but they draw a weapon as soon as they see the player. The club has two secrets:

- A dead man lies on the dance floor at the entrance and wears a mask. Stand on him and tap **RMB** to take it.
- The letter lies in the basement, in the upper right corner of the dance floor on the right.

A good result unlocks the mask of Rufus. The store follows, but this time a man with a destroyed face lies in front of the counter. Talk to the clerk and listen to the end. He knows nothing about it when you talk to him again. The car is open at any time.

## Crackdown

The tenth chapter starts at home on May 31st, 1989. The player is alone this morning. The message on the phone opens the car. Drive to North East 24th Street.

The house belongs to drug dealers. Kill everybody on the lower floor and go up the stairs on the right. The letter lies in the long corridor upstairs, right next to the locked door.

When ten enemies are left upstairs, a siren starts. When only three are left, the police come: an officer kicks the locked door in, the music changes, and the mission is done. Everybody who is still alive drops his weapon and gives up, except the dog. Now the player has to get out alive.

- Nobody can kill the police. A blow sends an officer to the floor for two to four seconds. A shot or a slammed door only makes him stumble.
- Nine officers search the upper floor. They see the player from any distance, so stay behind walls and closed doors.
- A sniper aims through the three windows of the lower corridor. His red beam kills at once. The wall between two windows is safe.
- The stairs open when the police are in the house. Four more officers wait on the lower floor, and their cars stand in front of it. Run to the car.
- **R** upstairs starts the whole floor again. **R** on the lower floor starts at the stairs, with the police in the house.

A good result unlocks the mask of Rami. The pizza shop follows. Somebody else stands behind the counter, and there is no pizza tonight. The player can talk to him or drive home at once.

## Hot & Heavy

The eleventh chapter starts at home on June 3rd, 1989. No papers lie there this morning, and the message on the phone opens the car. Drive to East 7th Street.

The sauna has four parts: the hall with the car, a left wing, a right wing, and the upper floor. Kill everybody in the hall, and red arrows show the ways to the other three. Choose any order. An arrow turns gray when nobody is left behind it, and the mission ends when all four parts are clear.

- A brute walks in the black karaoke room of the left wing. Only bullets stop him, so bring a gun.
- A dead man lies in the room at the top of the left wing. Stand on him and tap **RMB** to take the mask of Jake.
- The letter lies in the right wing, in the lower left room with a pool, at the wall below the deck chairs.
- Steam fills the hot rooms upstairs. The enemies see through it.

A good result unlocks the mask of Willem. The video store follows. The clerk is tied up, and a stranger sits in his place. Talk to him or leave him alone: he has nothing to give away. Walk back to the car and drive home.

## Deadline

The twelfth chapter starts at home on June 8th, 1989. The girl eats on the couch, and a dead man sits in the kitchen. He speaks to a player who comes near. The message on the phone opens the car. Drive to South East 24th Street.

The office has three floors. Kill everybody on a floor, step into the elevator at its lower end, and wait until the door closes. The elevator goes from the entrance to the second floor, then to the third one, and back to the entrance. The letter lies on the second floor, in the dark room with the projector.

On the way back to the car a van breaks through the front door and runs over whoever stands in its way, so stay out of the middle of the hall. It stops in front of the elevator. Two men get out, and after them three more. Until the first two are dead, the driver shoots at a player who runs back to the elevator. Two of the five are brutes, and the others bring shotguns. Every few seconds the driver throws a burning bottle at the player. Its fire kills everybody except the brutes, and it burns until the end of the fight. When nobody is left, the driver gets out without a weapon. Walk up to him to end it, and then go to the car. **R** repeats only this fight.

A good result unlocks the mask of Peter. The bar follows. A stranger behind the counter sends the player away, so there is no drink this time, and one of the two dead men at a table has something to say on the way out. The car drives home.

## Trauma

Part four begins with the thirteenth chapter, and nothing in it is like the others: no masks, no weapons, no points and no results. The player comes home from the bar. The girl lies dead in the bathroom, and a man with the mask of a rat sits on the couch. Walk up to him. He shoots the player, and there is no other try: **R** leads into a dream.

In the dream the player walks through the dark apartment, past his own body, and listens to the man on the couch for the last time. After that the doors open. The way leads past the stairs to a hospital bed behind the next door. Then the title of the chapter follows.

A doctor and a policeman talk at the bed on July 21st, 1989. When they are gone, the player wakes up and has to leave the hospital unseen. He walks slowly, and the longer he walks, the more the picture leans, glows and doubles. After about four seconds without a rest he gets a headache and cannot move for two seconds. Stand still now and then, and the picture calms down.

- The doctors walk along the walls and see only what is in front of them. The two policemen read newspapers. They look up every few seconds, and they hear everybody who comes close.
- Whoever is seen hears a few words and starts again from the last moment that the game remembers: the bed, the lower ward, or the keycard.
- A policeman sits behind the door of the ward. The red arrow shows another way out: click at the window, go down along the wall to the open window, and click again.
- The keycard lies in the office with the arrow. Click to take it. It opens the locked door across the corridor, so the player can go through the rooms of the staff instead of the long corridor.
- The letter lies in the toilet near the elevator. The elevator is at the right end of the corridor.

On the lower floor the glass doors on the left side lead out. The player walks home with heavy eyelids, and the fourteenth chapter begins.

## Assault

The fourteenth chapter starts on July 22nd, 1989. The player comes home from the hospital in a gown and walks into the hall by himself. Nobody has called. Go up the stairs, walk against the yellow tape of the police until it tears, and go to the bathroom. Click at the laundry basket, and then at the jacket that falls out of it. In his own clothes the player knows where to go. Walk back down and drive to West 25th Street.

The police station has three floors. Kill everybody on a floor, step into the elevator, and wait until the door closes. The elevator goes up floor by floor, and from the third floor it goes back to the entrance. The letter lies in the washroom of the first floor, beside the toilet.

- The police carry rifles, shotguns and night sticks. They can be knocked out and finished on the floor. Nobody gets behind them to cut a throat, and they are no use as a shield.
- The black gates are metal detectors. A gun, a knife or a drill sets off an alarm, and the closest officers come to look. Bare hands, a bat, a billiard cue and a night stick pass.
- An inspector in a brown coat kills with an electric shocker. Blows and slammed doors do nothing to him, so bring a gun. Three of them are on the second floor.
- On the third floor the chief speaks to his men before the elevator opens. He has a gun in each hand, and his office has no door: shoot through the windows. It takes about seven bullets.
- The mask of Richter lies in the laboratory at the top of the third floor, on the right end of the table with the files.

When everybody is dead, take the keys from the table in the upper left room of the third floor. Walk up to the cell at the right side and click to unlock its door. The murderer of the girl sits inside. He talks when the player comes in, and he tells what he knows only after a blow or a shot. Then the files on the table of the laboratory get an arrow. Step on the man on the floor to kill him, or leave him there. Take the files with a click, and the mission is done. The elevator goes back to the entrance and the car. **R** starts the floor again.

A good result unlocks the mask of Zack. Nobody waits in a shop any more, so the next chapter follows the results at once.

## Vengeance

The fifteenth chapter starts at home on July 23rd, 1989. The girl is dead, the flat is in ruins, and nobody calls any more. The files of the police lie on the floor of the living room. Step on them and press **LMB**, **RMB** or **Space** to read them. They name a club on South 86th Street and open the car.

The club of the mafia has three floors, one above the other. Two men wait at the entrance. A monster truck stands in the middle of the second floor, and the third one has a stage, two bars and two rows of modern art. Each of the two upper floors has a brute, and only bullets stop him. The letter lies in the washroom on the third floor.

Nothing on the screen tells that the third floor is clear, as in the original. Go to the double door between the two white panthers. It opens when nobody is left, and the man who runs the club waits behind it. He speaks, falls to the floor and begs. Walk up to him to end it. He waits as long as the player likes, but the stairs stay closed until he is dead. Then go back to the car.

A good result unlocks the mask of Oscar. No shop follows. The title of the last chapter comes right after the results.

## Showdown

The final chapter has no morning. Its title follows the results of the chapter before it, and the game does not tell the street or the date. The player chooses a mask next to the wreck of his car. Two brutes and a man with a double-barrelled shotgun guard the entrance of the mansion. The letter lies in the left room. Only bullets stop the brutes, and the shotgun has two shells. **R** starts again if they are gone. Kill everybody and walk up the stairs.

The boss of the mafia sits behind a desk in the hall. The player walks up to him without his weapon, and the doors close. From here on **R** starts the fights in this hall again, with everything that the boss says. A line in **Options** spares the player the repeats. Arrows show everything that the player needs:

- Two panthers attack, one after the other. Take the trophy from the cabinet on the right side. Only blows with it hurt them. The first blow makes a panther angry. Step back, because it strikes after a moment, and then hit it again. Stay away from the desk, or the bodyguard throws a knife.
- The bodyguard runs at the player with a sword. Wait for her in the open with the trophy in your hands, and throw it at her. Nobody can hide from her knives. When she is on the floor, walk up to her, and again when she crawls away. Then click until she is dead.
- The boss gets up with two submachine guns. Three small knives lie around the bodyguard. Each knife that hits him while he shoots or reloads costs him one hand. He turns slowly, so stand beside the desk. A knife that misses can be picked up again.

The lock works on the panthers, the bodyguard and the boss. A weapon that falls into the pool drifts back to its edge. When the boss has lost, the telephone on his desk rings. Answer it with a click. Then take his revolver, and step into the elevator in the upper left corner.

An old man waits upstairs in front of his balcony. Walk into his room and listen. The rest happens without the player: a shot, a walk to the railing, a cigarette, and a photograph that flies away. The credits follow. **Esc** ends them, and so does a click when the whole list has passed. Then the story of the biker begins. The list of chapters shows no points and no mask for this chapter. In every room of it, the inspector has buttons for the bodyguard, the boss and the old man.

## Safehouse

The fifth part tells the story of the biker, two months earlier. A tape runs back from July 23rd to May 13th, 1989, and then he stands in a bar and shakes the man who brought him into all this. Click through their words, leave through the door at the bottom, and walk into the motorcycle.

The biker plays by his own rules:

- He runs faster and never lets go of his cleaver. **LMB** kills at once, but not a brute.
- **RMB** throws one of his three knives. They kill too, but fly past dogs. A knife that hits somebody is gone. Walk over the others to have them back.
- He takes no other weapons and no hostages. **Space** finishes somebody on the floor in one of three ways. One of them waits for clicks.
- He wears a helmet, so there is no choice of mask and no power.

The restaurant has one floor with ten people. When they are dead, the door of the room in the lower right corner opens. Somebody hides there. Walk up to him, listen, and go back to the motorcycle. A mask lies in the kitchen. Touch it with **RMB**.

A good result unlocks the mask of Rick. The biker finds no letters.

## Fun & Games

The chapter starts in the flat of the biker on May 16th, 1989. Stand behind the desk with the telephone in the living room and press **LMB** or **RMB** to hear the message. The newsletter lies on the glass table. Go down the stairs and out to the motorcycle. He puts on his helmet there.

The arcade has two floors in all colors. Kill everybody below, take the stairs at the top, kill everybody there, and ride away. A good result unlocks the mask of Brandon.

## Prank Call

A week later, on May 23rd, somebody is in the bathroom of the biker, and Jane has left a message. Listen to it as before, go down and ride away.

The way leads to the telephone company from [Neighbors](#neighbors), but this time the biker comes first. Nobody here fights. The people turn to him, back away, and die of one blow or one knife. They bring no points, and you can leave them alone. Take one of the elevators on the first floor, walk around the corridor, and go through the doors at the top into the big office.

The executive begs for his life when you come near. The computer is yours when he is dead: stand behind the desk below the red arrow and press **LMB** or **RMB**. The elevators wait until the end of this visit.

Then the first player comes in. Both chapters tell of the same meeting, and each one has its own end. The biker warns him, the doors close, and he runs to the golf bag for a club. He kills with one blow, but one blow of the cleaver or one knife brings him to his knees. Walk into him to finish him. **R** goes back to the moment when he comes in.

Go down again and out to the motorcycle. This chapter has no points, no results, no mask and no letter. The last chapter of the biker follows at once.

## Resolution

This is the end of the story of the biker. It starts in his flat on May 24th, 1989. Hear the message, go down the stairs, put on the helmet and ride to North 87th Place. The chapter has no enemies, no points and no letter.

A janitor cleans the hall of the house. He sees the biker, smiles and runs away. He leaves through the door on the left, which leads to a workroom. A computer stands at the lower wall there. Step up to it and press **LMB**, **RMB** or **Space**. It asks for a password. A manhole lies in the room below. Walk into it from the right side.

Two janitors wait in the sewer. Walk up to them, and they talk. What they say depends on the password:

- Without it, the biker asks five questions. Choose each of them with the mouse, or with **W** and **S** and **Space**.
- With it, they tell him who they are and what they want. The password is the secret sentence of the [puzzle](#pause). Find the sixteen letters in the chapters of the first player and solve it. Then come back here and use the computer before you climb down. If the biker has tried it before, it lets him try again.

Hold **RMB** to skip an answer. After the talk the biker has his cleaver again, and it is up to you what happens to the two. A mask lies on the table behind them. Touch it with **RMB**. Then climb up the ladder and ride away.

The names of the authors roll below the road. **Esc** ends the ride, and so does a click when the last line stands still. Each of the two ends has a mask of its own: Louie, or Nigel for whoever knew the password. The title screen follows.

## Highball

A bonus chapter with the first player and his masks. It belongs to no day of the story, so it opens in the list of chapters together with Showdown. It starts with its title and a choice of mask.

The whole mission happens on one large floor: a bowling alley with a bar, an arcade, a stage, two karaoke rooms and toilets. Eighteen people are there. The front doors are to the left of the car, behind the corner of the wall. The lanes have no walls at their left side, so the player can walk on them. The curtains and the bar are in the way, but bullets fly over the bar.

Two men chant at a pentagram in the middle, behind a door that never opens. When everybody else is dead and the banner is gone, the view goes to them and they talk. Click through their words. The car waits until they are done. If the player holds a hostage, they wait until he lets go of him.

Walk into the car to end the chapter. There are no results, no reward and no hidden letter. The title screen follows.

## Exposed

This special chapter belongs to no story. It opens together with Showdown, at the end of the list of chapters, and starts at once with its title. The first player is back with his masks. He stands at a games fair, next to his car.

The fair is one wide hall with 17 people, stands full of screens, and a hundred pieces of fence. Nobody climbs over a fence, but everybody sees and shoots over it. A yellow line on the floor marks the way into a stand. The stands with the screens stop bullets.

Five weapons lie around, and so do a few people from the other chapters. Three of the dead still have their masks: Carl between the first stands, Earl at the arcade machines, and Jake beside the logo of the fair. Whoever does not have them yet can take them here with **RMB**.

When everybody is dead, go back to the car. Nobody counts the points here, so the title screen follows without results.

## Masks

The mission starts with a choice of mask. Move with **W** and **S** or the arrow keys and confirm with **Space**, **Enter** or **LMB**. Richard is always available. Rasmus opens with the first good result and makes the hidden letter on the station move. Tony, the reward of No Talk, kills with one punch and finishes an enemy with one blow. Aubrey, the reward of Overdose, finds only guns where a random weapon lies. Don Juan, the reward of Decadence, kills with doors. Graham, the reward of Tension, walks faster. Dennis, the reward of Full House, starts with a knife. George, the reward of Clean Hit, looks twice as far with Shift. Dogs do not attack Ted, the reward of Neighbors, unless they hear a shot. Rufus, the reward of Push It, survives one single bullet. Rami, the reward of Crackdown, finds a third more ammunition in every gun. Willem, the reward of Hot & Heavy, keeps the weapon of an enemy whose throat he cuts. Only guards within 100 pixels hear the shots of Peter, the reward of Deadline. Oscar, the reward of Vengeance, sees almost nothing: only a dim red light in the middle of the view comes and goes. Zack, the reward of Assault, has a third more time for the next kill of a combo. One bullet of Rick, the reward of Safehouse, is always enough. Brandon, the reward of Fun & Games, walks even faster than Graham. Charlie, the mask from the restaurant, finds no guns where a random weapon lies. Louie and Nigel, the masks of the two ends of Resolution, change the enemies and the player: whoever stands sees Louie only within 100 pixels instead of 220, and Nigel walks in the opposite direction. People speak bad French to Phil, the mask from the sewer of the janitors. Earl, the mask of the dead man, survives two single bullets. Jones, the mask from the sewer, spills more blood. Carl, the mask from the club, starts with a drill. It knocks enemies out like a fist, and **Space** kills with it. With Jake, the mask from the sauna, every thrown weapon kills. Richter, the mask from the police station, starts with a silenced Uzi. At the police station Dennis takes a night stick instead of his knife. The masks that the player has not found yet stay black. The game remembers the last choice. **R** restarts a checkpoint with the same mask.

## Hidden letter

A small letter lies on the left platform of the station entrance, past the hall at the top of the steps. It moves when the player is within 32 pixels, or from any distance for a player in the Rasmus mask. Stand on it and tap **RMB** to take it. The game keeps it at once, so it does not return after a death. A trial of the inspector does not change the saved letters.

## Touch controls

The iPad plays with the touch screen, a keyboard, a mouse or a trackpad. A key or the mouse hides the controls of the screen until the next touch. The game stops in the pause menu when it goes into the background. Two thumbs play the game, one in each lower corner.

| Finger | What it does |
| --- | --- |
| Anywhere on the left | Walks. The stick begins under the finger and stays there |
| The large button on the right, with the weapon in your hands | Attacks the nearest enemy in sight. The crosshair lies on him. Pull the finger away from where it landed to aim by hand. Where it does something else, it lights up and shows what: a hand takes, an arrow into a box puts away, a receiver answers the telephone, a bubble speaks, a door opens and a finger uses a machine |
| The button with the hand or the thrown weapon | Takes the weapon at your feet, or throws the one in your hands. Pull to aim the throw. Rest the finger to drop the weapon. It also lights up for the briefcase, a letter or a mask in reach |
| The button with the skull | Finishes an enemy on the floor. It lights up when you stand over one |
| Anywhere else | Turns the player without an attack. Pull to the rim of the stick to look further |
| A tap on an enemy | Locks the aim on him. Tap him again to let him go |
| The button in the top left corner | Pauses, and leads back in the menus. In a room it is a faint shape that shows itself for three seconds after a touch |

Fists and blunt weapons hit when the finger lands. A gun is loud and brings the other enemies, so it fires only when the finger leaves the button: aim first, then let go. Bring the finger back to the middle to keep the shot. **Options → Gun fires** changes this. **On touch**, a gun fires as soon as the finger lands. **At the rim**, it fires while the finger holds the stick of the button at its rim: a smaller pull only aims, the finger must come back inside the ring to stop the fire, and the button turns pink meanwhile. A tap without a pull is a quick shot at the nearest enemy there too. A gun that answers a telephone or opens a door does so as the finger lands and does not fire. The rounds stand below the buttons, in the corner where the original shows them on the left: the left thumb would cover them there.

After a death, a tap anywhere tries again. The menus have no stick: a tap on a line chooses it, and a finger that slides away before it leaves changes its mind. The row of chapters follows the finger: drag it to the side, and the next chapter comes in beside the chosen one. When the finger leaves, the row comes to rest on the nearest chapter, or on the next one in the direction of a quick flick. A tap opens a chapter, and a tap on the lines about its story says whether the chapter starts with it. The pages of the controls and the volume have an arrow on each side, which turns the page or changes the value while the finger rests on it. Talks and cut scenes show nothing but the pause, and the buttons of a fight come back half a second after them, so they do not flash between two lines. In a talk a finger points and clicks like the mouse. The column of masks follows a finger that drags it: the mask in the middle is the chosen one and grows as it comes there, and a quick flick throws the column on. A tap on another mask chooses it, and a tap on the chosen one puts it on. Only a finger that has not slid taps, and only as it leaves, so a finger that lands on a mask to drag the column never puts it on. The finger points at nothing there: no crosshair follows it, and the player does not turn to it behind the masks. A mouse click on a line of a menu chooses it on the Mac too.

The pictures of the buttons are the only sprites that do not come from the original game. [`scripts/draw_touch_controls.py`](../scripts/draw_touch_controls.py) draws them.

## Gamepad

Any gamepad that the system knows plays on the Mac and on the iPad, with the buttons of the original. Its buttons are named here by their place, as on an Xbox pad. The game itself names them as they are on the gamepad that plays: those of Xbox, of PlayStation or of Nintendo. A pad of Nintendo has **A** at the right, so there **A** confirms and **B** goes back, but the actions of a fight keep their places. The gamepad takes over as soon as a button is pressed or a stick is pushed, and hides the controls of the touch screen. A key, the mouse or a touch takes over again. If the gamepad that plays goes away, for example with an empty battery, the game pauses.

| Gamepad | In a room | In the menus |
| --- | --- | --- |
| Left stick | Walks at any angle, always at full speed | Chooses, like the pad |
| Pad | Walks in eight directions | Chooses |
| Right stick | Aims and turns the player. The crosshair stays where the stick leaves it. At home, in shops and in other calm places he turns to where he walks while the stick rests | — |
| Right trigger | Attacks. Hold it to attack again or to fire on. Goes on in talks and in the results | — |
| Left trigger | Takes a weapon or throws the one in your hands. Hold it to drop the weapon beside you, or to skip a talk | — |
| **A** | Finishes an enemy on the floor or takes a human shield. Press it or the right trigger again for each blow. Goes on in talks, tries again after a death | Confirms |
| Click of the right stick | Locks the aim on the enemy in the picture who is nearest to the crosshair, or lets him go | — |
| Left shoulder | Looks further, like **Shift** | — |
| **Start** | Pauses. Tries again after a death | Confirms |
| **B** | — | Goes back |
| **X** | Begins the mission again on the last page of the results | — |

As in the original, the player only turns when the right stick is pushed beyond a third of its way, and the crosshair goes about 300 pixels out. Unlike there, the left stick walks at any angle and not only in eight directions, and the right shoulder is free: the original takes and throws with it as well.

**Options → Controls** shows the buttons of the gamepad instead of the keys while it plays. **Options → Gamepad** gives the five actions of a fight other buttons: attack, take and throw, finish, look further and lock on. Choose an action and press a button or pull a trigger. A button of another action changes places with the old one, so no action loses its button. **Enter**, **Esc** or a click lets the action keep its button. **Start**, the pad, the sticks and **A** and **B** in the menus stay as they are. While the gamepad plays, the hints at the bottom of the first chapter and the prompt after a death name its buttons, such as **LT**, **LB**, **A** and **START**, as the original does. They follow the buttons that the options have chosen. The man in the tutorial explains the gamepad as well, with the words of the original for it. The last page of the results names **A** to go on and **X** to play the mission again.

In the puzzle of the letters, the left stick moves a crosshair, as in the original: 3 pixels in a step, sooner up and down than to the sides. Hold the button of the attack over a letter to carry it, and let go to put it down. **B** or **Back** leaves the puzzle.

## Pause

Press **Esc** to stop the game at any moment, including the results. Choose with **W** and **S** or the arrow keys and confirm with **Space**, **Enter** or **LMB**. **Resume**, or **Esc** again, continues from the same moment. **Restart** begins the mission again from its first room. **Quit** returns to the title screen. The music plays at half volume meanwhile.

**Puzzle** opens after the first hidden letter. Drag the letters with **LMB** into the secret sentence. A letter in its right place starts to shine, and any other one can be moved again. **Esc** returns to the menu. The letters start loose each time until the whole sentence is there once. The game remembers that, and the biker can use it in Resolution. This chapter has one of the sixteen letters.

## Interface

The crosshair replaces the system cursor over the game, and the cursor comes back in the menus. As in the original, it belongs to the player and not to the screen: while he runs, it moves along with him, even if the mouse rests, so a moving aim needs both hands. **Shift** pushes it 1.8 times further out. Behind a human shield and in calm scenes the view rests near the middle of the room, and the crosshair is right under the mouse, so it reaches every edge. It disappears while somebody speaks or the view shows somebody else. The view looks a little ahead to the crosshair in missions. At home, in shops, dreams and scenes it stays where it is, and only **Shift** moves it while the player can walk. The mouse stays inside the window during the game, so a look far ahead does not lose it. **Esc** sets it free. It gains a sign when **Space** can finish an enemy or **RMB** can take a weapon. Points rise from every scoring hit and add up in the top-right corner. Taking a loaded weapon while an armed enemy or a dog sees the player and comes for him gives 60 points, and 60 more for each of them who hunts him. Hints at the bottom show the controls that matter at the moment.

## Sound

Combat, doors, weapons, the train and the car play the original recordings from the app bundle on the default output device. Without an output device the game runs silently, logs a warning, and tries again every second. After a change of the output, such as new headphones, the music goes on where it would be by then. `--no-sound` starts the game without any sound.

The music follows the mission: **Paris2** in the station, **Static** in the alley, **Release** during the fight with the hobo, **Static** after it, **Miami2** on the results and **Daisuke** after the last results page. A track fades out with the picture before it changes with the room. The build turns the original Ogg Vorbis files into [AAC](../resources/README.md), and AVAudioEngine plays it from the app bundle.

## Window size

The game fills a window of any shape with square pixels. It always shows at least the 480 × 270 GMX view, and more of the room in the longer direction. The full-screen pages, such as the title, the results and the credits, fill the window in the same way. The game opens in full screen the first time. After that it opens as it was closed: in full screen, or in a window with the same size and place. `--full-screen` and `--window` choose for one start and change nothing that the game remembers.

In full screen on the Mac the menu bar appears when the mouse touches the top of the screen, as in other apps. It has the About window with the version, **Report a Bug…**, the check for updates, and **Window → Exit Full Screen** (**Ctrl+Cmd+F**). This works wherever the cursor is visible: in the main menu, in the pause and on the full-screen pages. While the crosshair replaces the cursor, the menu bar stays away, so press **Esc** first.

The game avoids a few problems of macOS in full screen, such as purple stripes. After an update of macOS run `./scripts/check_full_screen.sh` and follow [Workarounds for macOS](macos-workarounds.md) to find out whether the game still needs that.

## Frame rate

The simulation advances in fixed steps, 60 per second of real time, because the GMX rules count in steps. Frames follow the refresh rate of the display, such as 120 Hz, and show the motion between the last two steps. Neither rate affects the other.
