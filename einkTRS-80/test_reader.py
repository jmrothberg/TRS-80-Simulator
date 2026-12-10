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
from catalog import card_files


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

    def test_directory_frames_and_navigation(self):
        mock.classic = lambda: True
        mock.ticks_ms = lambda: 100
        mock.tx = lambda s: None
        mock.idle = lambda: None
        names = ["%02d.BAS" % i for i in range(28)]
        # These long filenames need two and four rows respectively.
        names[13] += "a" * 65
        names[14] += "b" * 248
        mock.files = lambda: list(reversed(names))
        machine = reader.ReaderBasic()
        old_screen = [row[:] for row in machine.screen]
        frames = []
        buttons = iter((32, 16, 8, 2, 1))
        def press():
            frame = machine.controls.directory_frame
            self.assertEqual(len(frame), 1024)
            frames.append([frame[i:i+64].rstrip() for i in range(0, 1024, 64)])
            mask = next(buttons)
            machine.controls.physical(mask, 1000)
            machine.controls.physical(mask, 1500)
            machine.controls.physical(0, 1510)
            self.assertEqual(len(machine.controls.keys), 1)
            return machine.controls.keys.pop()
        machine.poll_key = press
        machine.command("dir")
        self.assertEqual([f[0].split()[-1] for f in frames], ["1/3", "2/3", "1/3", "2/3", "3/3"])
        self.assertEqual("".join(row for i in (0, 1, 4) for row in frames[i][1:15]), "".join(names))
        self.assertEqual(machine.screen, old_screen)
        self.assertIsNone(machine.controls.directory_frame)

    def test_directory_empty_exact_and_touch(self):
        mock.classic = lambda: False
        mock.ticks_ms = lambda: 100
        mock.tx = lambda s: None
        mock.idle = lambda: None
        for count in (0, 14, 15):
            with self.subTest(count=count):
                mock.files = lambda: ["%02d.BAS" % i for i in range(count)]
                machine = reader.ReaderBasic()
                self.ui = machine.controls
                frames = []
                def tap_next():
                    frames.append(self.ui.directory_frame)
                    self.tap("N")
                    return self.ui.keys.pop()
                machine.poll_key = tap_next
                machine.command("DIR")
                self.assertEqual(len(frames), 2 if count == 15 else 1)
                self.assertIn("Space: Done", frames[-1])
                if not count:
                    self.assertIn("(empty)", frames[0])

    def test_adventure_picker(self):
        self.ui.can_load = True
        mock.files = lambda: ["adv01.dat", "CAVE.DAT", "SCOTTADV.bas", "SAVE.DAT"]
        self.tap("menu")
        self.tap("scott")
        self.assertEqual(self.ui.library, ["adv01.dat"])
        self.tap("load:adv01.dat")
        self.assertEqual("".join(self.ui.keys), 'ADVENTURE "adv01.dat"\r')

    def test_fpga_catalog_winners(self):
        files = {p.name.lower(): p for p, _ in card_files()}
        for source in (ROOT / "fpga_storage").iterdir():
            self.assertEqual(files[source.name.lower()], source)
        self.assertEqual(len(files), len(card_files()))

    def test_scott_adams_data(self):
        class AtCommandPrompt(Exception):
            pass

        sys.modules["microtrs_hw"] = reader
        mock.classic = lambda: True
        mock.ticks_ms = lambda: 100
        mock.tx = lambda s: None
        files = {p.name.lower(): p for p, _ in card_files()}
        mock.exists = lambda n: n.lower() in files
        adventures = sorted((ROOT.parent/"Scott_Adams_Basic_version/Game_Data").glob("*.dat"))
        self.assertTrue(adventures)
        for adventure in adventures:
            with self.subTest(file=adventure.name):
                saved = {}
                def read(name):
                    key = name.lower()
                    return saved[key] if key in saved else files[key].read_text()
                mock.read = read
                mock.write = lambda n, text: saved.update({n.lower(): text})
                machine = reader.ReaderBasic()
                text = []
                machine.emit = text.append
                machine.refresh = lambda: None
                machine.check_break = lambda: None
                commands = ["N", "LOOK"]
                if adventure.name.lower() == "adv01.dat":
                    commands += ["SAVE", "RESTORE"]
                def answer(prompt):
                    if commands:
                        return commands.pop(0)
                    raise AtCommandPrompt()
                machine.read_input = answer
                with self.assertRaises(AtCommandPrompt):
                    machine.command('ADVENTURE "' + adventure.name + '"')
                output = "".join(text)
                self.assertIn("ADVENTURE LOADED!", output)
                self.assertIn("WHAT SHALL I DO", output)
                if adventure.name.lower() == "adv01.dat":
                    self.assertIn("forest", output)
                    self.assertIn("GAME RESTORED", output)
                    self.assertIn("save.dat", saved)

    def test_every_sample_loads(self):
        sys.modules["microtrs_hw"] = reader
        machine = basic.Basic(output=lambda s: None)
        files = [p for p, _ in card_files() if p.suffix.lower() == ".bas"]
        self.assertTrue(files)
        for p in files:
            with self.subTest(name=p.name):
                mock.read = lambda name: p.read_text()
                machine.load_program(p.name)
                self.assertTrue(machine.program)


if __name__ == "__main__":
    unittest.main()
