#!/usr/bin/env python3
"""Copy resources of the original GameMaker project into the JSON sources of OpenHotline.

Nothing else in the repository reads GMX files. Run this once for each new resource:

    scripts/import_gmx.py rmLevel2 sprPizza sndOven Paris2.ogg

A room brings its objects and tilesets, and an object brings its ancestors, its sprite and its mask.
Existing entries stay as they are unless --replace is given. Every run also copies the images,
sounds and music that the JSON files name and that are still missing.
"""

import argparse
import json
import math
from pathlib import Path
import re
import shutil
import sys
import xml.etree.ElementTree as ElementTree

REPOSITORY = Path(__file__).resolve().parent.parent
DEFAULT_SOURCE = REPOSITORY / "external/HotlineMiami.gmx/Source/GameMaker Studio 1.4"
# Must match roomVersion in src/gmx/RoomFile.hpp.
ROOM_VERSION = 3
LINE_LENGTH = 200

SHADOW_COLORS = {"c_black": 0xFF000000, "c_dkgray": 0xFF404040, "c_gray": 0xFF808080, "c_ltgray": 0xFFC0C0C0, "c_white": 0xFFFFFFFF}
LIGHT_COLORS = {"c_red": 0xFF0000FF, "c_yellow": 0xFF00FFFF, "c_aqua": 0xFFFFFF00, "c_white": 0xFFFFFFFF}

NUMBER_SETTINGS = {"image_xscale", "image_yscale", "image_angle", "depth", "visible", "solid", "image_index",
                   "direction", "on", "xlimit", "ylimit", "letter", "maskindex", "radius", "offset_x", "offset_y", "turn", "movex", "movey", "dir",
                   "xlimit1", "ylimit1", "xlimit2", "ylimit2", "active"}
NAME_SETTINGS = {"sprite_index", "color", "color1", "color2", "nextroom", "addx", "addy", "image_blend"}
# GMX assigns the first two and never reads them. The lights of the port grow with the story.
STAIRS = ("objTransitioner", "objTeleporter")
# The port has a list of everything that moves, so a room does not have to stop the boss in his chair.
UNUSED_SETTINGS = {"add", "talks", "targetstrength", "image_speed"}
# The footstand of the hotel has this name in the original room, so it stands straight there.
MISSPELLED_SETTINGS = {"image_angel": "image_angle"}


class ResourceError(Exception):
    """A resource that the JSON files cannot describe."""


def parse_code(code):
    """Read the leading assignments of creation code. Return them with the code that needs a GML runtime.

    "y+=2" moves the placement and becomes offset_y. "image_angle=+random(20)" turns it and becomes turn: the angles
    of these placements only make sense with "+=", such as 170 beside neighbors at "170+random(20)"."""
    values = {}
    lines = code.split("\n")
    for index, line in enumerate(lines):
        statement = line.split("//")[0].strip().removesuffix(";").strip()
        if not statement:
            continue
        offset = re.fullmatch(r"([xy])\s*([+-])=\s*(\d+(?:\.\d+)?)", statement)
        if offset:
            values[f"offset_{offset[1]}"] = offset[2].removeprefix("+") + offset[3]
            continue
        turn = re.fullmatch(r"image_angle\s*=\s*\+(.+)", statement)
        if turn:
            values["turn"] = turn[1]
            continue
        key, equal, value = (part.strip() for part in statement.partition("="))
        if not equal or not re.fullmatch(r"[A-Za-z_]\w*", key) or re.search(r"[;{}]", statement):
            return values, "\n".join(lines[index:])
        values[MISSPELLED_SETTINGS.get(key, key)] = value
    return values, ""


def number(text):
    """Read a number or a quotient of two numbers, such as "168/16"."""
    match = re.fullmatch(r"(-?\d+(?:\.\d+)?)(?:\s*/\s*(-?\d+(?:\.\d+)?))?", text or "")
    if not match or (match[2] and float(match[2]) == 0):
        return None
    return float(match[1]) / float(match[2] or 1)


def middle_of_random(text):
    """Read the middle of a random range, such as "270-5+random(10)", so a room looks the same on every visit."""
    term = r"\s*([+-]?)\s*(?:random\(\s*(\d+(?:\.\d+)?)\s*\)|(\d+(?:\.\d+)?))\s*"
    if "random" not in (text or "") or not re.fullmatch(f"{term}(?:(?=[+-]){term})*", text):
        return None
    return sum(float(plain or 0) + float(limit or 0) * 0.5 if sign != "-" else -float(plain or 0) - float(limit or 0) * 0.5
               for sign, limit, plain in re.findall(term, text))


