"""X4 Pro input, file access and console for the shared microTRS-80 interpreter."""
import _reader as board
from basic import Basic, show_prompt

# The game listings read keyboard codes via INKEY$ and PEEK(14400).
PROFILES = (("WASD", "WSAD "), ("A/S", "WSAS "), ("ASTEROID", "/ ZX "))


def filename(raw, write=False):
    name = raw.strip().strip('"')
    if not name or len(name.encode()) > 255 or name[0] == "." or name[-1] in ". " or any(
            ord(c) < 32 or c in '/\\:*?"<>|' for c in name):
        raise ValueError("invalid SD filename")
    if name.lower().endswith((".tmp", ".bak")):
        raise ValueError("reserved SD extension")
    if "." in name:
        return name
    if not write:
        for ext in (".BAS", ".DAT", ".JMR", ".TXT", ""):
            if board.exists(name + ext):
                return name + ext
    return name + ".BAS"


class CardFile:
    def __init__(self, name, write):
        self.name = filename(name, write)
        self.writing = write
        self.lines = [] if write else board.read(self.name).splitlines(True)
        self.pos = 0
        self.changed = write

    def __enter__(self):
        return self

    def __exit__(self, kind, value, trace):
        if kind is None:
            self.close()

    def __iter__(self):
        return self

    def __next__(self):
        line = self.readline()
        if not line:
            raise StopIteration
        return line

    def readline(self):
        if self.pos >= len(self.lines):
            return ""
        self.pos += 1
        return self.lines[self.pos - 1]

    def write(self, text):
        self.lines.append(text)
        self.changed = True

    def flush(self):
        if self.changed:
            board.write(self.name, "".join(self.lines))
            self.changed = False

    def close(self):
        self.flush()


open_storage = CardFile


def list_sd():
    return sorted(board.files())


def remove_sd(name):
    board.remove(filename(name))


