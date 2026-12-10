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
        self.tap("menu")
        self.tap("keyboard")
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
        self.ui = reader.Controls(classic=True)
        mock.files = lambda: ["GAME%02d.bas" % i for i in range(12)] + ["CAVE.DAT"]
        self.ui.can_load = True
        self.tap("menu")
        self.tap("library")
        self.tap("next")
        self.tap("load:GAME10.bas")
        self.assertIsNone(self.ui.library)
        self.assertEqual("".join(self.ui.keys), 'LOAD "GAME10.bas"\r')

    def test_pro_program_icons_and_menu(self):
        files = [p.name for p, _ in card_files()] + ["My new game.BAS"]
        mock.files = lambda: files
        self.ui.can_load = True
        self.ui.open_programs()
        seen = []
        while True:
            seen.extend(b[-1][7:] for b in self.ui.boxes if b[-1].startswith("launch:"))
            if "program_next" not in [b[-1] for b in self.ui.boxes]:
                break
            self.tap("program_next")
        self.assertEqual(seen, sorted((n for n in files if n.lower().endswith(".bas")), key=str.lower))
        self.tap("program_prev")
        self.tap("menu")
        # An icon under an open menu may dismiss it but cannot launch a game.
        self.tap(next(b[-1] for b in self.ui.boxes if b[-1].startswith("launch:")))
        self.assertFalse(self.ui.keys)
        self.assertFalse(self.ui.menu)
        mock.bluetooth = lambda op: ("Choose device", "1/1 A8")
        self.tap("menu")
        self.tap("bluetooth")
        self.tap("bt_next")
        self.tap("bt_pair")
        self.tap("bt_done")
        self.assertIsNotNone(self.ui.programs)
        self.tap("menu")
        self.tap("keyboard")
        self.assertIsNone(self.ui.programs)
        self.tap("A")
        self.assertEqual(self.ui.keys.pop(), "A")
        self.tap("menu")
        self.tap("keyboard")
        self.assertEqual(self.ui.mode, "console")
        self.tap("programs")
        self.tap("launch:ADVENT.bas")
        self.assertEqual("".join(self.ui.keys), 'RUNFILE "ADVENT.bas"\r')
        self.assertIsNone(self.ui.programs)

    def test_pro_icon_launch_runs_file(self):
        mock.classic = lambda: False
        mock.ticks_ms = lambda: 100
        mock.read = lambda name: '10 PRINT "LAUNCHED"'
        output = []
        mock.tx = output.append
        sys.modules["microtrs_hw"] = reader
        machine = reader.ReaderBasic()
        machine.command('RUNFILE "MY GAME.BAS"')
        self.assertIn("LAUNCHED", output)

    def test_directory_enter_escape_and_retained_filenames(self):
        names = ["%02d.BAS" % i for i in range(38)]
        names[14] += "x" * 59  # wraps to two rows and starts the second page
        mock.files = lambda: list(reversed(names))
        clock = iter(range(0, 100000, 150))
        mock.ticks_ms = lambda: next(clock)
        keys = iter(b"DIR\r\nq P\r\n\x1bLOAD 14")
        mock.rx = lambda: next(keys, -1)
        mock.classic = lambda: True
        mock.touch = lambda: -2
        mock.tx = lambda text: None
        mock.idle = lambda: None
        frames, buttons = [], []
        mock.console = lambda text, pixels, cursor: frames.append((text, cursor))
        mock.button = lambda *args: buttons.append(args)
        mock.present = lambda: None
        machine = reader.ReaderBasic()
        self.assertEqual(machine.get_line(), "DIR")
        buttons.clear()
        frames.clear()
        machine.command("DIR")
        self.assertFalse(buttons)
        first_rows = [text[:64].rstrip() for text, cursor in frames]
        self.assertEqual(first_rows, [names[0], names[14][:64]])
        for text, cursor in frames:
            self.assertEqual(cursor, -1)
            self.assertEqual(text[960:], " " * 64)
        rows = ["".join(r).rstrip() for r in machine.screen]
        self.assertEqual(rows[:2], [names[14][:64], names[14][64:]])
        self.assertEqual(rows[2:15], names[15:28])
        basic.show_prompt(machine)
        for _ in range(7):
            machine.screen_write(machine.poll_key())
        self.assertEqual("".join(machine.screen[15]).rstrip(), ">LOAD 14")
        self.assertEqual("".join(machine.screen[0]).rstrip(), names[14][:64])

    def test_directory_last_page_and_physical_controls(self):
        mock.classic = lambda: True
        mock.ticks_ms = lambda: 100
        mock.tx = lambda text: None
        for count in (0, 15, 16, 30):
            with self.subTest(count=count):
                names = ["GAME%02d.BAS" % i for i in range(count)]
                mock.files = lambda: names
                machine = reader.ReaderBasic()
                pages = []
                def confirm():
                    pages.append("".join(machine.screen[0]).strip())
                    machine.controls.physical(2, 1000)
                    machine.controls.physical(2, 1500)
                    self.assertEqual(machine.controls.keys, ["\r"])
                    return machine.controls.keys.pop()
                machine.poll_key = confirm
                machine.command("DIR")
                self.assertEqual(len(pages), 1 if count > 15 else 0)
                machine.controls.physical(2 if pages else 0, 1600)
                self.assertFalse(machine.controls.keys)
                expected = names[15:] if count > 15 else names or ["(empty)"]
                self.assertEqual(["".join(r).rstrip() for r in machine.screen[:len(expected)]], expected)
                self.assertEqual(machine.cursor, len(expected)*64)
        self.ui.in_listing = True
        self.ui.physical(1, 1000)
        self.assertEqual(self.ui.keys.pop(), "\x1b")

    def test_list_one_line_ranges_and_paged_program(self):
        mock.classic = lambda: True
        mock.ticks_ms = lambda: 100
        output = []
        mock.tx = output.append
        machine = reader.ReaderBasic()
        for i in range(1, 33):
            machine.command("%d REM LINE %d" % (i*10, i))
        machine.command("LIST 100")
        self.assertEqual(output, ["100 REM LINE 10\n"])
        output.clear()
        machine.command("LIST 101")
        self.assertEqual(output, [])
        for spec, count in (("100-120", 3), ("310-", 2), ("-20", 2), ("", 32)):
            output.clear()
            machine.command("LIST " + spec)
            self.assertEqual(len(output), count)
        # A full first page, then a single source line longer than a screen.
        machine.program[160] = "REM " + "X" * 1100
        keys = iter(("\r", "\x1b"))
        pages = []
        def press():
            pages.append("".join(machine.screen[0]).rstrip())
            return next(keys)
        machine.poll_key = press
        machine.command("LIST -")
        self.assertEqual(pages, ["10 REM LINE 1", "160 REM " + "X"*56])
        self.assertEqual(machine.cursor, 960)
        self.assertFalse(machine.controls.in_listing)
        output.clear()
        machine.poll_key = lambda: "\r"
        machine.command("LIST -")
        self.assertTrue("320 REM LINE 32\n" in "".join(output))
        self.assertEqual("".join(output).replace("\x1b[2J\x1b[H", ""),
                         "".join(line + "\n" for line in machine.program_listing("")))

    def test_invad_cs_score_and_game_loop(self):
        mock.classic = lambda: True
        mock.ticks_ms = lambda: 100
        output = []
        mock.tx = output.append
        sys.modules["microtrs_hw"] = reader
        listing = ROOT / "fpga_storage" / "INVAD_CS.bas"
        mock.read = lambda name: listing.read_text()
        machine = reader.ReaderBasic()
        machine.check_break = lambda: None
        machine.refresh = lambda: None
        keys = iter(("X", "A", " ", "S"))
        def input_key():
            key = next(keys, None)
            if key is None:
                self.assertEqual("".join(machine.screen[0]).rstrip(), "SCORE: 0  LIVES: 3")
                raise KeyboardInterrupt
            return key
        machine.poll_key = input_key
        machine.command("LOAD INVAD_CS.BAS")
        machine.command("RUN")
        self.assertIn("BREAK IN 2010", "".join(output))
        self.assertEqual(machine.get_var("S"), 120)
        self.assertTrue(any(machine.arrays["B"]))
        self.assertTrue(any(machine.pixels))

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
