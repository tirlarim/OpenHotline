"""Check how scripts/import_steam.py finds translations, without the Steam version."""

import importlib.util
from pathlib import Path
import struct
import sys
import tempfile
import unittest
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "scripts"))
import import_steam

ENGLISH = {0: "Hotline", 3: "Hi there!", 4: "Bye.", 10: "Hi there!", 11: "", 12: "Nice mask.", 20: "BACK", 21: "Back", 22: "YOU GOT", 23: "pts",
           24: "[SHIFT] TO AIM", 25: "May 1st#Miami"}
RUSSIAN = {0: "Hotline", 3: "Привет!", 4: "Пока.", 10: "Здорово!", 11: "", 12: "Отличная маска.", 20: "НАЗАД", 21: "Назад", 22: "ТЫ ПОЛУЧИЛ", 23: "pts",
           24: "[SHIFT] ЦЕЛИТЬСЯ", 25: "1 мая#Майями"}


def packed(text):
    data = text.encode("utf-16-le")
    return struct.pack("<I", len(data)) + data


def localization(languages):
    """Pack texts like GL/hotline_localization.bin."""
    blocks = [struct.pack("<I", number) + b"".join(struct.pack("<I", key) + packed(text) for key, text in texts.items())
              for number, texts in enumerate(languages.values())]
    place = 8 + sum(len(packed(name)) + 4 for name in languages)
    header = struct.pack("<II", len(next(iter(languages.values()))), len(languages))
    for name, block in zip(languages, blocks):
        header += packed(name) + struct.pack("<I", place)
        place += len(block)
    return header + b"".join(blocks)


class FontFiles:
    """An archive with one font of 8 by 4 pixels. Its picture begins with the lowest row, after a header."""

    FILES = {
        "Fonts/fntTest_INT.fnt": b"""<font><common scaleW="8" scaleH="4"/><chars>
            <char id="32" x="7" y="3" width="1" height="1" xoffset="0" yoffset="0" xadvance="2"/>
            <char id="1046" x="0" y="0" width="2" height="2" xoffset="-1" yoffset="3" xadvance="3"/>
            <char id="1049" x="2" y="0" width="2" height="3" xoffset="0" yoffset="1" xadvance="3"/>
            <char id="57344" x="4" y="0" width="4" height="3" xoffset="0" yoffset="0" xadvance="4"/></chars></font>""",
        "GL/Fonts/fntTest_INT_0.png.phyre": b"header" + bytes([0] * 8 + [0, 0, 5, 6, 9, 9, 9, 9] + [3, 4, 7, 8, 9, 9, 9, 9] + [1, 2, 10, 11, 9, 9, 9, 9]),
    }

    def read(self, name):
        return self.FILES[name]


