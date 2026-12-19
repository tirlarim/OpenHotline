#!/usr/bin/env python3
"""Copy the official translations and the fonts for them from the Steam version of Hotline Miami.

Nothing else in the repository reads the files of the Steam version. Run this again after new words in text/en.json:

    scripts/import_steam.py ru

A text that the translation already has stays as it is, so corrections are safe. The script looks up the others by
their English words. What the Steam version does not have stays in English, and the script lists it.
The fonts with the letters of other alphabets are copied only with --fonts.
"""

import argparse
import json
from pathlib import Path
import re
import struct
import sys
import xml.etree.ElementTree as ElementTree
import zlib

from import_gmx import REPOSITORY, format_json, point, rect

DEFAULT_ARCHIVE = Path.home() / ("Library/Application Support/Steam/steamapps/common/hotline_miami/Hotline Miami.app/Contents/MacOS/"
                                 "HotlineMiamiSteam.app/Contents/Resources/HotlineMiami_GL.wad")
LANGUAGES = {"fr": "French", "pt": "Brazilian", "es": "Spanish", "ru": "Russian", "de": "German", "pl": "Polish", "it": "Italian"}

# For each font of GMX: the international font of the same size, and by how many pixels its baseline has to go down.
FONTS = {
    "fntChapter": ("fntFeatsBig_INT", -3),
    "fntCheckpoint": ("fntCheckpoint_INT", -1),
    "fntCredits": ("fntFeats_INT", -1),
    "fntDate": ("fntDate_INT", -4),
    "fntDescription": ("fntDescription_INT", -2),
    "fntDetails": ("fntDetails_INT", 3),
    "fntFeats": ("fntFeats_INT", -1),
    "fntGrading": ("fntGrading_INT", -2),
    "fntMenu": ("fntMenu_INT", -1),
    "fntPart": ("fntUnlock_INT", -3),
    "fntPointShow": ("fntPointShow_INT", -1),
    "fntScore": ("fntScore_INT", 1),
    "fntScoreUpdate": ("fntScoreUpdate_INT", 1),
    "fntUnlock": ("fntUnlock_INT", -3),
}
# Latin, Cyrillic and the punctuation of both. The fonts also have pictures of gamepad buttons.
ALPHABETS = (range(0x20, 0x250), range(0x400, 0x530), range(0x2010, 0x2123))
# A picture has to fit into a page of the atlas, which has 1024 pixels in each direction.
IMAGE_WIDTH = 512
GLYPH_GAP = 2

# The Steam version names keys in its own way.
KEYS = {"{look}": ("%AIM_CONTROL%", "SHIFT"), "{execute}": ("SPACE",), "{move}": ("%MOVEMENT_KEYS%",)}


class SteamError(Exception):
    """Something that the Steam version does not have."""


class Archive:
    """A WAD file: a list of names with sizes and places, and then the data."""

    def __init__(self, path):
        if not path.is_file():
            raise SteamError(f"There is no file {path}. Install the Steam version, or name its archive with --archive.")
        self.file = path.open("rb")
        data, count = self.numbers(2)
        self.entries = {}
        for _ in range(count):
            name = self.file.read(*self.numbers(1)).decode("latin-1")
            size, place = self.numbers(2)
            self.entries[name] = (data + place, size)

    def numbers(self, count):
        return struct.unpack(f"<{count}I", self.file.read(4 * count))

    def read(self, name):
        if name not in self.entries:
            raise SteamError(f"The Steam version has no file {name}")
        place, size = self.entries[name]
        self.file.seek(place)
        return self.file.read(size)


def read_translations(data):
    """Return the texts of each language by their number. Equal numbers have the same meaning."""

    def number(place):
        return struct.unpack_from("<I", data, place)[0]

    def text(place):
        end = place + 4 + number(place)
        return data[place + 4:end].decode("utf-16-le"), end

    result, place = {}, 8
    for _ in range(number(4)):
        name, place = text(place)
        # The texts follow the number of the language.
        entry = number(place) + 4
        place += 4
        result[name] = {}
        for _ in range(number(0)):
            result[name][number(entry)], entry = text(entry + 4)
    return result


