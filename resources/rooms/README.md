# Room sources

Each room of the game has a JSON file here with the schema [room.fbs](../room.fbs). Edit it and use the regular build target. To add a room of the original game, run `scripts/import_gmx.py` with its name. See [the resources](../README.md).

- `bounds` defines room size, and `camera` defines the original view.
- `tile_layers` contains ordered runs of tiles sharing a tileset and draw depth. A tile has a source rectangle, a world position, an X/Y scale and a packed color. Equal-depth tiles draw in file order. Color is a packed integer with red in the low byte and alpha in the high byte. Use `4294967295` for white at full opacity.
- `backgrounds` has pictures behind the tiles. One that `repeats` goes on to both sides and can move with a `speed` in pixels per step, like the road of `rmBikeEnding`. Only the code of that scene moves it.
- `objects` places existing game object types by name. An instance can override its sprite, initial frame, depth, visibility, solidity or direction. The importer stores effective scale and an optional angle override for objects whose Create event picks an angle.
- `destination` is the name of the room that a car or staircase leads to. The importer cannot know it for a car, because GMX decides it at runtime. `stair_direction` is the step of the player through the stairs: `y` is `-1` for up and `1` for down, and `x` is `-1` for left and `1` for right. `stair_shift` moves the player if the stairs of the next room lie at another place.
- `light` has the packed color and the radius of a light in a dark room. `mask` is the mask of a guest in the dream. `exit_barrier` marks a barrier that keeps the player in until the mission is done: `-1` if the way out leads up or to the left, and `1` if it leads down or to the right. `frame_choices` lists the weapons of which a session picks one. `area` is the part of the room that a moving spotlight does not leave.
- `clear_color` is the packed color behind the room. Use `0` when no background color is specified.

The importer stops at creation code that has no field here, so a room cannot lose a setting in silence.

`version` goes up when every room needs a new field. The build rejects files with another version.