def facing(text):
    """Read the name of an object in a call such as "point_direction(x,y,objWall.x,objWall.y)"."""
    match = re.fullmatch(r"point_direction\(\s*x\s*,\s*y\s*,\s*(\w+)\.x\s*,\s*\1\.y\s*\)", text or "")
    return match[1] if match else None


def choices(text):
    """Read the numbers in a call such as "choose(2,3,4,5)"."""
    match = re.fullmatch(r"choose\(\s*(\d+(?:\s*,\s*\d+)*)\s*\)", text or "")
    return [int(value) for value in match[1].split(",")] if match else None


def angles(text):
    """Read the angles in a call such as "choose(-45,45,135,315)"."""
    match = re.fullmatch(r"choose\(\s*(-?\d+(?:\s*,\s*-?\d+)*)\s*\)", text or "")
    return [float(value) for value in match[1].split(",")] if match else None


def check_settings(name, values, rest):
    """Fail on a setting without a field in room.fbs, so a room cannot lose it in silence."""
    for key, value in values.items():
        if key in NAME_SETTINGS | UNUSED_SETTINGS:
            continue
        if key not in NUMBER_SETTINGS:
            raise ResourceError(f"Unknown setting of {name}: {key}={value}")
        if key == "image_index" and choices(value):
            continue
        if key in ("image_angle", "direction") and facing(value):
            continue
        if key == "image_angle" and angles(value):
            continue
        if number(value) is None and middle_of_random(value) is None:
            raise ResourceError(f"Unreadable setting of {name}: {key}={value}")
    # Stairs have a loop before their destination, and the secret mask belongs to the console versions.
    if rest and name not in (*STAIRS, "objSecretMask"):
        raise ResourceError(f"Unsupported creation code of {name}: {rest}")


def named_color(colors, name, what):
    if name not in colors:
        raise ResourceError(f"Unknown {what} color: {name}")
    return colors[name]


def point(x, y):
    return {"x": float(x), "y": float(y)}


def rect(x, y, width, height):
    return {"x": int(x), "y": int(y), "width": int(width), "height": int(height)}


def defined(name):
    return bool(name) and name != "<undefined>"