class Translator:
    """Finds a translation by the English text."""

    def __init__(self, english, translated):
        self.lines = [(spaced(english[key]), translated[key]) for key in sorted(english) if key in translated]
        self.words = {}
        for source, target in [*self.lines, *((source.lower(), target) for source, target in self.lines)]:
            # "#" is a line break of GameMaker.
            for words, translation in [(source, target), *zip(source.split("#"), target.split("#"))]:
                self.words.setdefault(words, translation.strip())

    def find(self, text):
        """Prefer the same capital letters, because the menus have some words in both forms."""
        return self.words.get(spaced(text)) or self.words.get(spaced(text).lower())

    def line(self, text):
        """Translate one line, or return None."""
        for names in KEYS.items():
            for name in names[1]:
                found = self.find(text.replace(names[0], name))
                if names[0] in text and found:
                    return found.replace(name, names[0])
        if found := self.find(text):
            return found
        # Translate the words around the values one by one.
        parts = re.split(r"(\{\w+\})", text)
        for index, part in enumerate(parts):
            core = part.strip(' %+"/[]')
            if index % 2 or not re.search(r"[A-Za-z]", core):
                continue
            found = self.find(core)
            if not found:
                return None
            parts[index] = part.replace(core, found)
        return "".join(parts)

    def speech(self, pages):
        """Translate the pages of a speech. The same words can be in several speeches, so look for the whole row."""
        wanted = [spaced(line) for page in pages for line in page.split("\n")]
        rows = [index for index, (words, _) in enumerate(self.lines) if words == wanted[0]]

        def matches(start):
            found, place = {}, start
            for number, words in enumerate(wanted):
                for index in range(place, min(place + 4, len(self.lines))):
                    if self.lines[index][0] == words:
                        found[number], place = self.lines[index][1].strip(), index + 1
                        break
            return len(found), start - place, found

        # Most lines of the speech, with the fewest others between them.
        best = max((matches(row) for row in rows), key=lambda match: match[:2], default=(0, 0, {}))[2]
        result, number, missing = [], 0, False
        for page in pages:
            lines = []
            for line in page.split("\n"):
                translated = best.get(number) or self.line(line)
                missing |= translated is None
                lines.append(line if translated is None else translated)
                number += 1
            result.append("\n".join(lines).rstrip("\n"))
        return result, missing


def spaced(text):
    return re.sub(r"\s+", " ", text).strip()


def translate(english, existing, translator, path=""):
    """Add what the translation misses, in the order of the English file. Return it with the places that stay English."""
    if isinstance(english, dict):
        result, missing = {}, []
        for key, value in english.items():
            result[key], more = translate(value, (existing or {}).get(key), translator, f"{path}/{key}")
            missing += more
        return result, missing
    if existing is not None and not (isinstance(english, list) and isinstance(english[0], dict)):
        return existing, []
    if isinstance(english, str):
        found = translator.line(english)
        return (english, [path]) if found is None else (found, [])
    if isinstance(english[0], dict) or not path.startswith("/speeches"):
        pairs = [translate(value, existing[index] if existing and index < len(existing) else None, translator, f"{path}/{index}")
                 for index, value in enumerate(english)]
        return [value for value, _ in pairs], [place for _, missing in pairs for place in missing]
    speech, missing = translator.speech(english)
    return speech, [path] if missing else []


def write_png(path, width, rows):
    """Write white pixels with the given transparency."""

    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))

    pixels = b"".join(b"\0" + b"".join(b"\xff\xff\xff" + bytes([alpha]) for alpha in row) for row in rows)
    path.write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, len(rows), 8, 6, 0, 0, 0)) +
                     chunk(b"IDAT", zlib.compress(pixels, 9)) + chunk(b"IEND", b""))


def read_font(archive, name):
    """Return the characters of a font with the transparency of their pixels."""
    xml = ElementTree.fromstring(archive.read(f"Fonts/{name}.fnt"))
    common = xml.find("common")
    width, height = int(common.get("scaleW")), int(common.get("scaleH"))
    data = archive.read(f"GL/Fonts/{name}_0.png.phyre")
    # The pixels are at the end of the file and begin with the lowest row.
    channels = 4 if len(data) > 4 * width * height else 1
    start = len(data) - width * height * channels
    for entry in xml.iter("char"):
        character = {key: int(value) for key, value in entry.attrib.items()}
        rows = []
        for y in range(character["y"], character["y"] + character["height"]):
            first = start + ((height - 1 - y) * width + character["x"]) * channels + channels - 1
            rows.append(data[first:first + character["width"] * channels:channels])
        yield character, rows


