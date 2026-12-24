# Game resources

The JSON files here are the sources of the game data. Edit and commit them like code. The build bakes each one into a FlatBuffer with the schema next to it, so the game parses no text.

| Files | Contents | Schema |
| --- | --- | --- |
| [`rooms/`](rooms/README.md) | The rooms with their tiles and objects | [`room.fbs`](room.fbs) |
| `sprites.json` | Size, origin, collision mask, whether the mask is precise, and number of frames of each sprite | [`catalog.fbs`](catalog.fbs) |
| `objects.json` | Sprite, mask, parent, depth, visibility and solidity of each kind of object | [`catalog.fbs`](catalog.fbs) |
| `fonts.json` | The place of each character in the image of a font | [`catalog.fbs`](catalog.fbs) |
| `sounds.json` | The volume of each sound and the names of the music tracks | [`catalog.fbs`](catalog.fbs) |
| `text/` | The words of the game, one file for each language | [`text.fbs`](text.fbs) |
| `credits.json` | The names of the authors after both stories and on the way out of the game, the same in every language | [`credits.fbs`](credits.fbs) |

A field that is missing in JSON has the default value of the schema. The build stops at unknown fields and wrong types.

The build and the game also check the values: [`DataChecks.cpp`](../src/gmx/DataChecks.cpp) has the limits, such as the number of frames of a sprite and the size of a room. A damaged or a wrong file ends with an error that names it. Read a new kind of baked file only through such a check.

Two more schemas are for files that the game itself writes on the computer of the player: [`settings.fbs`](settings.fbs) and [`progress.fbs`](progress.fbs). These files stay JSON, and the app contains their schemas. Do not rename a field, a chapter or a mask there, because the files of the players have the old names.

Git tracks the media files alongside the JSON data. The media files have the name of their resource: `sprites/sprToken_0.png` is the first frame of `sprToken`, and there are `tilesets/`, `fonts/`, `sounds/` and `music/`. [`PackGame.cpp`](PackGame.cpp) copies the sounds and puts the images into one atlas during the build. A precise mask of GameMaker collides with the opaque pixels of the frame that an object shows, so the packer bakes each frame into a few boxes in the catalog of the sprites: the shape of the furniture in the rooms. An object that plays its frames collides with what all of them show, so a flickering fire or screen does not change its shape. [`MaskShape.cpp`](../src/gmx/MaskShape.cpp) leaves out wires and specks, and fills the notches and gaps into which no body of the game reaches. The frames of `sprTouchRing`, `sprTouchDisc` and `sprTouchIcon` are the buttons of the touch screen. The original game has none, so [`draw_touch_controls.py`](../scripts/draw_touch_controls.py) draws them.

The tracks in `music/` are the Ogg Vorbis files of the original game. [`BakeMusic.mm`](BakeMusic.mm) turns each one into AAC with 256 kbit/s, because iOS (27.2, in the simulator) does not open Ogg Vorbis, and macOS cuts up to 128 frames off a track, which makes its loop shorter. The baked tracks have exactly the length of the originals. They are in `BakedResources/music/` of the build directory. Ninja encodes them on all cores, and again only after a change of the track or of `BakeMusic.mm`.

The atlas is an array texture in `atlas.ktx2`. An array has independent layers of one size, so each layer is a page with many sprites. `atlas.bin` has the place of each image by its name, with the schema [`atlas.fbs`](atlas.fbs). The packer leaves out the transparent edges of an image, and images with the same pixels share one place. `ktx info` and `ktx extract` of the Khronos tools can read the file.

## App icon

[`icons/OpenHotline.png`](icons/OpenHotline.png) is the icon of the app: the picture of Hotline Miami in the library of Steam, a man with a mask. The macOS app of the original game has another one, a man with a battered face, in `HotlineMiami.icns` of the Steam version.

The build turns the PNG file into `OpenHotline.icns` with all sizes that macOS needs, from 16 to 1024 pixels, so the repository has no icns file. It also writes `OpenHotline-iPad.png`, one opaque picture of 1024 pixels, which the iPad build puts into an asset catalog. [`MakeIcon.cpp`](MakeIcon.cpp) repeats or skips whole pixels and never blends them, so the pixel art stays sharp. To change the icon, replace the file with another square PNG and build again. Its sides should be 16 pixels or that times a power of two. The drawing has 16 × 16 large pixels now, so it is sharp and complete in every size.

