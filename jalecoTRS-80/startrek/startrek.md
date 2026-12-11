# How Super Star Trek runs on the Jaleco

**[▶ Play Super Star Trek in your browser](https://jmrothberg.github.io/TRS-80-Simulator/play/?game=startrek)**

**[Open the BASIC game — STARTREK.bas](../../einkTRS-80/fpga_storage/STARTREK.bas)**

Start with BASIC lines 221–225 to see the Enterprise drawn out of text. Jump to line 2300 to see how the game asks for a course, or 3990 to see how long-range sensors scan the eight quadrants around you and the one you occupy. These are BASIC line numbers printed at the start of each statement.

## From a text file to a playable game

The game rules are written in **BASIC**. An **interpreter** is a program that reads those rules and carries them out. We bundle the 1977 Ohio Scientific edition of Microsoft BASIC for the 6502 processor inside the cartridge. The Jaleco supplies the NES emulator. Selecting the game loads both the listing and the interpreter, so there is no separate BASIC installation. [Exact interpreter source used by the build](https://github.com/mist64/msbasic/tree/2a0bc2fe0db13f8cf1b5c40b1d5617263cdb9cb4)

```mermaid
flowchart TD
    subgraph build["On the computer · building the game"]
        game["STARTREK.bas<br/>Game rules, ship drawing and compass"] --> tools["Python build script and cc65 tools"]
        basic["Microsoft BASIC interpreter<br/>Understands commands like PRINT and INPUT"] --> tools
        ui["C and 6502 assembly<br/>Menus, map, buttons and startup"] --> tools
        tools --> rom["STARTREK.NES<br/>Playable cartridge image"]
        rom --> zip["STARTREK.zip<br/>Packaged for the Jaleco SD card"]
    end
    subgraph play["On the Jaleco · playing one turn"]
        zip --> launch["Select STARTREK.zip in the game menu"]
        launch --> run["NES emulator runs the cartridge"]
        run --> turn["BASIC asks for a course"]
        turn --> pick["You pick a heading with the D-pad"]
        pick --> move["BASIC uses your heading and warp factor"]
        move --> map["The screen shows the updated sector"]
    end
```

## Follow one turn through the code

1. **BASIC asks for a heading.** Choose **NAV**. In the shared listing, line 2300 prints `COURSE (1-8)`. The NES build shows the interactive compass at that point. Line 2301 reads the chosen heading into `C1`, and line 2360 reads the distance you enter on the warp keypad. [Read the navigation routine](../../einkTRS-80/fpga_storage/STARTREK.bas#L117)
2. **C turns a button press into a number.** The `choose()` function recognizes the course prompt and opens `compass()` below the map. The nine compass cells come straight from BASIC lines 4232–4236. Move right from the center and press **A**. The C code sends the character `1`, the original game's heading for east. [Read the controller and screen code](ui.c)
3. **Assembly hands the answer to BASIC.** The interpreter calls `read_key`, which returns the characters of the answer followed by Enter. BASIC can now read `1` as if you had typed it. When BASIC prints the result, `write_char` passes its output to C for display. [Read the interpreter connections](runtime.s) · [Read the NES controller and display routines](../console.s)

## What gets built

Python reads the shared listing and turns keywords such as `PRINT` into short numeric codes the interpreter recognizes. It also takes the title drawing and compass from the listing, adjusts text to fit the screen, and translates the TRS-80 random-number call for Ohio Scientific BASIC. To see exactly how the cartridge edition differs from the shared text, look for `LAYOUT` and `listing()`. Python runs on the computer during the build. [Read the build script](build.py)

The build tools combine that prepared listing, the interpreter, and the NES code into `STARTREK.NES`. The program stays in read-only cartridge memory. The MMC3 cartridge layout provides 8 KiB of writable memory for things that change during play, including BASIC variables and the map display. The packager encodes the image as `STARTREK.ky` inside `STARTREK.zip` for the Jaleco launcher. [Cartridge memory layout](trek.cfg) · [ZIP packager](../build.py) · [Build and SD card instructions](../README.md#build-and-put-a-game-on-the-card)

## Bridge controls

- **A** or **Start** begins the mission. Pick commands with the D-pad and **A**. On the number pad, **A** enters a digit, **B** erases, and **Start** submits. The decimal point allows fractional courses and warp factors. The comma separates a pair of coordinates.
- **NAV** and **TOR** use the original compass. Move from the center toward a heading and press **A**, or press **B** for the number pad. Choose **NAV** with a sector map, long-range scan, or galactic record on screen. The compass opens beneath it. Confirm a heading with **A** and the warp keypad takes the compass’s place. Your heading and current warp limit appear beside the keypad. Enter a distance (try `.1` for one sector) and press **Start**. A torpedo fires as soon as you confirm its heading.
- **SRS** shows the sector. The Enterprise is yellow, Klingons are red, stars are white, and starbases are cyan.
- **LRS** shows a 3×3 scan. Read each three-digit result as Klingons, bases, and stars, in that order. A reading of `105` means one Klingon, zero bases, and five stars.
- **COM → Galaxy record** recalls scanned quadrants. An ellipsis marks an unscanned quadrant. The computer can also show region names, report mission status, plot courses to Klingons and bases, and calculate a direction and distance between two positions.

## Could BASIC run on its own?

Yes. A separate cartridge could open at an `OK` prompt, accept numbered lines from the on-screen keyboard, and use this interpreter to `LIST`, edit, and `RUN` a program in RAM. The existing Hello World cartridge already has the keyboard and a small editor. It implements its own limited set of commands. Star Trek already has the fuller interpreter, but boots directly into the game. [Hello World editor](../basic.c)

Saving an editable `.BAS` file to microSD would need a way for a running cartridge to write files. We have verified that the Jaleco menu reads games from the card. File writing from inside a game is still unverified. The current Star Trek build boots in the Nestopia NES emulator. Its boot on the physical GV300-KY8 still needs confirmation.
