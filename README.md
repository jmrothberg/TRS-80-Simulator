# TRS-80 Model I Level II BASIC

Run numbered TRS-80 BASIC programs on a desktop computer, Raspberry Pi, in a web browser, or on a standalone e-ink device. These editions share a 64×16 text screen and 128×48 BASIC graphics. The project also builds three NES cartridges for the Jaleco Retro TV from shared BASIC listings.

## Play the Jaleco NES games in your browser

**[▶ Play Super Star Trek](https://jmrothberg.github.io/TRS-80-Simulator/play/?game=startrek)**　·　**[▶ Play Midway Campaign](https://jmrothberg.github.io/TRS-80-Simulator/play/?game=midway)**

Use the arrow keys to move, **A** and **B** for the matching controller buttons, and **Enter** for Start. **Z** or **Space** also presses A, and **X** also presses B. On a phone or tablet, use the on-screen controller. Each link starts the corresponding NES cartridge.

## Where it runs

- **Desktop (macOS, Windows, Linux) and Raspberry Pi** — Run `TRS80_Aug_10_26.py` with Python 3 and Tkinter. The desktop app includes an editor and debugger. The Raspberry Pi 5 can also use a Hailo-10H for the optional AI assistant. [Desktop setup and controls](TRS_80_README.md)
- **Web browser** — Open the JavaScript edition locally or use the hosted version without installing anything. [Local browser app](web_TRS_80/index.html) · [Play online](https://jmrothberg.github.io/TRS-80-Simulator/)
- **Elecrow CrowPanel 5.79-inch e-paper (ESP32-S3)** — MicroPython runs BASIC on the panel. Type with a PS/2 keyboard or the USB serial console and save programs to microSD. [CrowPanel setup](microTRS-80/README.md)
- **Xteink X4 Classic** — The reader boots to BASIC. Its physical buttons select programs and control games. A Bluetooth keyboard or USB terminal handles typing. [Classic firmware](einkTRS-80/firmware/trs80-x4-classic-firmware.zip) · [Controls](einkTRS-80/README.md#x4-classic-controls)
- **Xteink X4 Pro** — Tap a program icon to run it. The top-right menu opens Bluetooth pairing or the bottom touch keypad. Both Xteink editions load and save editable programs in `/TRS80` on microSD. [Pro firmware](einkTRS-80/firmware/trs80-x4-pro-firmware.zip) · [Touch controls](einkTRS-80/README.md#x4-pro-touch-controls)
- **Jaleco Retro TV (GV300-KY8)** — The Hello World cartridge opens a small BASIC editor with an on-screen keyboard. Super Star Trek and Midway Campaign run their shared listings with a bundled BASIC interpreter and D-pad controls. Hello World has run on the console. The current Star Trek build has been tested in Nestopia and awaits confirmation on the Jaleco. [Jaleco guide](jalecoTRS-80/README.md) · [How Star Trek works](jalecoTRS-80/startrek/startrek.md) · [Midway Campaign guide](jalecoTRS-80/midway/README.md)

**Related FPGA hardware.** The JMR BASIC Computer executes BASIC directly in hardware on the A100T M.2 plug, Digilent Nexys A7-100T, and Tang Console 138K. It shares BASIC listings with the simulators. Its RTL, board images, and installation instructions live in the [JMR BASIC Computer repository](https://github.com/jmrothberg/JMR-BASIC-FPGA-COMPUTER).

The desktop and browser editions include a debugger, sequential tape I/O, and JMR extensions for color and sound. The Xteink readers ship with 61 editable BASIC programs and 18 Scott Adams adventures. For a first adventure, enter `ADVENTURE ADV01.DAT` on either reader. [Reader program and SD guide](einkTRS-80/README.md#programs-and-saves)

---

## Desktop and browser controls

Type numbered BASIC lines at the green-screen prompt, or paste a listing into the editor and press **Run**. The browser’s **Help** button opens the command, graphics, and adventure references.

## Tape I/O — Loading Data Files

The desktop and browser simulators support TRS-80 tape I/O for reading and writing sequential data. This is how programs like SCOTTADV.BAS load game data from `.dat` files.

### BASIC tape commands

```basic
INPUT#-1, V$          ' Read next line from tape into string variable V$
INPUT#-1, X           ' Read next line from tape into numeric variable X
PRINT#-1, expression  ' Write a value to tape output
```

### How to load a tape file

**Web version:**
1. Click the **Load Tape** button and select your `.dat` file
2. The screen shows `TAPE LOADED: filename (N records)`
3. Now run your BASIC program — `INPUT#-1` reads from the loaded data immediately

If you run a program that calls `INPUT#-1` before loading a tape, the simulator pauses with `INSERT TAPE` and the Load Tape button pulses amber. Click it to select a file, and the program resumes automatically.

**Python version:**
1. When a running program hits `INPUT#-1` with no tape loaded, a file dialog opens
2. Select your `.dat` file
3. The program continues reading from it

### Example: Reading a data file in BASIC

```basic
10 REM *** READ DATA FROM TAPE ***
20 INPUT#-1, N$
30 PRINT "FIRST LINE: "; N$
40 INPUT#-1, X
50 PRINT "SECOND LINE (NUMERIC): "; X
60 END
```

Load a tape file before (or when prompted), and the program reads each line sequentially. Each `INPUT#-1` call reads the next line from the file.

---

## SCOTTADV.BAS — Scott Adams Adventure Interpreter

The desktop and browser editions load ScottFree `.dat` files through BASIC tape I/O. On the Xteink readers, the bundled driver opens the selected adventure directly from microSD.

### How to play

**Web version** ([try it live](https://jmrothberg.github.io/TRS-80-Simulator/)):
1. Click **LOAD** → select `Scott_Adams_Basic_version/SCOTTADV.BAS`
2. Click **Load Tape** → select a `.dat` file from `Scott_Adams_Basic_version/Game_Data/`
3. Click **RUN** → press Enter when prompted → the adventure loads!

**Python version:**
1. Launch `python TRS80_Aug_10_26.py`
2. Type `LOAD` on the green screen → select `SCOTTADV.BAS`
3. Type `RUN` → press Enter → select the `.dat` file when the dialog appears

### Playing the game

Type two-word commands at the `WHAT SHALL I DO?` prompt:

```
GO NORTH        — move north
GET AXE         — pick up an item
DROP LAMP       — drop an item
OPEN DOOR       — interact with objects
SAY BUNYUN      — speak a magic word
```

**Shortcuts:** `N` `S` `E` `W` `U` `D` (movement), `I` (inventory), `L` (look), `SCORE`, `HELP`, `QUIT`

Collect treasures (items with `*` in their name) and bring them to the treasure room to score points.

### Available game data files

All 18 ScottFree `.dat` files are in `Scott_Adams_Basic_version/Game_Data/`:

| File | Game |
|------|------|
| `adv01.dat` | Adventureland |
| `adv02.dat` | Pirate Adventure |
| `adv03.dat` | Mission Impossible |
| `adv04.dat` | Voodoo Castle |
| `adv05.dat` | The Count |
| `adv06.dat` | Strange Odyssey |
| `adv07.dat` | Mystery Fun House |
| `adv08.dat` | Pyramid of Doom |
| `adv09.dat` | Ghost Town |
| `adv10.dat` | Savage Island Part 1 |
| `adv11.dat` | Savage Island Part 2 |
| `adv12.dat` | Golden Voyage |
| `adv13.dat` | Sorcerer of Claymorgue Castle |
| `adv14a.dat` | Return to Pirate's Isle (Part 1) |
| `adv14b.dat` | Return to Pirate's Isle (Part 2) |
| `quest1.dat` | QuestProbe: The Hulk |
| `quest2.dat` | QuestProbe: Spider-Man |
| `sampler1.dat` | Adventure Sampler |

The interpreter reads the standard ScottFree ASCII `.dat` format. Additional `.dat` files can be downloaded from the [ScottFree archive](https://www.ifarchive.org/indexes/if-archive/scott-adams/).

> **Also available:** A standalone JavaScript version of the Scott Adams engine with graphics is at **[jmrothberg.github.io/scott-adams-adventures](https://jmrothberg.github.io/scott-adams-adventures/)** ([repo](https://github.com/jmrothberg/scott-adams-adventures)). That version runs the `.dat` files directly in JavaScript without a BASIC interpreter.

---

## Project Files

| File / Folder | Purpose |
|---------------|---------|
| `TRS80_Aug_10_26.py` | **Python simulator** — interpreter, Tkinter UI, screen, and debugger |
| `microTRS-80/` | CrowPanel MicroPython port and the interpreter used by the Xteink firmware |
| `einkTRS-80/` | X4 Classic and X4 Pro firmware, touch and button controls, and microSD program library |
| `jalecoTRS-80/` | Hello World BASIC editor, Super Star Trek, and Midway Campaign cartridges for the Jaleco Retro TV |
| `web_TRS_80/` | **JavaScript simulator** — same BASIC interpreter in the browser (`index.html`) |
| `docs/` | Hosted browser edition for [GitHub Pages](https://jmrothberg.github.io/TRS-80-Simulator/). Apply browser updates here as well and preserve the deployment-relative asset paths. |
| `Scott_Adams_Basic_version/` | **SCOTTADV.BAS** adventure interpreter + 18 `.dat` game data files |
| `Basic_Code_Examples/` | Sample `.bas` programs: games, tests, demos |
| `TRS80LLMSupport.py` | Optional AI companion window (Claude API, Ollama, HuggingFace) |
| `Hailo_for_Pi/` | Hailo-10H AI accelerator support for Raspberry Pi |
| `TRS80_BASIC_REFERENCE.md` | Language reference for the supported BASIC dialect |
| `basictraining.md` | How to build and train on the Level II BASIC JSONL set |
| `requirements.txt` | Python dependencies |

---

## Example Programs

The `Basic_Code_Examples/` directory contains sample games and tests. These were updated for the Level II **0-based** screen/graphics convention (`PRINT@` 0–1023, `SET`/`RESET`/`POINT` X 0–127 / Y 0–47) used by the Python and web interpreters — including Invaders, Asteroids, Snake, Breakout, Midway, Falling Star, Startrek (`RND(0)`), and the print/screen test programs.

| File | Description |
|------|-------------|
| `Invaders_V.bas` / `Invaders_full.bas` | Space Invaders variants |
| `asteroid.bas` | Space shooter |
| `Snake.bas` / `snake_simple.bas` | Snake games |
| `breakout_II.bas` | Breakout clone |
| `Falling_star.bas` | Catch falling stars (`PRINT@`) |
| `STARTREK.bas` | Star Trek — uses Level II `RND(0)` for fractions |
| `Hi_Low.bas` | Number guessing game |
| `hangman.bas` | Hangman word game |
| `hamurabi.bas` | *Hamurabi* (David Ahl, *BASIC Computer Games*, 1978); ancient Sumer grain/land simulation — uses `RND(0)` for Level II |
| `Midway_Campaign_TRS80.bas` | *Midway Campaign* (Battle of Midway): `PRINT@` map, T/A/L/CA/CL, help; listed in the web **Examples** menu (GitHub raw) |
| `Midway_Campaign_Atari8_LISTING.txt` | ASCII listing of *Midway Campaign* detokenized from **Atari BASIC** (see note below — not for this TRS-80 simulator) |
| `Test_Print.bas` / `screentest.bas` | `PRINT@` and `SET` screen tests |
| `complex_test_suite.bas` | Comprehensive BASIC feature tests |

Run with: click **LOAD** (or type `LOAD` on the green screen), select a `.bas` file, then click **RUN**.

**Atari 8-bit tokenized `.bas` files:** A file saved from Atari BASIC is usually **binary** (tokenized), not plain text — editors show garbage. To convert it to a readable listing, use a detokenizer such as [atariconv](https://github.com/mistalro/atariconv) (`make` in `src` produces the `atari` tool; run it on the tokenized file). The program uses Atari-specific statements (`GRAPHICS`, `POSITION`, `POKE` to Atari locations, etc.) and will **not** run in this TRS-80 simulator without a manual port.

---

## BASIC Dialect Notes

The simulator targets TRS-80 Model I Level II BASIC:

- Every program line needs a line number. Keywords must be uppercase.
- **Screen coordinates match the 1978 Level II manual** (Python and web interpreters):
  - `PRINT@` uses positions **0–1023** (upper-left = **0**, not 1).
  - `SET` / `RESET` / `POINT` use **X = 0–127**, **Y = 0–47** (upper-left = **(0,0)**).
  - Matching updates are in the example `.bas` programs under `Basic_Code_Examples/` (games + screen tests).
- `RND(0)` returns a new random float 0.0–0.9999. `RND(n)` for **n ≥ 1** returns a random integer **1–n** (`RND(1)` is always `1`). Negative `n` is `?FC`. (Ports from Microsoft 8K BASIC that used `RND(1)` for a fraction should use `RND(0)` instead.)
- Comparisons return `-1` (true) or `0` (false).
- `AND`, `OR` are **bitwise** operators (matching real TRS-80 hardware). `NOT` is bitwise complement.
- `STR$(n)` includes a leading space for the sign placeholder.
- `PEEK(14400)` polls the keyboard buffer (primary method for game input).
- Multiple statements per line: `10 A=1: B=2: PRINT A+B`
- `IF ... THEN ... ELSE ...` — colons after THEN/ELSE stay in the IF clause.
- `INPUT#-1` / `PRINT#-1` for sequential tape I/O.

See `TRS80_BASIC_REFERENCE.md` for the full language reference.

---

## Desktop keyboard shortcuts

| Key | Action |
|-----|--------|
| `Esc` or `Ctrl+C` | BREAK — stop running program |
| `Ctrl+R` | Emergency reset to immediate mode |
| Right-click | Copy/paste context menu |
| Click green screen | Auto-recover immediate mode if lost |

---

## Debugging Tools

- **Debug window** — Toggle with the Debug button. Shows a timestamped execution trace (line number, step count, variable assignments, errors).
- **Variables window** — Live view of scalars, arrays, FOR loops, and GOSUB stack.
- **Step mode** — Single-step through execution with the STEP button.
- **LLM companion** — Send debug output or program state to an AI assistant (Claude, Ollama, or local HuggingFace models).

---

## How the Interpreter Works

The interpreter turns BASIC source text into execution through a five-stage pipeline.

### Stage 1 — Editing & Storage

The user types BASIC lines into either:
- The **green screen** (immediate mode, `>` prompt) — numbered lines are stored; bare commands execute immediately.
- The **input area** (text area below the screen) — edited as plain text, synced on every keystroke.

Lines are always kept sorted by line number.

### Stage 2 — Preprocessing

Before RUN, multi-statement lines are split on colons:

```
10 A=1: B=2: PRINT A+B
```
becomes three internal entries:
```
10   A=1
10.1 B=2
10.2 PRINT A+B
```

Colons inside quoted strings and after `THEN`/`ELSE` are preserved. All `DATA` statements are pre-scanned into `data_values[]` so `READ` can access them in program order.

### Stage 3 — Execution Loop

`run_program` builds parallel arrays of line numbers, commands, and pre-extracted keywords. `execute_next_line` walks through them, calling `execute_command()` for each line.

| Return | Meaning |
|--------|---------|
| `None` | Advance to the next line |
| `int`/`float` | Branch to that line number (GOTO, GOSUB, FOR/NEXT loop-back) |
| *sets `waiting_for_input`* | Pause — return to event loop; resume on input |

### Stage 4 — Command Dispatch

The pre-extracted keyword is looked up in the command handler table (`PRINT`, `LET`, `FOR`, `NEXT`, `GOTO`, `GOSUB`, `IF`, etc.). If no keyword matches but the line contains `=`, it's treated as an implicit `LET`.

### Stage 5 — Expression Evaluation

Expressions go through: fast-path checks → quote-map building → INKEY$ replacement → keyword translation (AND/OR/MOD/^ → Python/JS operators) → function dispatch → array substitution → scalar substitution → comparison wrapping → eval.

---

## Troubleshooting

- **Ollama models don't appear:** Make sure Ollama is running (`ollama list`).
- **Anthropic API not working:** Set `ANTHROPIC_API_KEY` in your shell environment.
- **Graphics seem too small:** Use the `2X` button (not available on Raspberry Pi).
- **Screen seems frozen:** Click the green screen or press `Ctrl+R`.
- **Tape data not loading:** Make sure you click **Load Tape** and select the file. In the web version, you can pre-load the tape before running the program.

## Building a Standalone Executable (PyInstaller)

```bash
pyinstaller --onefile --console \
    --exclude-module torch --exclude-module transformers \
    --exclude-module tensorflow --exclude-module keras \
    --exclude-module numpy --exclude-module scipy \
    --exclude-module pandas --exclude-module matplotlib \
    --exclude-module sklearn --exclude-module scikit-learn \
    --exclude-module onnxruntime --exclude-module chromadb \
    --exclude-module llama_cpp --exclude-module huggingface_hub \
    --exclude-module tokenizers --exclude-module sentencepiece \
    --exclude-module safetensors --exclude-module accelerate \
    --exclude-module tqdm --exclude-module sympy \
    --exclude-module PIL --exclude-module cv2 \
    --name TRS80 \
    TRS80_Aug_10_26.py
```

**macOS Gatekeeper fix** — required after every build:
```bash
xattr -cr dist/
```
Without this, macOS will block the binary from running.

**Finder double-click wrapper** — create `dist/TRS80.command`:
```bash
#!/bin/bash
cd "$(dirname "$0")"
./TRS80
```
Then `chmod +x dist/TRS80.command`. Double-click the `.command` file in Finder to launch.

> **Note:** The LLM companion (`TRS80LLMSupport.py`) is lazy-imported at runtime, so its heavy dependencies (torch, transformers, etc.) are excluded from the build. The simulator itself runs without them. If you need LLM support in the packaged build, remove the corresponding `--exclude-module` flags and expect a ~500 MB binary.

---

## Level II training corpus

The training set for `Qwen/Qwen3.8-27B`, smaller Qwen models, and LoRAs is documented in [basictraining.md](basictraining.md). The rows are `level2_corpus/out/train.jsonl` and `level2_corpus/out/val.jsonl`.

## License

This project is licensed under the MIT License. See `LICENSE`.
