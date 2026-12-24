#!/usr/bin/env python3
"""Copy the official translations and the fonts for them from the Steam version of Hotline Miami.

Nothing else in the repository reads the files of the Steam version. Run this again after new words in text/en.json:

    scripts/import_steam.py ru

A text that the translation already has stays as it is, so corrections are safe. The script looks up the others by
their English words. What the Steam version does not have stays in English, and the script lists it.
The fonts with the letters of other alphabets are copied only with --fonts, which needs Pillow. Run it after a change
of text/ja.json, because the Japanese fonts take only the letters of that file.
"""

import argparse
import difflib
import json
from pathlib import Path
import re
import struct
import sys
import xml.etree.ElementTree as ElementTree

from import_gmx import REPOSITORY, format_json, rect

DEFAULT_ARCHIVE = Path.home() / ("Library/Application Support/Steam/steamapps/common/hotline_miami/Hotline Miami.app/Contents/MacOS/"
                                 "HotlineMiamiSteam.app/Contents/Resources/HotlineMiami_GL.wad")
# The Italian of the Steam version is a stub: dots in place of most texts.
LANGUAGES = {"fr": "French", "pt": "Brazilian", "es": "Spanish", "ru": "Russian", "de": "German", "pl": "Polish", "ja": "Japanese"}
# The name of each language in the language itself, for the options of the game.
NAMES = {"fr": "FRANÇAIS", "pt": "PORTUGUÊS", "es": "ESPAÑOL", "ru": "РУССКИЙ", "de": "DEUTSCH", "pl": "POLSKI", "ja": "日本語"}
# Lines that the port has corrected count as the same if this share of their letters stays.
SIMILARITY = 0.8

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
# The small Japanese fonts of the Steam version are drawn with grey edges, which blurs the kanji into blots. These get
# their letters from pixel fonts instead, at a size where every pixel is sharp: the file in pixel_fonts/ and the size.
PIXEL_FONTS = {
    "fntDescription": ("PixelMplus10-Regular.ttf", 10),
    "fntDetails": ("PixelMplus10-Regular.ttf", 10),
    "fntDate": ("PixelMplus10-Bold.ttf", 10),
    "fntCheckpoint": ("PixelMplus12-Bold.ttf", 12),
}
# Latin, Cyrillic and the punctuation of both. The fonts also have pictures of gamepad buttons.
ALPHABETS = (range(0x20, 0x250), range(0x400, 0x530), range(0x2010, 0x2123))
# A picture has to fit into a page of the atlas, which has 1024 pixels in each direction. A font with more letters
# gets more pictures.
IMAGE_WIDTH = 512
PAGE_HEIGHT = 1024
GLYPH_GAP = 2

# The Steam version names keys in its own way.
KEYS = {"{look}": ("%AIM_CONTROL%", "SHIFT"), "{execute}": ("SPACE",), "{move}": ("%MOVEMENT_KEYS%",)}
# And the buttons of a gamepad. The character is a picture of the A.
BUTTONS = {"%ATTACK_CONTROL%": "{attack}", "%THROW_CONTROL%": "{take}", "%LOCK_CONTROL%": "{lock}", "\x08": "{execute}"}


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
        self.lines = [(spaced(with_buttons(english[key])), cleaned(translated[key])) for key in sorted(english) if key in translated]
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
        rows = [index for index, (words, _) in enumerate(self.lines) if similar(words, wanted[0])]

        def matches(start):
            found, place = {}, start
            for number, words in enumerate(wanted):
                for index in range(place, min(place + 4, len(self.lines))):
                    if similar(self.lines[index][0], words):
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


def cleaned(text):
    """The Japanese breaks lines with a wide "＃", some texts name keys in their own way, and some have invisible spaces."""
    for old, new in (("＃", "#"), ("%MOVEMENT_KEYS%", "{move}"), ("%AIM_CONTROL%", "{look}"), ("\u200b", "")):
        text = text.replace(old, new)
    return with_buttons(text)


def with_buttons(text):
    for old, new in BUTTONS.items():
        text = text.replace(old, new)
    return text


def spaced(text):
    return re.sub(r"\s+", " ", text).strip()


def similar(steam, port):
    """The port has corrected typos and capital letters of the original, such as "capable off" or "dirtywork"."""
    if steam == port:
        return True
    letters = [re.sub(r"[^a-z0-9]", "", text.lower()) for text in (steam, port)]
    return all(letters) and difflib.SequenceMatcher(None, *letters).ratio() >= SIMILARITY


def translate(english, existing, translator, path=""):
    """Add what the translation misses, in the order of the English file. Return it with the places that stay English."""
    # The French of the mask of Phil is the same in every language.
    if path == "/french":
        return english, []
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


