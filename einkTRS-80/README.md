# einkTRS-80 for Xteink X4 Classic and X4 Pro

This firmware runs the project's Level II BASIC interpreter on the reader's ESP32-S3. The landscape screen displays a 64×16 text console and 128×48 BASIC graphics. Both models support Bluetooth LE HID keyboards and relative-pointer trackpads. The Pro also has a touch keyboard. It accepts text BASIC listings and program data. Binary Z80 programs and TRSDOS disk images require a different emulator. Sound commands execute silently.

- **X4 Classic** boots to the BASIC prompt. Press **Back** for the program menu. [Classic firmware](firmware/trs80-x4-classic-firmware.zip)
- **X4 Pro** boots to the **Programs** icon window when the card is mounted. Tap an icon to run a program or **BASIC** to type. [Pro firmware](firmware/trs80-x4-pro-firmware.zip)

For the desktop, browser, CrowPanel, and related FPGA editions, see the [platform overview](../README.md#where-it-runs).

## Programs and saves

Insert a writable FAT32 microSD card. The firmware installs 61 editable BASIC programs, 21 data files and the FPGA companion file `PATCH.BIN` in `/TRS80`. When a filename occurs in both collections, the reader ships one copy based on the newer FPGA listing. On upgrade, it replaces matching stock copies and preserves personal edits and saves. The reader runs text BASIC. Listings that use FPGA-specific machine code or peripherals can require adaptation.

On the Pro, tap a program icon to load and run it. On the Classic, choose **Menu → Load program** at an empty prompt, select a filename, then choose **Menu → Run**. Loading replaces the BASIC program in memory. Save edits first. Type `DIR` to list filenames. Press **Enter** to continue or **Esc** to stop. The BASIC prompt appears below the last filenames displayed, so you can read their spelling while typing. The Classic’s **Confirm** and **Back** buttons work as Enter and Esc. On the Pro you can also tap to advance.

Use `LIST 1010` to display one program line or `LIST 1000-1050` for a range. `LIST 1010-` starts at that number and `LIST -1010` ends there. Plain `LIST` scrolls the program. `LIST -` pauses between screens with the same Enter and Esc controls as `DIR`.

For Scott Adams, choose **Menu → Scott Adams**, select a data file such as **ADV01.DAT** (Adventureland), and press **Confirm** on the Classic or tap the filename on the Pro. You can also type `ADVENTURE ADV01.DAT`. The reader opens `SCOTTADV.BAS` and the chosen data file from the card. Answer **N** to start or **Y** to restore. During play, `SAVE` and `RESTORE` use a single shared `/TRS80/SAVE.DAT` slot. Saving in another adventure replaces the previous save.

To write a new program, enter each line below separately. After the `SAVED` message, the file is on the card. After a restart, enter `LOAD HELLO` and `RUN`.

```basic
NEW
10 PRINT "HELLO FROM MY TRS-80"
SAVE HELLO
RUN
```

`SAVE HELLO` writes `/TRS80/HELLO.BAS`. File channels and tape output use the same directory. Close output channels with `CLOSE` or `TAPECLOSE` to finish writing before removing power or the card.

## Pair a keyboard and trackpad

The MRSVI combination keyboard and trackpad advertises as **A8** on the tested Classic. Put the keyboard in Bluetooth pairing mode. On the Classic, press **Back**, then **Confirm** on **Bluetooth**. On the Pro, tap **Menu → Bluetooth**. The reader scans for four seconds. Highlight **Pair** followed by the keyboard's name and select it. **Next device** cycles through other results and **Scan again** repeats discovery. If a six-digit passkey appears, type it on the external keyboard and press its Return key. Select **Done** or press Back when connected. The reader remembers bonded devices and tries to reconnect them after startup.

Type BASIC directly on the keyboard. During gameplay, swipe the trackpad up/down/left/right to send the loaded game's direction key. A primary click fires. The keyboard's arrows also map to game directions. Escape or Ctrl-C interrupts BASIC. The trackpad requires relative mouse reports over BLE.

## X4 Classic controls

The Classic opens to the BASIC console with the on-screen keyboard hidden. **Back** opens the menu. The side page buttons change rows, the front arrows move across a row and **Confirm** selects the outlined item. During gameplay the side buttons move up/down, the arrows move left/right and Confirm fires. **Menu → Break** interrupts the program. A USB serial terminal can also type BASIC commands and control the pairing menu with `BTSCAN`, `BTNEXT`, `BTPAIR`, `BTSTATUS`, and `BTDONE`.

## X4 Pro touch controls

The Pro starts in **Programs**, a Finder-style icon window for every `.BAS` file in `/TRS80`, including programs you save yourself. Tap **Next** or **Prev** to browse, tap an icon to run it, or tap **BASIC** for the prompt. The Scott Adams icon opens the adventure data picker. At an empty BASIC prompt, tap **Programs** to reopen the window and rescan the card.

Tap **Menu** at the top right for **Bluetooth** device selection and pairing or **Touch keypad**. The keypad opens along the bottom. Choose **Menu → Hide keypad** to put it away. **Symbols** gives access to quotes, parentheses, arithmetic operators, and other punctuation. **Menu → Joystick** puts directions and Fire under the console. Holding a direction repeats the game's movement key. The pad feeds both `INKEY$` and `PEEK(14400)`.

Loading Snake or PAC_CS selects W/A/S/D. Invaders, Breakout and Falling Star use A/S for left/right. Asteroid uses Z/X for rotation, Up for thrust and Fire for space. **Menu → Keys** cycles the mapping manually. **Menu → Break** interrupts a running program, including one waiting for input. A USB serial terminal at 115200 also accepts BASIC commands.

## Display and build

Display updates run on a separate core. The interpreter submits the latest changed frame at most once every 135 ms (about 7 updates/s). The reader probes its panel at boot. UC8279 revisions 0x02 and 0x68 use the Macintosh port's differential window, 20 MHz SPI and tuned DU refresh. Revision 0x02 has a full refresh at startup and no periodic full-screen cleanup. Revision 0x68 follows the Macintosh maintenance cadence. Other panels use the driver's default refresh settings. Both tested readers identified their panel as UC8279 revision 0x02 at boot, mounted the microSD card, and completed the first refresh with fast mode enabled. On the Classic, a BASIC program saved to the card also loaded and ran after a restart. The 135 ms interval is a firmware target. Physical frame rate and ghosting are unmeasured.

Download the [X4 Classic firmware](firmware/trs80-x4-classic-firmware.zip) or [X4 Pro firmware](firmware/trs80-x4-pro-firmware.zip). To build from source, run the following in this directory with Git, Make, Python 3 and PlatformIO installed.

```sh
./setup.sh
pio run -e x4-classic
python3 test_reader.py
python3 package.py x4-classic
```

Use `x4-pro` in both commands to build the Pro edition. Match the firmware ZIP to the model printed on the reader. The firmware ZIP and [editable SD library ZIP](firmware/trs80-sd-library.zip) are generated in `build/`. Extract the SD library ZIP onto a blank card to install it manually. To install the firmware, extract the firmware ZIP, put the intended reader in USB download mode, and run the following from the extracted directory, substituting its serial port. The four flash addresses are supplied in `flash_args`.

```sh
esptool --chip esp32s3 --port PORT write-flash @flash_args
```

The build embeds the shared interpreter from `../microTRS-80/main.py` and font from `../microTRS-80/font5x8.py`. `reader.py` implements the menu, input and BASIC file adapter. `src/` connects MicroPython to the FreeInk display, touch and SD drivers. `vm/` configures the embedded MicroPython runtime. The setup script pins MicroPython and Ink-boy and applies the Macintosh port's quiet-refresh patch.

`fpga_storage/` contains the imported JMR BASIC FPGA programs and data. Its Scott Adams driver includes host-tested action-chain and counter fixes. `catalog.py` selects the same files for the firmware and the SD download.
