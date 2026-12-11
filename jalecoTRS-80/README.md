# BASIC cartridges for the Jaleco Retro TV (GV300-KY8)

The Jaleco’s game menu launches three NES cartridges from the SD card. Choose **TRS80 BASIC.zip** to type a short program, **STARTREK.zip** to fly the Enterprise, or **MIDWAY.zip** to command the US carriers.

**[▶ Play Super Star Trek](https://jmrothberg.github.io/TRS-80-Simulator/play/?game=startrek)**　·　**[▶ Play Midway Campaign](https://jmrothberg.github.io/TRS-80-Simulator/play/?game=midway)**

In the browser, use the arrow keys, **A** and **B** for the matching controller buttons, and **Enter** for Start. **Z** or **Space** also presses A, and **X** also presses B. Touch controls appear on phones and tablets.

## TRS80 BASIC

The cartridge runs the shared `hello.bas`, prints **HELLO WORLD**, then opens a BASIC prompt and an on-screen keyboard. Move with the D-pad. Press **A** to type the highlighted key, **B** to erase, **Select** for a space, and **Start** to enter the line. The bottom row includes **Space**, **List**, **Run**, and **Enter**. [Read hello.bas](../einkTRS-80/fpga_storage/hello.bas)

Try typing `20 PRINT "HELLO JALECO"`, press **Start**, then choose **Run**. This replaces line 20. A line number by itself deletes that line. **List** shows the program and **New** clears it. The editor holds eight numbered lines with up to 56 characters per input line. Its small C interpreter handles `REM` and `PRINT` with quoted text or an unsigned integer. Edits live in RAM until reset. [Editor, keyboard and interpreter](basic.c)

## Super Star Trek

Press **A** or **Start** at the Enterprise drawing. Use the D-pad and **A** to give orders. This cartridge includes its own 6502 Microsoft BASIC interpreter to execute the shared 1978 game. The guide walks through a turn from the controller to the BASIC code and back to the map. [How Star Trek works and how to play](startrek/startrek.md) · [Read the BASIC game](../einkTRS-80/fpga_storage/STARTREK.bas)

## Midway Campaign

Choose **MIDWAY.zip**. Use **A** to begin or **B** for the field guide. Issue orders with the map and deck status visible. [First sortie and controls](midway/README.md) · [Read the BASIC game](../Basic_Code_Examples/Midway_Campaign_TRS80.bas)

## Build and put a game on the card

From this folder, use Python 3 with the cc65 tools on your PATH. The first build of either campaign also uses Git and an internet connection to fetch the interpreter.

```sh
python3 build.py
python3 startrek/build.py
python3 midway/build.py
```

Each build writes two files under `build/`. Open `TRS80 BASIC.nes`, `STARTREK.NES`, or `MIDWAY.NES` in a desktop NES emulator. On the prepared Jaleco SD card, replace the matching archive in `/ROMS/nes/` with `TRS80 BASIC.zip`, `STARTREK.zip`, or `MIDWAY.zip`. Keep it zipped. The archive contains the encoded cartridge with a `.ky` extension. The stock launcher looks up each title in `/ROMS/lsit` (the spelling on the card). A fresh card needs a matching catalog entry for each title.

The browser player serves the plain NES cartridges from [docs/play/roms](../docs/play/roms). After rebuilding a campaign for publication, copy its updated `.NES` there. GitHub Pages serves the player and cartridges from `main/docs`.

## Where the code lives

- The Hello World editor and language commands are in [basic.c](basic.c). Its [build script](build.py) imports the listing and [shared font](../microTRS-80/font5x8.py). All three builds use its Jaleco ZIP packager.
- All three games use [console.s](console.s) to start the NES, draw text rows, and read the controller. The [Hello World memory layout](nrom.cfg) tells the build tools where its code, data, and graphics belong.
- The [startrek folder](startrek/startrek.md) contains the game's build script, screen and controller interface, interpreter connections, and cartridge memory layout. The editable BASIC listing lives in the shared program library.
- The [midway folder](midway/README.md) contains the build, fleet chart, controller interface, and guide for Midway Campaign.