def import_font(archive, name, down, space):
    """Convert a font to the layout of GMX, where every glyph begins at the same height.

    Return the glyphs, the picture, and how many of its rows lie above the line."""
    characters = [entry for entry in read_font(archive, name) if any(entry[0]["id"] in alphabet for alphabet in ALPHABETS)]
    rise = max(0, *(-down - character["yoffset"] for character, rows in characters if any(map(any, rows))))
    glyphs, image = [], []
    x = y = line = 0
    for character, rows in sorted(characters, key=lambda entry: entry[0]["id"]):
        width = character["width"]
        cell = [bytes(width)] * (character["yoffset"] + down + rise) + rows
        advance = character["xadvance"]
        if character["id"] == ord(" "):
            cell = [bytes(width)] * space["source"]["height"]
            # The smallest fonts have a space of two pixels, which runs the words together.
            advance = max(advance, 4)
        if x + width > IMAGE_WIDTH:
            x, y, line = 0, y + line + GLYPH_GAP, 0
        line = max(line, len(cell))
        image += [bytearray(IMAGE_WIDTH) for _ in range(y + line - len(image))]
        for row, pixels in enumerate(cell):
            image[y + row][x:x + width] = pixels
        glyphs.append({"character": character["id"], "source": rect(x, y, width, len(cell)),
                       "advance": float(advance), "offset": float(character["xoffset"])})
        x += width + GLYPH_GAP
    return glyphs, image, rise


def import_fonts(archive, resources):
    path = resources / "fonts.json"
    fonts = {font["name"]: font for font in json.loads(path.read_text(encoding="utf-8"))["fonts"]}
    for name, (international, down) in FONTS.items():
        font = fonts[name]
        space = next(glyph for glyph in font["glyphs"] if glyph["character"] == ord(" "))
        glyphs, image, rise = import_font(archive, international, down, space)
        fallback = f"{name}International"
        write_png(resources / "fonts" / f"{fallback}.png", IMAGE_WIDTH, image)
        fonts[name] = {"name": name, "fallback": fallback, "glyphs": font["glyphs"]}
        fonts[fallback] = {"name": fallback, **({"rise": rise} if rise else {}), "glyphs": glyphs}
    path.write_text(format_json({"fonts": [fonts[name] for name in sorted(fonts)]}) + "\n", encoding="utf-8")
    print(f"Copied {len(FONTS)} fonts")


def import_text(archive, resources, language):
    translations = read_translations(archive.read("GL/hotline_localization.bin"))
    translator = Translator(translations["English"], translations[LANGUAGES[language]])
    english = json.loads((resources / "text/en.json").read_text(encoding="utf-8"))
    path = resources / f"text/{language}.json"
    existing = json.loads(path.read_text(encoding="utf-8")) if path.is_file() else {}
    result, missing = translate(english, existing, translator)
    path.write_text(json.dumps(result, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    print(f"{path.name}: {len(missing)} texts are still in English")
    for place in missing:
        print(f"  {place}")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("languages", nargs="*", metavar="LANGUAGE", help=f"one of {', '.join(LANGUAGES)}")
    parser.add_argument("--fonts", action="store_true", help="copy the fonts with the letters of other alphabets")
    parser.add_argument("--archive", type=Path, default=DEFAULT_ARCHIVE, help="HotlineMiami_GL.wad of the Steam version")
    parser.add_argument("--resources", type=Path, default=REPOSITORY / "resources", help="the JSON files to extend")
    args = parser.parse_args()
    try:
        for language in args.languages:
            if language not in LANGUAGES:
                raise SteamError(f"There is no language {language}. Choose one of {', '.join(LANGUAGES)}.")
        archive = Archive(args.archive)
        if args.fonts:
            import_fonts(archive, args.resources)
        for language in args.languages:
            import_text(archive, args.resources, language)
    except SteamError as error:
        sys.exit(f"error: {error}")


if __name__ == "__main__":
    main()