def pillow():
    """Load Pillow only for the fonts, so the translations need nothing but Python."""
    try:
        from PIL import Image
    except ImportError as error:
        raise SteamError("The fonts need Pillow. Install it with: python3 -m pip install Pillow") from error
    return Image


def read_font(archive, name):
    """Return the characters of a font and the transparency of its picture."""
    xml = ElementTree.fromstring(archive.read(f"Fonts/{name}.fnt"))
    size = tuple(int(xml.find("common").get(key)) for key in ("scaleW", "scaleH"))
    data = archive.read(f"GL/Fonts/{name}_0.png.phyre")
    # The pixels are at the end of the file and begin with the lowest row.
    pixels = size[0] * size[1]
    mode = "RGBA" if len(data) > 4 * pixels else "L"
    image = pillow()
    picture = image.frombytes(mode, size, data[-pixels * len(mode):]).transpose(image.Transpose.FLIP_TOP_BOTTOM)
    characters = [{key: int(value) for key, value in entry.attrib.items()} for entry in xml.iter("char")]
    return characters, picture.getchannel(mode[-1])


def read_base(archive, name):
    """The distance from the top of a line to the line of the letters."""
    return int(ElementTree.fromstring(archive.read(f"Fonts/{name}.fnt")).find("common").get("base"))


def draw_font(path, size, wanted):
    """Draw the wanted letters and the space of a pixel font like read_font, and return its base like read_base.

    The pixel fonts are drawn on a grid of whole pixels, so the letters come without grey edges at this size."""
    image = pillow()
    from PIL import ImageDraw, ImageFont
    font = ImageFont.truetype(str(path), size)
    ascent, descent = font.getmetrics()
    # A letter that the font does not have looks like this one from the private area.
    missing = bytes(font.getmask(chr(0xE000), mode="1"))
    characters, letters = [], []
    for letter in sorted(wanted | {ord(" ")}):
        if letter != ord(" ") and bytes(font.getmask(chr(letter), mode="1")) == missing:
            continue
        # Some letters reach above the ascent of the font, so the canvas has room around the letter.
        canvas = image.new("L", (3 * size, 3 * size))
        draw = ImageDraw.Draw(canvas)
        draw.fontmode = "1"
        draw.text((size, size), chr(letter), font=font, fill=255)
        box = canvas.getbbox() or (size, size, size + 1, size + 1)
        letters.append(canvas.crop(box))
        characters.append({"id": letter, "width": box[2] - box[0], "height": box[3] - box[1], "xoffset": box[0] - size, "yoffset": box[1] - size,
                           "xadvance": round(font.getlength(chr(letter)))})
    picture = image.new("L", (sum(letter.width for letter in letters), max(letter.height for letter in letters)))
    x = 0
    for character, letter in zip(characters, letters):
        picture.paste(letter, (x, 0))
        character.update(x=x, y=0)
        x += letter.width
    return (characters, picture), ascent


def import_font(archive, name, down, space, wanted=None, drawn=None):
    """Convert a font to the layout of GMX, where every glyph begins at the same height.

    Take the letters of ALPHABETS, or only the wanted ones. Return pages that each fit into a page of the atlas, every
    one with its glyphs, its picture and how many of its rows lie above the line. Each page has the space. The letters
    come from the archive, or from drawn, which draw_font returns."""
    characters, picture = drawn or read_font(archive, name)
    letters = []
    for character in sorted(characters, key=lambda entry: entry["id"]):
        if character["id"] == ord(" ") or (character["id"] in wanted if wanted else any(character["id"] in alphabet for alphabet in ALPHABETS)):
            left, top = character["x"], character["y"]
            letters.append((character, picture.crop((left, top, left + character["width"], top + character["height"]))))
    space_letter = next(entry for entry in letters if entry[0]["id"] == ord(" "))
    rise = max(0, *(-down - character["yoffset"] for character, letter in letters if letter.getbbox()))
    pages, current = [], None
    for character, letter in letters:
        if character["id"] == ord(" ") and current is not None:
            continue
        above = max(0, character["yoffset"] + down + rise)
        height = above + letter.height
        advance = character["xadvance"]
        if character["id"] == ord(" "):
            height = space["source"]["height"]
            # The smallest fonts have a space of two pixels, which runs the words together.
            advance = max(advance, 4)
        if current is None or current["x"] + letter.width > IMAGE_WIDTH:
            if current is not None:
                current.update(x=0, y=current["y"] + current["line"] + GLYPH_GAP, line=0)
            if current is None or current["y"] + height > PAGE_HEIGHT:
                current = {"glyphs": [], "places": [], "x": 0, "y": 0, "line": 0}
                pages.append(current)
                if character["id"] != ord(" "):
                    # Every page needs a space for the height of its lines.
                    space_glyph = {"character": ord(" "), "source": rect(0, 0, space_letter[1].width, space["source"]["height"]),
                                   "advance": float(max(space_letter[0]["xadvance"], 4)), "offset": float(space_letter[0]["xoffset"])}
                    current["glyphs"].append(space_glyph)
                    current["places"].append((space_letter[1], (0, 0)))
                    current.update(x=space_letter[1].width + GLYPH_GAP, line=space["source"]["height"])
                    if current["x"] + letter.width > IMAGE_WIDTH:
                        current.update(x=0, y=current["line"] + GLYPH_GAP, line=0)
        current["line"] = max(current["line"], height)
        current["places"].append((letter, (current["x"], current["y"] + above)))
        current["glyphs"].append({"character": character["id"], "source": rect(current["x"], current["y"], letter.width, height),
                                  "advance": float(advance), "offset": float(character["xoffset"])})
        current["x"] += letter.width + GLYPH_GAP
    image = pillow()
    result = []
    for page in pages:
        transparency = image.new("L", (IMAGE_WIDTH, page["y"] + page["line"]))
        for letter, place in page["places"]:
            transparency.paste(letter, place)
        picture = image.new("RGBA", transparency.size, "white")
        picture.putalpha(transparency)
        result.append((page["glyphs"], picture, rise))
    return result


