"""Check how scripts/import_steam.py finds translations, without the Steam version."""

from pathlib import Path
import struct
import sys
import tempfile
import unittest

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
