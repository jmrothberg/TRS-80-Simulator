# Midway Campaign on the Jaleco

**[▶ Play Midway Campaign in your browser](https://jmrothberg.github.io/TRS-80-Simulator/play/?game=midway)**

Choose **MIDWAY.zip** on the Jaleco GV300-KY8. At the carrier silhouette, press **A** or **Start** to begin. **B** opens the field guide. On the orders screen you can reopen **Help** without advancing time. [Original TRS-80 BASIC campaign](../../Basic_Code_Examples/Midway_Campaign_TRS80.bas) · [Original instructions](../../Basic_Code_Examples/MIDWAY.DAT)

## Your first sortie

1. Start at **Orders**. If you already see **Choose flight deck** and are unsure which order you opened, press **B** to return. **CAP** is optional. Fighters assigned there defend the fleet.
2. Choose **Arm → Enterprise**. Enter the numbers of F4F fighters, SBD dive bombers, and TBD torpedo bombers separately. Try `5`, `20`, and `6`. Press **Start** after each number. On the keypad, move to a digit and press **A** to type it. The pool above it shows the available aircraft. Include at least one SBD or TBD bomber.
3. Choose **One tick**. The clock advances 30–59 minutes. The deck changes from **ARM** to **READY**. Scouts may find targets. **Wait hrs** requests 1–9 hours and can end early for an event.
4. Find a red contact on the chart. If it is more than two squares away, choose **Course → TF16**, steer Enterprise toward it, and advance time with **One tick**. Both fleets move, so recheck the plot. Choose **Launch → Enterprise** when a contact is within 200 nautical miles. If there are several, choose the numbered contact and check its range. Press **A** to confirm your target. With one contact, the game targets it automatically. **ENTERPRISE STRIKE LAUNCHED!** confirms the planes are airborne. An attack must reach its target between 04:00 and 19:00. Carrier aircraft also need daylight to land. Midway Island can recover a strike later.
5. Choose **One tick** to advance the flight. The aircrews attack automatically when they arrive. Keep advancing time and read **Reports** until the surviving planes land. The aircraft can miss, take losses, return, divert, or ditch. **Reports** recalls recent messages. A full page pauses so you can read it before the simulation continues.

## Read the command board

The clock, chart, task-force headings, and four deck rows stay visible while you issue orders. The chart is north-up. Read the column letter first and then the row number. Each square spans 100 nautical miles. The contact chooser shows range from the flight deck you selected.

- **Cyan silhouettes** identify TF16 (Enterprise and Hornet), TF17 (Yorktown), and Midway Island. **Red numbers** identify detected enemy groups. Match each mark to its entry beside the chart. A plus marks a shared square. **OUT** means outside the chart.
- **HDG** is heading in degrees. **!** means enemy scouts have spotted that US task force. **??** is an unidentified enemy contact. **CV**, **TT**, and **CA** identify carriers, transports, and cruisers. Contact numbers can change after a scouting update.
- **CAP** is the fighter patrol already airborne. The **F4F**, **SBD**, and **TBD** deck columns show escort fighters, dive bombers, and torpedo bombers assigned to a strike. **Clear** returns those aircraft to the pool. **Damage** gives the individual ships' and airfield's percentages. At 60% damage a US flight deck is disabled. At 100% it is lost.

## Controller

Move the highlight with the D-pad and press **A** to select. For **Course**, choose TF16 or TF17 and move from the center of the compass. North is 000°, east 090°, south 180°, and west 270°. **A** or **Start** sets the highlighted heading. **B** lets you enter an exact course from 0 to 360 degrees.

On a number pad, **A** types a digit, **B** erases, and **Start** or **OK** submits. **B** on an empty field cancels the order. **Left/Right** turns pages in Reports and Help. On the final report, return to the replay prompt and press **Start** for a fresh campaign.

## How the port works

The build tokenizes the original listing and bundles it with the same Ohio Scientific Microsoft BASIC interpreter used by Super Star Trek. BASIC runs the campaign clock, scouting, enemy decisions, strike and patrol combat, damage, recovery, and victory scoring. The NES interface supplies answers to BASIC's original order prompts. A small BASIC routine copies display values into cartridge RAM for the chart and deck board. The controller help is built into the cartridge. [Build and dialect adaptations](build.py) · [Display values](display.bas) · [Controller and screens](ui.c) · [Cartridge memory layout](midway.cfg)

Build from `jalecoTRS-80/` with `python3 midway/build.py`. Use `build/MIDWAY.NES` in a desktop NES emulator or the cataloged `/ROMS/nes/MIDWAY.zip` on the Jaleco card. [Build tools and card layout](../README.md#build-and-put-a-game-on-the-card)
