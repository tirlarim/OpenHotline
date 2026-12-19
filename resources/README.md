# Game resources

The JSON files here are the sources of the game data. Edit and commit them like code. The build bakes each one into a FlatBuffer with the schema next to it, so the game parses no text.

| Files | Contents | Schema |
| --- | --- | --- |
| [`rooms/`](rooms/README.md) | The rooms with their tiles and objects | [`room.fbs`](room.fbs) |
| `sprites.json` | Size, origin, collision mask and number of frames of each sprite | [`catalog.fbs`](catalog.fbs) |
| `objects.json` | Sprite, mask, parent, depth, visibility and solidity of each kind of object | [`catalog.fbs`](catalog.fbs) |
| `fonts.json` | The place of each character in the image of a font | [`catalog.fbs`](catalog.fbs) |
| `sounds.json` | The volume of each sound and the names of the music tracks | [`catalog.fbs`](catalog.fbs) |
| `text/` | The words of the game, one file for each language | [`text.fbs`](text.fbs) |

A field that is missing in JSON has the default value of the schema. The build stops at unknown fields and wrong types.

Git tracks the media files alongside the JSON data. The media files have the name of their resource: `sprites/sprToken_0.png` is the first frame of `sprToken`, and there are `tilesets/`, `fonts/`, `sounds/` and `music/`. [`PackGame.cpp`](PackGame.cpp) copies the sounds and puts the images into one atlas during the build.

The atlas is an array texture in `atlas.ktx2`. An array has independent layers of one size, so each layer is a page with many sprites. `atlas.bin` has the place of each image by its name, with the schema [`atlas.fbs`](atlas.fbs). The packer leaves out the transparent edges of an image, and images with the same pixels share one place. `ktx info` and `ktx extract` of the Khronos tools can read the file.

## Words

[`text/en.json`](text/en.json) has everything that the player reads: the menus, the hints, the results, and what people say. The C++ code never contains these words and never depends on them. [`text.fbs`](text.fbs) lists the fields. The build stops if a file misses one, so a translation is always complete.

- A name in braces stands for a value or for the name of a key, such as `{points}` or `{look}`. It can move to another place in the sentence.
- Each text in `speeches` is one page on the screen, and `\n` begins a new line. The view has room for two lines.
- The files are UTF-8. A letter that a font in `fonts.json` does not have becomes a question mark. The fonts of the original game have only ASCII.

To add a language, copy the file under the code of the language, such as `text/ru.json`, and translate the values. `App.cpp` names the language that the game loads. The letters of the puzzle, the names of the musicians, the command line and the inspector are not part of these files.

## Import from the original game

[`scripts/import_gmx.py`](../scripts/import_gmx.py) is the only code that reads GMX files. It copies resources of the original GameMaker project into these files, and nothing else needs that project afterwards:

```sh
git clone --depth 1 https://github.com/Pi0h1/HotlineMiami.gmx.git external/HotlineMiami.gmx
scripts/import_gmx.py                                   # only the missing media files
scripts/import_gmx.py rmLevel2 sprPizza sndOven         # new resources with everything that they need
```

A room brings its objects and tilesets, and an object brings its ancestors, its sprite and its mask. Sprites, fonts and sounds that only the C++ code names need their own argument. Existing entries stay as they are, so your edits are safe. `--replace` imports them again.
