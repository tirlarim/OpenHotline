"""Check how scripts/compare_simulation.py finds the first difference, without a build of the game."""

from pathlib import Path
import struct
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "scripts"))
from compare_simulation import CompareError, Trace, describe, first_difference


def trace(rows, columns="room place world", tail=b""):
    """Pack rows of a room, the place of the player and a hash."""
    data = b"".join(struct.pack("<QffQ", room, x, y, world) for room, x, y, world in rows)
    return Trace(f"{columns}\n0=tutorial 4=station \n".encode() + data + tail)


class CompareSimulationTest(unittest.TestCase):
    def setUp(self):
        # The first hash has the byte of a line break.
        self.rows = [(4, 10.0 + step, 20.0, step + 10) for step in range(100)]

    def changed(self, step, row):
        return trace(self.rows[:step] + [row] + self.rows[step + 1:])

    def test_same_steps_have_no_difference(self):
        self.assertIsNone(describe(trace(self.rows), trace(self.rows)))

    def test_every_first_step_is_found(self):
        for step in range(100):
            self.assertEqual(first_difference(trace(self.rows), self.changed(step, (4, 0, 0, 0))), step)

    def test_first_of_two_differences_counts(self):
        rows = list(self.rows)
        rows[30] = rows[70] = (4, 0, 0, 0)
        self.assertEqual(first_difference(trace(self.rows), trace(rows)), 30)

    def test_line_names_what_has_changed(self):
        self.assertEqual(describe(trace(self.rows), self.changed(7, (4, 17.0, 20.0, 1))), "step 8 of 100 in station: world")
        self.assertEqual(describe(trace(self.rows), self.changed(7, (0, 17.5, 20.0, 17))),
                         "step 8 of 100 in station: room, place; now in tutorial; the player is at 17.50, 20.00 instead of 17.00, 20.00")

    def test_shorter_game_is_a_difference_unless_it_was_stopped(self):
        shorter = trace(self.rows[:60], tail=b"half a row")
        self.assertEqual(describe(trace(self.rows), shorter), "plays 60 steps instead of 100")
        self.assertIsNone(describe(trace(self.rows), shorter, complete=False))

    def test_other_columns_cannot_be_compared(self):
        with self.assertRaises(CompareError):
            describe(trace(self.rows), trace(self.rows, "room place view"))


if __name__ == "__main__":
    unittest.main()