class FontTest(unittest.TestCase):
    SPACE = {"source": {"height": 10}}

    @unittest.skipUnless(importlib.util.find_spec("PIL"), "The fonts need Pillow")
    def test_moves_the_letters_to_the_line_of_gmx(self):
        [(glyphs, picture, rise)] = import_steam.import_font(FontFiles(), "fntTest_INT", -2, self.SPACE)
        self.assertEqual(rise, 1, "The accent of the second letter lies above the line")
        self.assertEqual([glyph["character"] for glyph in glyphs], [32, 1046, 1049], "The pictures of buttons stay out")
        self.assertEqual(glyphs[0]["source"]["height"], 10)
        self.assertEqual(glyphs[0]["advance"], 4)

        def letter(glyph):
            x, y, width, height = (glyph["source"][key] for key in ("x", "y", "width", "height"))
            return [[picture.getpixel((x + column, y + row)) for column in range(width)] for row in range(height)]

        def white(*rows):
            return [[(255, 255, 255, alpha) for alpha in row] for row in rows]

        self.assertEqual(letter(glyphs[1]), white((0, 0), (0, 0), (1, 2), (3, 4)))
        self.assertEqual(letter(glyphs[2]), white((10, 11), (7, 8), (5, 6)))

    @unittest.skipUnless(importlib.util.find_spec("PIL"), "The fonts need Pillow")
    def test_draws_sharp_letters_of_a_pixel_font(self):
        path = Path(import_steam.REPOSITORY) / "resources/pixel_fonts/PixelMplus10-Regular.ttf"
        (characters, picture), base = import_steam.draw_font(path, 10, {ord("敵"), 0xE000})
        self.assertEqual(base, 9)
        self.assertEqual([character["id"] for character in characters], [32, ord("敵")], "A letter that the font does not have stays out")
        kanji = characters[1]
        self.assertLessEqual(kanji["height"], 10)
        self.assertEqual(kanji["xadvance"], 10)
        letter = picture.crop((kanji["x"], kanji["y"], kanji["x"] + kanji["width"], kanji["y"] + kanji["height"]))
        self.assertEqual(set(letter.getdata()), {0, 255}, "Every pixel is either empty or full")

    def test_names_the_missing_library(self):
        with mock.patch.dict(sys.modules, {"PIL": None}), self.assertRaisesRegex(import_steam.SteamError, "pip install Pillow"):
            import_steam.import_font(FontFiles(), "fntTest_INT", -2, self.SPACE)


class SteamImporterTest(unittest.TestCase):
    def setUp(self):
        self.translator = import_steam.Translator(ENGLISH, RUSSIAN)

    def test_reads_the_archive(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        path = Path(directory.name) / "game.wad"
        data = localization({"English": ENGLISH, "Russian": RUSSIAN})
        name = b"GL/hotline_localization.bin"
        header = struct.pack("<I", 1) + struct.pack("<I", len(name)) + name + struct.pack("<II", len(data), 0)
        path.write_bytes(struct.pack("<I", len(header) + 4) + header + data)
        archive = import_steam.Archive(path)
        self.addCleanup(archive.file.close)
        self.assertEqual(import_steam.read_translations(archive.read(name.decode())), {"English": ENGLISH, "Russian": RUSSIAN})
        with self.assertRaises(import_steam.SteamError):
            archive.read("missing")

    def test_prefers_the_same_capital_letters(self):
        self.assertEqual([self.translator.line(text) for text in ("BACK", "Back", "back")], ["НАЗАД", "Назад", "НАЗАД"])

    def test_keeps_values_and_keys(self):
        self.assertEqual(self.translator.line("YOU GOT {points}pts"), "ТЫ ПОЛУЧИЛ {points}pts")
        self.assertEqual(self.translator.line("[{look}] TO AIM"), "[{look}] ЦЕЛИТЬСЯ")
        self.assertIsNone(self.translator.line("YOU LOST {points}pts"))

    def test_translates_parts_of_a_line(self):
        self.assertEqual((self.translator.line("May 1st"), self.translator.line("Miami")), ("1 мая", "Майями"))

    def test_finds_the_speech_by_its_neighbors(self):
        self.assertEqual(self.translator.speech(["Hi there!\nBye."]), (["Привет!\nПока."], False))
        self.assertEqual(self.translator.speech(["Hi there!", "Nice mask."]), (["Здорово!", "Отличная маска."], False))

    def test_keeps_corrections_and_lists_the_rest(self):
        english = {"back": "BACK", "new": "Bye.", "unknown": "What?", "speeches": {"clerk": ["Hi there!\nBye.", "What?"]}}
        translation, missing = import_steam.translate(english, {"back": "ОБРАТНО"}, self.translator)
        self.assertEqual(translation, {"back": "ОБРАТНО", "new": "Пока.", "unknown": "What?", "speeches": {"clerk": ["Привет!\nПока.", "What?"]}})
        self.assertEqual(missing, ["/unknown", "/speeches/clerk"])


if __name__ == "__main__":
    unittest.main()