macOS rounds the corners of the icon in Finder, and in the Dock while the game is closed. The game sets the square picture itself when it starts, see [the workarounds for macOS](../docs/macos-workarounds.md#rounded-icon).

## Disk image

[`packaging/dmg-background.png`](packaging/dmg-background.png) is the background of the window of the disk image that [`make_release.sh`](../scripts/make_release.sh) packs for a release. It has 320 × 200 large pixels, and the palms, the arrow and the letters come from the sprites and fonts of the game. [`dmg-background.svg`](packaging/dmg-background.svg) enlarges it without blending. Finder writes the names of the icons in black or in white, depending on the appearance of the Mac, and the pink under them has enough contrast with both.

## Words

[`text/en.json`](text/en.json) has everything that the player reads: the menus, the hints, the results, and what people say. The C++ code never contains these words and never depends on them. [`text.fbs`](text.fbs) lists the fields. The build stops if a file misses one, so a translation is always complete.

- A name in braces stands for a value or for the name of a key, such as `{points}` or `{look}`. It can move to another place in the sentence.
- Each text in `speeches` is one page on the screen, and `\n` begins a new line. The view has room for two lines.
- The files are UTF-8. The fonts of the original game have only ASCII. A text with any other letter uses the `fallback` of its font in `fonts.json`, which has Cyrillic letters and those of most European languages. That font has a fallback of its own with the Japanese letters, which take one or more pictures, each with the next one as its fallback. A letter comes from the first font that has the whole text, and else from the first font in the chain that has the letter. A question mark stands for a letter that is in none of them.

To add a language, copy the file under the code of the language, such as `text/de.json`, and translate the values. The options of the game offer every language in this directory. The tests check that a translation keeps all values, that its speeches fit into the view, and that the fonts have its letters. The letters of the puzzle, the credits, the command line and the inspector are not part of these files.

## Import from the original game

[`scripts/import_gmx.py`](../scripts/import_gmx.py) is the only code that reads GMX files. It copies resources of the original GameMaker project into these files, and nothing else needs that project afterwards:

```sh
git clone --depth 1 https://github.com/Pi0h1/HotlineMiami.gmx.git external/HotlineMiami.gmx
scripts/import_gmx.py                                   # only the missing media files
scripts/import_gmx.py rmLevel2 sprPizza sndOven         # new resources with everything that they need
```

A room brings its objects and tilesets, and an object brings its ancestors, its sprite and its mask. Sprites, fonts and sounds that only the C++ code names need their own argument. Existing entries stay as they are, so your edits are safe. `--replace` imports them again.

## Import from the Steam version

The Steam version has official translations and fonts with the letters of other alphabets. The GameMaker project does not have them. [`scripts/import_steam.py`](../scripts/import_steam.py) copies them out of the installed game:

```sh
scripts/import_steam.py ru        # the Russian words that text/ru.json does not have yet
scripts/import_steam.py --fonts   # the fallback fonts, with Pillow: python3 -m pip install Pillow
```

The languages are `fr`, `de`, `es`, `pt` (Brazilian), `pl`, `ru` and `ja`. The Steam version also lists Italian, but has only dots in place of its texts. Run the script again after new words in `text/en.json`, and the fonts again after new words in `text/ja.json`: the Japanese fonts take only the letters of that file, and a letter that the Japanese fonts of the Steam version do not have fails the tests. Write such a word in kana, as the official translation does.

The Japanese letters of the small fonts, `fntDescription`, `fntDetails`, `fntDate` and `fntCheckpoint`, do not come from the Steam version. Its letters of 6 to 11 pixels have grey edges, which blur the kanji into blots. The script draws them from the pixel fonts of [PixelMplus](https://github.com/itouhiro/PixelMplus) in [`pixel_fonts/`](pixel_fonts) instead, at 10 and 12 pixels, where every pixel is either empty or full. They have all kanji of JIS levels 1 and 2. `PIXEL_FONTS` in the script says which font gets which file. The M+ FONT LICENSE in the same directory lets anybody copy and change them.

The script finds a translation by the English words, also where the port has corrected a typo of the original, keeps everything that is in the file already, and lists what stays in English. Read the new words before a commit, because the official translations have mistakes. The titles of the chapters and parts stay in English in every language, as in the Steam version. The French that the mask of Phil makes the player hear is the same in every file.