class Controls:
    def __init__(self, classic=False):
        self.classic = classic
        self.mode = "joystick" if classic else "console"
        self.bt = None
        self.bt_at = 0
        self.menu = False
        self.shift = False
        self.profile = 0
        self.focus = None
        self.previous_buttons = 0
        self.repeat_at = 0
        self.held = ""
        self.last_repeat = 0
        self.keys = []
        self.break_pending = False
        self.library = None
        self.programs = None
        self.program_page = 0
        self.in_listing = False
        self.mask_until_release = 0
        self.adventures = False
        self.page = 0
        self.can_load = False
        self.redraw = True
        self.boxes = []
        self.layout()

    def row(self, y, height, labels, actions, left=0, width=800):
        for i, (label, action) in enumerate(zip(labels, actions)):
            x = left + width * i // len(labels)
            end = left + width * (i + 1) // len(labels)
            self.boxes.append((x, y, end-x, height, label, action))

    def open_programs(self):
        self.programs = sorted((name for name in list_sd() if name.lower().endswith(".bas")), key=str.lower)
        self.program_page = 0
        self.library = None
        self.menu = False
        self.layout()

    def layout(self):
        self.boxes = [(650, 0, 150, 40, "MENU" if self.classic else "Menu  v", "menu")]
        if not self.classic and self.can_load and self.programs is None:
            self.boxes.append((350, 0, 144, 40, "Programs", "programs"))
        if self.programs is not None:
            start = self.program_page * 12
            for i, name in enumerate(self.programs[start:start+12]):
                self.boxes.append((16 + i%4*192, 87 + i//4*107, 192, 107,
                                   name[:-4], "launch:" + name))
            if start:
                self.boxes.append((16, 418, 130, 48, "< Prev", "program_prev"))
            if start+12 < len(self.programs):
                self.boxes.append((654, 418, 130, 48, "Next >", "program_next"))
            self.boxes.append((328, 418, 144, 48, "BASIC", "console"))
        elif self.mode == "keyboard":
            rows = (("!@#$%^&*()", "QWERTYUIOP", 'ASDFGHJKL"', "ZXCVBNM<>?") if self.shift
                    else ("1234567890", "QWERTYUIOP", "ASDFGHJKL:", "ZXCVBNM,.="))
            for i, row in enumerate(rows):
                self.row(300+i*36, 36, row, row)
            if self.shift:
                self.row(444, 36, ("ABC", "+", "-", "*", "/", "_", ";", "'", "SPACE", "DEL", "ENTER"),
                         ("shift", "+", "-", "*", "/", "_", ";", "'", " ", "\b", "\r"))
            else:
                self.row(444, 36, ("SYMBOLS", "SPACE", "DELETE", "ENTER"),
                         ("shift", " ", "\b", "\r"))
        elif not self.classic and self.mode == "joystick":
            keys = PROFILES[self.profile][1]
            self.row(300, 90, ("UP", "FIRE"), (keys[0], keys[4]))
            self.row(390, 90, ("LEFT", "DOWN", "RIGHT"), (keys[2], keys[1], keys[3]))
        if self.menu:
            items = [("Bluetooth", "bluetooth")]
            if not self.classic:
                items += [(("Hide keypad" if self.mode == "keyboard" and self.programs is None else "Touch keypad"), "keyboard"), ("Joystick", "joystick")]
            if self.programs is not None:
                items = [("Bluetooth", "bluetooth"), ("Touch keypad", "keyboard"), ("BASIC console", "console")]
            else:
                items += [("Keys: " + PROFILES[self.profile][0], "profile"), ("Break", "break")]
            if self.can_load and self.programs is None:
                items += [(("Load program" if self.classic else "Programs"), ("library" if self.classic else "programs")), ("Scott Adams", "scott"), ("Run", "run")]
            for i, (label, action) in enumerate(items):
                self.boxes.append((548, 40+i*46, 252, 46, label, action))
        if self.library is not None:
            self.boxes = []
            for i, name in enumerate(self.library[self.page*8:self.page*8+8]):
                self.boxes.append((0, 40+i*48, 800, 48, name[:60], "load:" + name))
            self.row(424, 56, ("PREVIOUS", "CLOSE", "NEXT"), ("prev", "close", "next"))
        if self.bt is not None:
            status, selected = self.bt
            left = 0 if self.classic else 264
            width = 800-left
            limit = (width-16)//12
            entries = [(status, "status"), ("Pair " + selected if selected else "Scan for devices", "bt_pair"),
                       ("Next device", "bt_next"), ("Scan again", "bt_scan"), ("Done", "bt_done")]
            self.boxes = [(left, 40+60*i, width, 60, text[:limit], action)
                          for i, (text, action) in enumerate(entries)]
        self.redraw = True
        self.nav_dirty = True

    def button_choices(self):
        if self.bt is not None:
            return self.boxes[1:]
        if self.library is not None:
            return self.boxes
        if self.menu:
            return [b for b in self.boxes if b[0] == 548]
        return self.boxes[1:]

    def physical(self, mask, now):
        self.mask_until_release &= mask
        mask &= ~self.mask_until_release
        pressed = mask & ~self.previous_buttons
        self.previous_buttons = mask
        if self.in_listing:
            if pressed & 3:
                self.keys.append("\x1b" if pressed & 1 else "\r")
                self.mask_until_release |= pressed & 3
            return
        if pressed & 1:  # Back is always available even while a program is running.
            if self.bt is not None:
                board.bluetooth(5)
                self.bt = None
            self.library = None
            self.menu = not self.menu
            self.layout()
            choices = self.button_choices()
            self.focus = choices[0][-1] if choices else None
            return
        game = self.mode == "joystick" and not self.menu and self.library is None and self.bt is None
        if game:
            codes = PROFILES[self.profile][1]
            for bit, ch in zip((16, 32, 4, 8, 2), codes):
                if pressed & bit or (mask & bit and not self.keys and
                                     board.elapsed(now, self.repeat_at) >= 150):
                    self.keys.append(ch)
                    self.repeat_at = now
            return
        if not pressed and not self.nav_dirty:
            return
        self.nav_dirty = False
        choices = self.button_choices()
        if not choices:
            return
        current = choices[0]
        for box in choices:
            if box[-1] == self.focus:
                current = box
                break
        if self.focus != current[-1]:
            self.focus = current[-1]
            self.redraw = True
        if pressed & 2:
            x, y, w, h = current[:4]
            self.sample(x+w//2, y+h//2, now)
            self.sample(-1, -1, now)
            return
        move = pressed & 60
        if not move:
            return
        x, y, w, h = current[:4]
        row = [b for b in choices if b[1] == y]
        if move & 12:
            idx = row.index(current) + (1 if move & 8 else -1)
            new = row[idx % len(row)]
        else:
            rows = sorted(set(b[1] for b in choices))
            idx = rows.index(y) + (1 if move & 32 else -1)
            new_y = rows[idx % len(rows)]
            new = min((b for b in choices if b[1] == new_y),
                      key=lambda b: abs(2*b[0]+b[2] - (2*x+w)))
        self.focus = new[-1]
        self.redraw = True

    def sample(self, x, y, now):
        if self.in_listing:
            if x >= 0 and not self.held:
                self.keys.append("\r")
            self.held = "outside" if x >= 0 else ""
            return
        action = ""
        if x >= 0:
            for bx, by, w, h, label, key in reversed(self.boxes):
                if bx <= x < bx+w and by <= y < by+h:
                    action = key
                    break
        if self.held and (self.mode == "keyboard" or self.library is not None or self.programs is not None) and x >= 0:
            return
        if action == self.held:
            if (self.mode == "joystick" and len(action) == 1 and
                    board.elapsed(now, self.last_repeat) >= 150 and not self.keys):
                self.keys.append(action)
                self.last_repeat = now
            return
        # A menu opened beneath a held finger waits for release.
        if self.held in ("menu", "keyboard", "joystick", "profile", "break", "outside", "library", "prev", "next", "close") and x >= 0:
            return
        if self.menu and not self.classic and self.bt is None and y >= 40:
            # A tap outside the pull-down dismisses it without activating an icon or a key below.
            if not any(b[0] == 548 and b[1] <= y < b[1]+b[3] and x >= 548 for b in self.boxes):
                self.menu = False
                self.held = "outside"
                self.layout()
                return
        self.held = action
        if not action:
            return
        if self.bt is not None:
            if action == "bt_done":
                board.bluetooth(5)
                self.bt = None
            elif action in ("bt_pair", "bt_next", "bt_scan"):
                self.bt = board.bluetooth({"bt_pair": 3, "bt_next": 2, "bt_scan": 4}[action])
            self.held = "outside"
        elif action == "programs":
            self.held = "outside"
            self.open_programs()
            return
        elif action in ("program_next", "program_prev"):
            self.program_page += 1 if action == "program_next" else -1
            self.held = "outside"
        elif action.startswith("launch:"):
            name = action[7:]
            self.programs = None
            if name.lower() == "scottadv.bas":
                self.open_library(True)
            else:
                self.keys.extend('RUNFILE "' + name + '"\r')
            self.held = "outside"
        elif action == "console":
            self.menu = False
            self.programs = None
            self.held = "outside"
        elif action == "bluetooth":
            self.menu = False
            self.bt = board.bluetooth(1)
            self.held = "outside"
        elif action == "run":
            self.programs = None
            self.keys.extend("RUN\r")
            self.menu = False
            self.held = "outside"
        elif self.library is not None and action:
            if action in ("next", "prev"):
                self.page = max(0, min((len(self.library)-1)//8,
                                       self.page + (1 if action == "next" else -1)))
            elif action == "close":
                self.library = None
            elif action.startswith("load:"):
                command = "ADVENTURE" if self.adventures else "LOAD"
                self.keys.extend(command + ' "' + action[5:] + '"')
                self.library = None
                if self.classic or self.adventures:
                    self.keys.append("\r")
                else:
                    self.mode = "keyboard"
            self.held = "outside"
        elif action in ("library", "scott"):
            self.open_library(action == "scott")
            self.held = "outside"
        elif self.menu and x >= 0 and action not in ("menu", "keyboard", "joystick", "profile", "break"):
            self.menu = False
            self.held = "outside"
        elif action == "menu":
            self.menu = not self.menu
        elif action in ("keyboard", "joystick"):
            hide = action == "keyboard" and self.mode == "keyboard" and self.programs is None
            self.mode = "console" if hide else action
            self.programs, self.menu = None, False
        elif action == "break":
            self.break_pending, self.menu = True, False
            self.keys = []
        elif action == "profile":
            self.profile = (self.profile + 1) % len(PROFILES)
            self.mode, self.menu, self.programs = "joystick", False, None
        elif action == "shift":
            self.shift = not self.shift
        elif len(action) == 1:
            self.keys.append(action)
            self.last_repeat = now
            return
        else:
            return
        self.layout()


    def open_library(self, adventures):
        self.menu = False
        self.programs = None
        self.page = 0
        self.adventures = adventures
        if adventures:
            others = ("cave.dat", "midway.dat", "l2test.dat", "save.dat")
            self.library = [n for n in list_sd() if n.lower().endswith(".dat") and n.lower() not in others]
        else:
            self.library = [n for n in list_sd() if n.lower().endswith(".bas")]


class ReaderBasic(Basic):
    def __init__(self):
        Basic.__init__(self, output=board.tx, input_fn=self.get_line, hardware=self)
        self.controls = Controls(board.classic())
        self.editing = False
        self.adventure_file = None
        self.sample_at = self.paint_at = board.ticks_ms()
        self.draw_pending = True
        self.previous_cr = False

    def emit(self, text):
        self.screen_write(text)
        board.tx(text)

    def draw(self, machine):
        self.draw_pending = True
        self.service()

    def tone(self, frequency, milliseconds):
        pass

    def service(self):
        now = board.ticks_ms()
        if board.elapsed(now, self.sample_at) >= 8:
            self.sample_at = now
            point = board.touch()
            if point < -1:
                self.controls.physical(-2-point, now)
            else:
                self.controls.sample(point % 800 if point >= 0 else -1, point // 800, now)
            if self.controls.bt is not None and board.elapsed(now, self.controls.bt_at) >= 250:
                self.controls.bt_at = now
                state = board.bluetooth(0)
                if state != self.controls.bt:
                    self.controls.bt = state
                    self.controls.layout()
            ch = board.rx()
            if ch >= 0:
                # Treat a terminal's CRLF as one Enter, including after typing DIR.
                skip_lf = ch == 10 and self.previous_cr
                self.previous_cr = ch == 13
                if skip_lf:
                    ch = -1
            if ch == 27 and self.controls.in_listing:
                self.controls.keys.append("\x1b")
            elif ch in (3, 27):
                self.controls.break_pending = True
            elif 256 <= ch <= 260:
                if self.running and not self.editing and not self.controls.menu and self.controls.bt is None:
                    key = PROFILES[self.controls.profile][1][ch-256]
                    if not self.controls.keys or self.controls.keys[-1] != key:
                        self.controls.keys.append(key)
            elif ch >= 0:
                self.controls.keys.append(chr(ch))
        if self.controls.break_pending:
            self.controls.break_pending = False
            self.controls.keys = []
            raise KeyboardInterrupt
        if (self.draw_pending or self.dirty or self.controls.redraw) and board.elapsed(now, self.paint_at) >= 135:
            self.paint_at = now
            programs = self.controls.programs
            if programs is not None and not self.controls.in_listing:
                board.desktop(self.controls.program_page + 1, len(programs))
            else:
                text = "".join("".join(row) for row in self.screen)
                board.console(text, self.pixels, -1 if self.running or self.controls.in_listing else self.cursor)
            if not self.controls.in_listing:
                for x, y, w, h, label, action in self.controls.boxes:
                    if action.startswith("launch:"):
                        board.icon(x, y, w, h, label)
                    else:
                        board.button(x, y, w, h, label, action == self.controls.focus)
            board.present()
            self.draw_pending = self.dirty = self.controls.redraw = False

    def check_break(self):
        self.service()

    def poll_key(self):
        self.service()
        if self.controls.keys:
            return self.controls.keys.pop(0)
        return ""

    def show_listing(self, lines):
        # Reserve row 16 for the prompt. Keep each entry together if it fits a
        # page, and split an unusually long BASIC line across as many as it needs.
        self.controls.in_listing = True
        row = 0
        try:
            for line in lines:
                for start in range(0, max(1, len(line)), 15*64):
                    part = line[start:start+15*64]
                    height = max(1, (len(part) + 63) // 64)
                    if row + height > 15:
                        while True:
                            ch = self.poll_key()
                            if ch == "\x1b":
                                return
                            if ch in ("\r", "\n"):
                                break
                            board.idle()
                        row = 0
                    if not row:
                        self.execute("CLS")
                    self.screen_write(part)
                    for i in range(0, len(part), 64):
                        board.tx(part[i:i+64])
                    if start+len(part) == len(line):
                        board.tx("\n")
                    row += height
                    self.cursor = row * 64
        finally:
            self.controls.in_listing = False
            self.draw_pending = True

    def list_lines(self, spec):
        if spec.strip() == "-":
            self.show_listing(self.program_listing(spec))
        else:
            super().list_lines(spec)

    def command(self, line):
        if line.strip().upper().startswith("RUNFILE "):
            self.load_program(filename(line.strip()[8:]))
            self.run()
            return
        if line.strip().upper() == "DIR":
            return self.show_listing(list_sd() or ["(empty)"])
        if line.strip().upper().startswith("ADVENTURE "):
            name = filename(line.strip()[10:])
            if not name.lower().endswith(".dat") or not board.exists(name):
                raise ValueError("adventure data file not found")
            self.load_program("SCOTTADV.BAS")
            self.adventure_file = name
            try:
                self.run()
            finally:
                self.adventure_file = None
            return
        # The BASIC console also gives USB users access to the reader's pairing menu.
        op = {"BTSCAN": 1, "BTNEXT": 2, "BTPAIR": 3, "BTSTATUS": 6, "BTDONE": 5}.get(line.strip().upper())
        if op is None:
            return super().command(line)
        if op == 1 and self.controls.bt is not None:
            op = 4
        state = board.bluetooth(op)
        if op != 6:
            self.controls.bt = None if op == 5 else state
            self.controls.menu = False
            self.controls.layout()
        self.emit(" ".join(state).strip() + "\n")

    def get_line(self, prompt=""):
        if self.adventure_file is not None:
            name, self.adventure_file = self.adventure_file, None
            self.emit(prompt + name + "\n")
            return name
        self.editing = True
        try:
            return self.read_input(prompt)
        finally:
            self.editing = False

    def read_input(self, prompt):
        self.emit(prompt)
        line = []
        while True:
            can_load = not line and not self.running and not prompt
            if can_load != self.controls.can_load:
                self.controls.can_load = can_load
                self.controls.layout()
            ch = self.poll_key()
            if not ch:
                board.idle()
            elif ch in "\r\n":
                self.emit("\n")
                self.controls.can_load = False
                self.controls.layout()
                return "".join(line)
            elif ch in "\b\x7f":
                if line:
                    line.pop()
                    self.emit("\b \b")
            elif ord(ch) >= 32:
                if self.controls.programs is not None:
                    self.controls.programs = None
                    self.controls.layout()
                ch = ch.upper()
                self.emit(ch)
                line.append(ch)

    def load_program(self, name):
        super().load_program(name)
        stem = filename(name).lower().split(".")[0]
        self.controls.profile = (1 if stem.startswith(("invaders", "invad_cs", "breakout", "break_cs", "falling_star")) else
                                 2 if stem in ("asteroid", "aster_cs") else 0)
        self.controls.layout()


def start():
    machine = ReaderBasic()
    machine.emit("TRS-80 LEVEL II BASIC\n")
    mounted = board.card()
    machine.emit("SD library: /TRS80\n" if mounted else "SD unavailable. Check card and type DIR.\n")
    if mounted and not machine.controls.classic:
        machine.controls.open_programs()
    show_prompt(machine, True)
    while True:
        try:
            machine.command(machine.get_line())
        except KeyboardInterrupt:
            machine.emit("\nBREAK\n")
        except Exception as exc:
            machine.emit("?ERROR " + str(exc) + "\n")
        show_prompt(machine)