class Project:
    """The GMX project that resources come from."""

    def __init__(self, root):
        self.root = root
        if not (root / "HotlineMiami.project.gmx").is_file():
            raise ResourceError(f"There is no GMX project in {root}")

    def read(self, directory, name, kind):
        path = self.root / directory / f"{name}.{kind}.gmx"
        if not path.is_file():
            raise ResourceError(f"The GMX project has no {kind} {name}")
        return ElementTree.parse(path).getroot()

    def neighbor(self, room, step):
        order = [entry.text.split("\\")[-1] for entry in self.read(".", "HotlineMiami", "project").iter("room")]
        return order[order.index(room) + step]

    def sprite(self, name):
        xml = self.read("sprites", name, "sprite")
        value = lambda key: int(xml.findtext(key))
        left, top = value("bbox_left"), value("bbox_top")
        frames = [frame.text for frame in xml.iter("frame")]
        if frames != [f"images\\{name}_{index}.png" for index in range(len(frames))]:
            raise ResourceError(f"The images of {name} do not follow its name")
        sprite = {"name": name, "size": {"width": value("width"), "height": value("height")},
                  "origin": {"x": value("xorig"), "y": value("yorigin")},
                  "mask": rect(left, top, value("bbox_right") + 1 - left, value("bbox_bottom") + 1 - top), "frames": len(frames)}
        # A precise mask collides with the opaque pixels inside the box. The packer bakes their shape.
        if value("colkind") == 0:
            if value("coltolerance") != 0:
                raise ResourceError(f"{name} has a precise mask with a tolerance, which the packer does not know")
            sprite["precise"] = True
        return sprite

    def object(self, name):
        xml = self.read("objects", name, "object")
        result = {"name": name}
        for key, field in (("sprite", "spriteName"), ("mask", "maskName"), ("parent", "parentName")):
            if defined(xml.findtext(field)):
                result[key] = xml.findtext(field)
        if int(xml.findtext("depth")):
            result["depth"] = int(xml.findtext("depth"))
        if not int(xml.findtext("visible")):
            result["visible"] = False
        if int(xml.findtext("solid")):
            result["solid"] = True
        return result

    def font(self, name):
        xml = self.read("fonts", name, "font")
        glyphs = [{"character": int(glyph.get("character")), "source": rect(*(glyph.get(key) for key in "xywh")),
                   "advance": float(glyph.get("shift")), "offset": float(glyph.get("offset"))} for glyph in xml.iter("glyph")]
        return {"name": name, "glyphs": sorted(glyphs, key=lambda glyph: glyph["character"])}

    def sound(self, name):
        return {"name": name, "volume": float(self.read("sound", name, "sound").findtext("volume/volume"))}

    def room(self, name):
        xml = self.read("rooms", name, "room")
        bounds = rect(0, 0, xml.findtext("width"), xml.findtext("height"))
        camera = bounds
        if int(xml.findtext("enableViews")):
            visible = [view for view in xml.iter("view") if int(view.get("visible"))]
            if visible:
                camera = rect(*(visible[0].get(key) for key in ("xview", "yview", "wview", "hview")))
        room = {"version": ROOM_VERSION, "bounds": bounds, "camera": camera}
        if int(xml.findtext("showcolour")):
            room["clear_color"] = int(xml.findtext("colour")) & 0xFFFFFF | 0xFF000000
        room["backgrounds"] = [self.background(item) for item in xml.iter("background")
                               if int(item.get("visible")) and defined(item.get("name"))]
        room["tile_layers"] = self.tile_layers(xml)
        places = {item.get("objName"): (float(item.get("x")), float(item.get("y"))) for item in xml.iter("instance")}
        room["objects"] = [self.placement(name, item, places) for item in xml.iter("instance")]
        return room

    @staticmethod
    def background(item):
        if any(int(item.get(key)) for key in ("vtiled", "vspeed", "stretch")):
            raise ResourceError(f"A room background can only repeat and move sideways: {item.get('name')}")
        background = {"tileset": item.get("name"), "position": point(item.get("x"), item.get("y"))}
        if int(item.get("foreground")):
            background["foreground"] = True
        if int(item.get("htiled")):
            background["repeats"] = True
        if float(item.get("hspeed")):
            background["speed"] = float(item.get("hspeed"))
        return background

    @staticmethod
    def tile_layers(xml):
        layers = []
        for item in xml.iter("tile"):
            if not defined(item.get("bgName")):
                continue
            key = item.get("bgName"), int(item.get("depth"))
            # Merge only consecutive tiles. The drawing order at equal depth can affect the picture.
            if not layers or (layers[-1]["tileset"], layers[-1].get("depth", 0)) != key:
                layers.append({"tileset": key[0], **({"depth": key[1]} if key[1] else {}), "tiles": []})
            layers[-1]["tiles"].append({"source": rect(*(item.get(field) for field in ("xo", "yo", "w", "h"))),
                                        "position": point(item.get("x"), item.get("y")),
                                        "scale": point(item.get("scaleX"), item.get("scaleY")),
                                        "color": int(item.get("colour")) & 0xFFFFFFFF})
        return layers

    def placement(self, room, item, places):
        name, code = item.get("objName"), item.get("code") or ""
        values, rest = parse_code(code)
        check_settings(name, values, rest)
        setting = lambda key: number(values.get(key))
        scale = [setting(f"image_{axis.lower()}scale") for axis in "XY"]
        placement = {"object": name, "position": point(float(item.get("x")) + (setting("offset_x") or 0),
                                                         float(item.get("y")) + (setting("offset_y") or 0)),
                     "scale": point(*(item.get(f"scale{axis}") if value is None else value for axis, value in zip("XY", scale)))}
        blend = values.get("image_blend")
        color = named_color(SHADOW_COLORS, blend, "blend") if blend else int(item.get("colour")) & 0xFFFFFFFF
        if color != 0xFFFFFFFF:
            placement["color"] = color
        rotation = middle_of_random(values.get("image_angle"))
        rotation = float(item.get("rotation")) + (middle_of_random(values.get("turn")) or 0) if rotation is None else rotation
        turns = angles(values.get("image_angle"))
        if turns:
            # Every visit shows the same room, but two neighbors do not always stand alike.
            rotation = turns[int(float(item.get("x")) / 8 + float(item.get("y")) / 8 * 3) % len(turns)]
        # One of the men at the store sets only his direction, but they all look at the same victim.
        target = facing(values.get("image_angle")) or facing(values.get("direction"))
        if target:
            x, y = places[target]
            rotation = round(math.degrees(math.atan2(float(item.get("y")) - y, x - float(item.get("x")))), 2)
        if rotation:
            placement["rotation"] = rotation
        if setting("image_angle") is not None:
            placement["angle_override"] = setting("image_angle")
        if setting("depth") is not None:
            placement["depth"] = int(setting("depth"))
        if "sprite_index" in values:
            placement["sprite"] = values["sprite_index"]
        for key in ("visible", "solid"):
            if setting(key) is not None:
                placement[key] = setting(key) != 0
        if setting("image_index") is not None:
            placement["frame"] = setting("image_index")
        direction = setting("direction") if setting("dir") is None else setting("dir")
        if direction is not None:
            placement["direction"] = direction
        if setting("active") == 0:
            placement["active"] = False
        if setting("on") == 0:
            placement["train_door_opens"] = True
        if choices(values.get("image_index")):
            placement["frame_choices"] = choices(values["image_index"])
        limit = setting("ylimit") or setting("xlimit")
        if limit:
            # With a positive limit the player comes from above or from the left.
            placement["exit_barrier"] = -1 if limit > 0 else 1
        area = [setting(key) for key in ("xlimit1", "ylimit1", "xlimit2", "ylimit2")]
        if any(limit is not None for limit in area):
            if None in area:
                raise ResourceError(f"The area of {name} needs four limits")
            left, top, right, bottom = area
            placement["area"] = rect(left, top, right - left, bottom - top)
        if setting("letter"):
            placement["letter"] = int(setting("letter"))
        for key, field in (("color1", "shadow_start"), ("color2", "shadow_end")):
            shadow = named_color(SHADOW_COLORS, values.get(key, "c_black"), "shadow")
            if shadow != SHADOW_COLORS["c_black"]:
                placement[field] = shadow
        if name in STAIRS:
            placement.update(self.stairs(room, code))
        # The last elevators of the hospital and of the game only let the player in, so they have no other room.
        if name in ("objElevator", "objHospitalElevator") and "nextroom" in values:
            placement["destination"] = self.next_room(room, values["nextroom"])
            placement["stair_shift"] = point(setting("movex"), setting("movey"))
        if name == "objLight":
            placement["light"] = {"color": named_color(LIGHT_COLORS, values.get("color"), "light"),
                                  "radius": setting("radius") or 96.0}
        if setting("maskindex"):
            placement["mask"] = int(setting("maskindex"))
        return placement

    def next_room(self, room, name):
        """Read the name of a room, or of the one before or after this one in the project."""
        steps = {"room_next(room)": 1, "room_previous(room)": -1}
        return self.neighbor(room, steps[name]) if name in steps else name

    def stairs(self, room, code):
        """Read the assignments on both sides of the loop that widens the trigger."""
        values, _ = parse_code("\n".join(line for line in code.split("\n") if not line.strip().startswith("while")))
        if "nextroom" not in values:
            return {}
        stairs = {"destination": self.next_room(room, values["nextroom"]),
                  "stair_direction": point(number(values.get("addx", "0")), number(values.get("addy", "0")))}
        if "movex" in values or "movey" in values:
            stairs["stair_shift"] = point(number(values.get("movex", "0")), number(values.get("movey", "0")))
        return stairs


