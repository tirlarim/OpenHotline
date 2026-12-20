"""Check how scripts/import_gmx.py reads GMX files, without the original project."""

import importlib.util
import json
from pathlib import Path
import tempfile
import unittest

SCRIPT = Path(__file__).resolve().parent.parent / "scripts/import_gmx.py"
spec = importlib.util.spec_from_file_location("import_gmx", SCRIPT)
import_gmx = importlib.util.module_from_spec(spec)
spec.loader.exec_module(import_gmx)

ROOM = """<room><width>640</width><height>480</height><persistent>0</persistent><showcolour>0</showcolour><colour>0</colour>
<enableViews>0</enableViews><views/><backgrounds/><instances>
<instance objName="{name}" x="8" y="16" code="{code}" scaleX="1" scaleY="1" colour="4294967295" rotation="90"/>
</instances><tiles/></room>"""


class ImporterTest(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.root = Path(directory.name)
        (self.root / "rooms").mkdir()
        (self.root / "HotlineMiami.project.gmx").write_text(
            "<assets><rooms><room>rooms\\rmFirst</room><room>rooms\\rmTest</room><room>rooms\\rmLast</room></rooms></assets>")
        self.project = import_gmx.Project(self.root)

    def place(self, code, name="objChair"):
        (self.root / "rooms/rmTest.room.gmx").write_text(ROOM.format(name=name, code=code.replace("\n", "&#10;")))
        return self.project.room("rmTest")["objects"][0]

    def test_keeps_known_settings(self):
        chair = self.place("image_angle=170+random(20)\nimage_index=2 // the red one\ndepth=-3;\nimage_xscale=168/16")
        self.assertEqual(chair, {"object": "objChair", "position": {"x": 8.0, "y": 16.0}, "scale": {"x": 10.5, "y": 1.0},
                                 "rotation": 180.0, "depth": -3, "frame": 2.0})

    def test_moves_a_placement(self):
        self.assertEqual(self.place("image_angle=-90\ny+=2\nx-=3")["position"], {"x": 5.0, "y": 18.0})

    def test_reads_random_ranges_on_both_sides(self):
        self.assertEqual(self.place("image_angle=-80-random(20)")["rotation"], -90.0)
        self.assertEqual(self.place("image_angle=random(20)")["rotation"], 10.0)
        self.assertEqual(self.place("image_angle=265-5+random(10)")["rotation"], 265.0)

    def test_repairs_a_random_turn_without_its_operator(self):
        self.assertEqual(self.place("image_angle=+random(20)")["rotation"], 100.0)

    def test_an_angle_replaces_the_rotation(self):
        chair = self.place("image_angle=210")
        self.assertEqual((chair["rotation"], chair["angle_override"]), (90.0, 210.0))

    def test_reads_stairs_on_both_sides_of_their_loop(self):
        loop = "while place_free(x,y+1) image_yscale+=0.25"
        for code in (f"{loop}\nnextroom=room_next(room)\naddx=1\naddy=0", f"nextroom=room_next(room)\naddx=1\naddy=0\n{loop}"):
            stairs = self.place(code, "objTransitioner")
            self.assertEqual((stairs["destination"], stairs["stair_direction"]), ("rmLast", {"x": 1.0, "y": 0.0}))
        self.assertEqual(self.place("nextroom=room_previous(room)\naddy=-1", "objTransitioner")["destination"], "rmFirst")

    def test_a_teleporter_shifts_the_player(self):
        stairs = self.place("while place_free(x+1,y) image_xscale+=0.5\nnextroom=room_next(room)\naddy=-1\nmovex=-32\nmovey=128", "objTeleporter")
        self.assertEqual((stairs["destination"], stairs["stair_shift"]), ("rmLast", {"x": -32.0, "y": 128.0}))

    def test_elevators_name_their_room(self):
        elevator = self.place("image_angle=180\nmovex=-224\nmovey=-32\nnextroom=rmLast", "objElevator")
        self.assertEqual((elevator["destination"], elevator["stair_shift"]), ("rmLast", {"x": -224.0, "y": -32.0}))

        self.assertEqual(self.place("image_angle=180\nmovex=0\nmovey=0\nnextroom=room_next(room)", "objElevator")["destination"], "rmLast")
        self.assertEqual(self.place("movex=0\nmovey=0\nnextroom=rmLast\nimage_angle=90", "objHospitalElevator")["destination"], "rmLast")
        # The lower one only lets the player out.
        self.assertNotIn("destination", self.place("movex=0\nmovey=0\nimage_angle=90", "objHospitalElevator"))

    def test_the_last_elevator_leads_nowhere(self):
        elevator = self.place("", "objElevator")
        self.assertNotIn("destination", elevator)
        self.assertNotIn("stair_shift", elevator)

    def test_stairs_can_name_their_room(self):
        stairs = self.place("while place_free(x,y-1) image_yscale+=1\nnextroom=rmFirst\naddx=-1\naddy=0\nmovex=576\nmovey=344", "objTeleporter")
        self.assertEqual((stairs["destination"], stairs["stair_direction"]), ("rmFirst", {"x": -1.0, "y": 0.0}))

    def test_reads_a_misspelled_angle(self):
        self.assertEqual(self.place("image_angel=-35")["angle_override"], -35.0)

    def test_looks_at_another_object(self):
        for setting in ("image_angle", "direction"):
            self.assertEqual(self.place(f"{setting}=point_direction(x,y,objChair.x,objChair.y)")["object"], "objChair")
        item = import_gmx.ElementTree.fromstring('<instance objName="objA" x="0" y="0" scaleX="1" scaleY="1" colour="4294967295" rotation="0"'
                                                 ' code="image_angle=point_direction(x,y,objB.x,objB.y)"/>')
        self.assertEqual(self.project.placement("rmTest", item, {"objB": (0.0, 10.0)})["rotation"], -90.0)

    def test_a_barrier_closes_the_way_out(self):
        self.assertEqual(self.place("ylimit=1", "objHorBarrier")["exit_barrier"], -1)
        self.assertEqual(self.place("ylimit=-1", "objHorBarrier")["exit_barrier"], 1)
        self.assertEqual(self.place("xlimit=1", "objVertBarrier")["exit_barrier"], -1)

    def test_a_spotlight_has_an_area(self):
        self.assertEqual(self.place("xlimit1=224\nxlimit2=388\nylimit1=264\nylimit2=320", "objSpotlight")["area"],
                         {"x": 224, "y": 264, "width": 164, "height": 56})
        with self.assertRaises(import_gmx.ResourceError):
            self.place("xlimit1=224\nxlimit2=388", "objSpotlight")

    def test_keeps_a_choice_of_frames(self):
        weapon = self.place("image_index=choose(2,3,4,5)", "objSpecificWeapon")
        self.assertEqual(weapon["frame_choices"], [2, 3, 4, 5])
        self.assertNotIn("frame", weapon)

    def test_reads_the_colors_of_a_shadow(self):
        shadow = self.place("image_xscale=6\nimage_yscale=6\ncolor1=c_white\ncolor2=c_black", "objShadowV")
        self.assertEqual((shadow["shadow_start"], shadow["scale"]), (0xFFFFFFFF, {"x": 6.0, "y": 6.0}))
        self.assertNotIn("shadow_end", shadow)

    def test_a_blend_replaces_the_color(self):
        door = self.place("sprite_index=sprLockedDoor\nimage_blend=c_gray\nsolid=1", "objDoorV")
        self.assertEqual((door["color"], door["solid"]), (0xFF808080, True))

    def test_chooses_one_of_several_angles(self):
        self.assertEqual(self.place("image_angle=choose(-45,45,135,315)")["rotation"], 315.0)

    def test_keeps_somebody_who_does_not_act(self):
        self.assertFalse(self.place("active=0", "objJanitor")["active"])
        self.assertNotIn("active", self.place("active=1", "objJanitor"))

    def test_reads_a_road_that_moves(self):
        item = {"name": "tlRoad", "x": "0", "y": "0", "foreground": "0", "htiled": "-1", "vtiled": "0", "stretch": "0", "hspeed": "-21", "vspeed": "0"}
        road = {"tileset": "tlRoad", "position": {"x": 0.0, "y": 0.0}, "repeats": True, "speed": -21.0}
        self.assertEqual(self.project.background(item), road)
        with self.assertRaises(import_gmx.ResourceError):
            self.project.background({**item, "vtiled": "-1"})

    def test_rejects_settings_that_a_room_would_lose(self):
        for code in ("wobble=3", "image_index=frames", "color1=c_lime", "depth=2\nif global.done instance_destroy()"):
            with self.subTest(code), self.assertRaises(import_gmx.ResourceError):
                self.place(code)

    def test_formatted_json_keeps_its_values(self):
        room = {"version": 3, "bounds": {"x": 0}, "objects": [{"object": "objA", "position": {"x": 1.5}}, {"object": "objB"}], "tiles": []}
        text = import_gmx.format_json(room)
        self.assertEqual(json.loads(text), room)
        self.assertIn('\n    {"object": "objB"}\n', text)


if __name__ == "__main__":
    unittest.main()
