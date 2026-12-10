"""Host checks for the X4 touch controls and the programs on the card."""
from pathlib import Path
import sys
import types
import unittest

ROOT = Path(__file__).resolve().parent
sys.path.insert(0, str(ROOT.parent / "microTRS-80"))
import main as basic
sys.modules["basic"] = basic
mock = types.ModuleType("_reader")
mock.elapsed = lambda now, then: now - then
sys.modules["_reader"] = mock
import reader


class ControlsTest(unittest.TestCase):
    def setUp(self):
        self.ui = reader.Controls()

    def tap(self, action):
        x, y, w, h, _, _ = next(b for b in self.ui.boxes if b[-1] == action)
        self.ui.sample(x+w//2, y+h//2, 1000)
        self.ui.sample(-1, -1, 1010)

    def test_keyboard_menu_and_held_joystick(self):
        self.tap("A")
        self.tap("shift")
        for ch in '"()_':
            self.tap(ch)
        self.assertEqual("".join(self.ui.keys), 'A"()_')
        self.ui.keys.clear()
        self.tap("menu")
        self.tap("joystick")
        self.ui.sample(100, 320, 2000)
        self.assertEqual(self.ui.keys.pop(), "W")
        self.ui.sample(100, 320, 2020)
        self.assertFalse(self.ui.keys)
        self.ui.sample(100, 320, 2160)
        self.assertEqual(self.ui.keys.pop(), "W")
        self.ui.sample(-1, -1, 2200)
        self.ui.sample(-1, -1, 2400)
        self.assertFalse(self.ui.keys)
        self.tap("menu")
        self.tap("break")
        self.assertTrue(self.ui.break_pending)

    def test_classic_keyboard_and_game_buttons(self):
        self.ui = reader.Controls(classic=True)
        def press(mask):
            self.ui.physical(mask, 1000)
            self.ui.physical(0, 1010)
        self.assertEqual([b[-1] for b in self.ui.boxes], ["menu"])
        press(1)
        self.assertEqual(self.ui.focus, "bluetooth")
        self.assertNotIn("keyboard", [b[-1] for b in self.ui.boxes])
        mock.bluetooth = lambda op: ("Choose device", "1/1 MRSVI")
        press(2)
        self.assertEqual(self.ui.bt[1], "1/1 MRSVI")
        press(1)
        press(1)
        self.assertEqual(self.ui.mode, "joystick")
        press(4 | 2)
        self.assertEqual(self.ui.keys, ["A", " "])
        press(1)
        self.assertTrue(self.ui.menu)

    def test_library_pages(self):
        mock.files = lambda: ["GAME%02d.bas" % i for i in range(12)] + ["CAVE.DAT"]
        self.ui.can_load = True
        self.tap("menu")
        self.tap("library")
        self.tap("next")
        self.tap("load:GAME10.bas")
        self.assertIsNone(self.ui.library)
        self.assertEqual("".join(self.ui.keys), 'LOAD "GAME10.bas"')

    def test_every_sample_loads(self):
        sys.modules["microtrs_hw"] = reader
        machine = basic.Basic(output=lambda s: None)
        files = [p for name in ("Basic_Code_Examples", "Scott_Adams_Basic_version")
                 for p in (ROOT.parent/name).rglob("*") if p.suffix.lower() == ".bas"]
        self.assertTrue(files)
        for p in files:
            with self.subTest(name=p.name):
                mock.read = lambda name: p.read_text()
                machine.load_program(p.name)
                self.assertTrue(machine.program)


if __name__ == "__main__":
    unittest.main()