def japanese_letters(resources, fonts):
    """The letters of text/ja.json that neither a font of GMX nor an international font has."""
    text = (resources / "text/ja.json").read_text(encoding="utf-8") if (resources / "text/ja.json").is_file() else ""
    known = {glyph["character"] for font in fonts.values() for glyph in font["glyphs"]}
    return {ord(letter) for letter in text if ord(letter) > 0x7f and ord(letter) not in known} - {0x2014}


def import_fonts(archive, resources):
    path = resources / "fonts.json"
    fonts = {font["name"]: font for font in json.loads(path.read_text(encoding="utf-8"))["fonts"]}
    # The pages of an older import go first, so a font with fewer pages leaves none behind.
    for name in [name for name in fonts if re.search(r"Japanese\d*$", name)]:
        del fonts[name]
        (resources / "fonts" / f"{name}.png").unlink(missing_ok=True)
    pictures = []
    for name, (international, down) in FONTS.items():
        font = fonts[name]
        space = next(glyph for glyph in font["glyphs"] if glyph["character"] == ord(" "))
        [(glyphs, image, rise)] = import_font(archive, international, down, space)
        fallback = f"{name}International"
        pictures.append((fallback, image))
        fonts[name] = {"name": name, "fallback": fallback, "glyphs": font["glyphs"]}
        fonts[fallback] = {"name": fallback, **({"rise": rise} if rise else {}), "glyphs": glyphs}
    wanted = japanese_letters(resources, fonts)
    for name, (international, down) in FONTS.items():
        space = next(glyph for glyph in fonts[name]["glyphs"] if glyph["character"] == ord(" "))
        japanese = international.replace("_INT", "_JP")
        drawn = None
        if name in PIXEL_FONTS:
            file, size = PIXEL_FONTS[name]
            drawn, base = draw_font(resources / "pixel_fonts" / file, size, wanted)
        else:
            base = read_base(archive, japanese)
        # The Japanese letters stand on the same line as the international ones.
        pages = import_font(archive, japanese, down + read_base(archive, international) - base, space, wanted, drawn) if wanted else []
        previous = fonts[f"{name}International"]
        for number, (glyphs, image, rise) in enumerate(pages):
            page = f"{name}Japanese{number + 1 if number else ''}"
            pictures.append((page, image))
            previous["fallback"] = page
            fonts[page] = previous = {"name": page, **({"rise": rise} if rise else {}), "glyphs": glyphs}
    for name, image in pictures:
        image.save(resources / "fonts" / f"{name}.png", optimize=True)
    path.write_text(format_json({"fonts": [fonts[name] for name in sorted(fonts)]}) + "\n", encoding="utf-8")
    print(f"Copied {len(FONTS)} fonts, {len(wanted)} Japanese letters in {len(pictures) - len(FONTS)} more pictures")


def import_text(archive, resources, language):
    translations = read_translations(archive.read("GL/hotline_localization.bin"))
    translator = Translator(translations["English"], translations[LANGUAGES[language]])
    english = json.loads((resources / "text/en.json").read_text(encoding="utf-8"))
    path = resources / f"text/{language}.json"
    existing = json.loads(path.read_text(encoding="utf-8")) if path.is_file() else {}
    result, missing = translate(english, existing, translator)
    result["language"] = existing.get("language", NAMES[language])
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
