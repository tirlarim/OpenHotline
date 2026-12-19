# Room sources

Each room of the game has a JSON file here. The build reads these files and not the rooms of the GMX checkout, so edit and commit them like code. Use the regular build target after edits. The build validates the JSON against the room schema and includes the resulting `.room` files in the application bundle.

To add a room, list it in [`cmake/RoomAssets.cmake`](../../cmake/RoomAssets.cmake) and run the `export_openhotline_rooms` build target. It imports the rooms without a file from the GMX checkout and leaves the other files alone. Until then the build imports such a room directly.

- `bounds` defines room size, and `camera` defines the original view.
- `tile_layers` contains ordered runs of tiles sharing a tileset and draw depth. A tile has a source rectangle, a world position, an X/Y scale and a packed color. Equal-depth tiles draw in file order. Color is a packed integer with red in the low byte and alpha in the high byte. Use `4294967295` for white at full opacity.
- `objects` places existing game object types by name. An instance can override its sprite, initial frame, depth, visibility, solidity or direction. The importer stores effective scale and an optional angle override for objects whose Create event picks an angle.
- `destination` uses a named room ID for a car or staircase. `stair_direction` is the step of the player through the stairs: `y` is `-1` for up and `1` for down, and `x` is `-1` for left and `1` for right.
- `light` has the packed color and the radius of a light in a dark room. `mask` is the mask of a guest in the dream. `exit_barrier` marks a barrier that keeps the player in until the mission is done.
- `clear_color` is the packed color behind the room. Use `0` when no background color is specified.

The importer stops at creation code that has no field here, so a room cannot lose a setting in silence.

`version` is the version of the importer that exported the file. The build rejects a file from an older version, because it can lack settings that the importer reads now. Delete the file, export it again, and take your earlier edits back from `git diff`.

The schema is [room.fbs](../room.fbs). The build bakes the object types and the sprite metadata into a separate catalog. The room files contain the placement data and gameplay settings used by OpenHotline.