def format_json(value, indent=0):
    """Write a value on one line if it fits, so each tile, object and glyph has a line of its own."""
    line = json.dumps(value, ensure_ascii=False, allow_nan=False)
    nested = any(isinstance(entry, list) for entry in (value.values() if isinstance(value, dict) else value)) \
        if isinstance(value, (dict, list)) else False
    if not isinstance(value, (dict, list)) or not value or (isinstance(value, dict) and indent and not nested and len(line) <= LINE_LENGTH):
        return line
    inner = " " * (indent + 2)
    if isinstance(value, dict):
        body = ",\n".join(f"{inner}{json.dumps(key)}: {format_json(entry, indent + 2)}" for key, entry in value.items())
        return f"{{\n{body}\n{' ' * indent}}}"
    body = ",\n".join(f"{inner}{format_json(entry, indent + 2)}" for entry in value)
    return f"[\n{body}\n{' ' * indent}]"


class Sources:
    """The JSON files of the repository."""

    KINDS = ("sprites", "objects", "fonts", "sounds")

    def __init__(self, root):
        self.root = root
        self.entries = {kind: {entry["name"]: entry for entry in self.load(kind)} for kind in self.KINDS}
        # The tracks have no settings, so sounds.json has only their names.
        self.music = set(self.load("sounds", "music"))
        self.changed = set()
        self.new_rooms = {}

    def load(self, kind, key=None):
        path = self.root / f"{kind}.json"
        return json.loads(path.read_text(encoding="utf-8")).get(key or kind, []) if path.is_file() else []

    def put(self, kind, entry):
        self.entries[kind][entry["name"]] = entry
        self.changed.add(kind)

    def save(self):
        """Write all changes at the end, so an error leaves the files as they were."""
        for name, room in self.new_rooms.items():
            (self.root / "rooms").mkdir(parents=True, exist_ok=True)
            (self.root / "rooms" / f"{name}.json").write_text(format_json(room) + "\n", encoding="utf-8")
        for kind in self.changed:
            document = {kind: [self.entries[kind][name] for name in sorted(self.entries[kind])]}
            if kind == "sounds":
                document["music"] = sorted(self.music)
            (self.root / f"{kind}.json").write_text(format_json(document) + "\n", encoding="utf-8")


class Importer:
    def __init__(self, project, sources, replace):
        self.project = project
        self.sources = sources
        self.replace = replace
        self.seen = set()

    def add(self, name):
        """Import a resource with everything that it needs. The prefix of the name tells its kind."""
        if name in self.seen:
            return
        self.seen.add(name)
        if name.endswith(".ogg"):
            self.sources.music.add(name.removesuffix(".ogg"))
            self.sources.changed.add("sounds")
            return
        prefixes = {"rm": self.add_room, "obj": self.add_object, "spr": self.add_sprite, "spl": self.add_sprite, "fnt": self.add_font, "snd": self.add_sound}
        for prefix, action in prefixes.items():
            if name.startswith(prefix):
                action(name)
                return
        raise ResourceError(f"Unknown kind of resource: {name}")

    def keep(self, kind, name):
        return name in self.sources.entries[kind] and not self.replace

    def add_sprite(self, name):
        if not self.keep("sprites", name):
            self.sources.put("sprites", self.project.sprite(name))

    def add_font(self, name):
        if not self.keep("fonts", name):
            self.sources.put("fonts", self.project.font(name))

    def add_sound(self, name):
        if not self.keep("sounds", name):
            self.sources.put("sounds", self.project.sound(name))

    def add_object(self, name):
        if not self.keep("objects", name):
            self.sources.put("objects", self.project.object(name))
        entry = self.sources.entries["objects"][name]
        for key in ("parent", "sprite", "mask"):
            if key in entry:
                self.add(entry[key])

    def add_room(self, name):
        path = self.sources.root / "rooms" / f"{name}.json"
        if path.is_file() and not self.replace:
            room = json.loads(path.read_text(encoding="utf-8"))
        else:
            room = self.sources.new_rooms[name] = self.project.room(name)
            for placement in room["objects"]:
                if placement["object"] == "objPlayerCarEnter":
                    print(f"{path}: add the destination of objPlayerCarEnter. GMX decides it at runtime.")
        for placement in room["objects"]:
            # One object of the video store has the prefix of a sprite.
            self.add_object(placement["object"])
            if "sprite" in placement:
                self.add(placement["sprite"])


def media(sources):
    """List the files that the JSON sources name, with their places in the GMX project."""
    for sprite in sources.entries["sprites"].values():
        for frame in range(sprite["frames"]):
            yield f"sprites/{sprite['name']}_{frame}.png", "sprites/images"
    for name in sources.entries["fonts"]:
        yield f"fonts/{name}.png", "fonts"
    for name in sources.entries["sounds"]:
        yield f"sounds/{name}.wav", "sound/audio"
    tilesets = set()
    for path in (sources.root / "rooms").glob("*.json"):
        room = json.loads(path.read_text(encoding="utf-8"))
        tilesets |= {layer["tileset"] for layer in room["tile_layers"] + room["backgrounds"]}
    for name in sorted(tilesets):
        yield f"tilesets/{name}.png", "background/images"
    for name in sorted(sources.music):
        yield f"music/{name}.ogg", "datafiles"


def copy_media(project, sources):
    copied = 0
    for file, directory in media(sources):
        output = sources.root / file
        if output.is_file():
            continue
        original = project.root / directory / output.name
        if not original.is_file():
            raise ResourceError(f"The GMX project has no file {original}")
        output.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(original, output)
        copied += 1
    return copied


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("names", nargs="*", help="rooms, objects, sprites, fonts and sounds by their GMX names, and music files")
    parser.add_argument("--source", type=Path, default=DEFAULT_SOURCE, help="the GameMaker Studio 1.4 directory")
    parser.add_argument("--resources", type=Path, default=REPOSITORY / "resources", help="the JSON files to extend")
    parser.add_argument("--replace", action="store_true", help="import again what the JSON files already have")
    args = parser.parse_args()
    try:
        project = Project(args.source)
        sources = Sources(args.resources)
        importer = Importer(project, sources, args.replace)
        for name in args.names:
            importer.add(name)
        sources.save()
        print(f"Changed: {', '.join(sorted(sources.changed)) or 'no definitions'}. Copied {copy_media(project, sources)} media files.")
    except ResourceError as error:
        sys.exit(f"error: {error}")


if __name__ == "__main__":
    main()
