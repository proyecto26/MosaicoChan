# MosaicoChan

A [Stack-chan](https://github.com/stack-chan/stack-chan) style desktop robot built around the [ESP-Mosaico](https://mosaico.ai) instead of an M5Stack.

**[Build it in 3D](https://proyecto26.com/MosaicoChan/)** · **[SolveSpace project](case/solvespace/README.md)**

Scroll to take the robot apart on the desk and build it again in ten steps, pick a part to see its print file, turn the head, or download a SolveSpace ZIP with the current pose. To use the page offline, download `docs/index.html` and open it in your browser.

![MosaicoChan turning its head left and right and tilting it up and down: Blender render of the printed parts](docs/images/mosaicochan_pan_tilt.gif)

*Blender render of the parts to print (dock, shell, feet and the two bracket halves) with the ESP-Mosaico enclosure, turning on the pan servo axis and tilting from -5 to +45 degrees, the range checked for collisions. The Blender file is [`case/docs/mosaicochan_assembly.blend`](case/docs/mosaicochan_assembly.blend). The ESP-Mosaico model is the official enclosure without its display, so the module looks open.*

| | | |
| --- | --- | --- |
| ![3/4 front view from the left](docs/images/photos/front_left.jpg) | ![3/4 front view from the right, with the mosaico-chan engraving](docs/images/photos/front_right.jpg) | ![Side view](docs/images/photos/side.jpg) |
| ![Back view, open shell with the servo bracket](docs/images/photos/back.jpg) | ![Head tilted up 30 degrees](docs/images/photos/tilt30.jpg) | ![Head turned 40 degrees](docs/images/photos/pan40.jpg) |

*Below: AI-generated photos, not real ones: nothing has been printed yet. Codex made each one from a CAD render of the full assembly, used for the geometry, product images of the ESP-Mosaico, used for the module in its black version, and an earlier concept photo, used only for the setting and light. The screen face and the desk are invented, and the pin labels on the module are not legible. The exact geometry is in the drawing below and in [docs/validation.md](docs/validation.md).*

![MosaicoChan head assembly, CAD drawing](case/docs/assembly.png)

> **Status: v0.2, not printed or assembled yet.** The dock was modelled from measurements of the official ESP-Mosaico enclosure and the Stack-chan shell. Expect to adjust tolerances after the first print. See [what is verified](#what-is-verified-and-what-is-not).

## How it works

The ESP-Mosaico is 44.9 x 44.9 x 11.1 mm, so it does not fit the 54 mm M5Stack shells. Instead of redesigning the whole robot, MosaicoChan keeps the proven Stack-chan v0 mechanics for the SCS0009 serial servo and replaces only the M5Stack with one new part, the **Mosaico dock**:

- **Magnetic mount.** Two 10 x 5 x 3 mm magnets sit behind a 1.3 mm skin, over the place the official ESP-Mosaico battery base uses. The Mosaico snaps on and comes off without tools.
- **No visible cables.** An ear on the right side hides a 2x10 pin header. The Mosaico slides onto it, so 5 V, the servo bus and I2C all go through the right module slot (H1). The left slot (H2) stays free for the camera module.
- **Same screws as Stack-chan.** The dock bolts onto the four M3 holes of the stock `shell_SCS0009`.

![Exploded view](case/docs/assembly_exploded.png)

## Printed parts

Everything needed is in [`case/`](case/).

| Part | File | Notes |
|---|---|---|
| Mosaico dock | [`case/mosaico_dock.step`](case/mosaico_dock.step), `.stl` | New. CadQuery source in `case/src` |
| Shell | [`case/shell_mosaicochan`](case/) | Stack-chan `shell_SCS0009` with the side engraving changed from "stack-chan" to "mosaico-chan" |
| Feet | `case/third_party/stack-chan/feet_SCS0009` | From Stack-chan, used as is |
| Bracket | `case/third_party/stack-chan/bracket_SCS0009_f`, `_b` | From Stack-chan, used as is |

Reference models of the ESP-Mosaico enclosure and its official battery base are in [`case/third_party/esp-mosaico`](case/third_party/esp-mosaico/). Third-party files keep their own licenses, see [`case/third_party/README.md`](case/third_party/README.md).

## Design decisions

The short version. The reasoning is in [docs/design-decisions.md](docs/design-decisions.md).

| Question | Decision |
|---|---|
| Servo bus | A dedicated UART on the right slot: TX on GPIO47, RX on GPIO46. UART0 stays free for logs |
| Sensors | Inside the head, on the shared I2C bus of the right slot |
| Battery | 18650, charger and switch in a base under the feet (planned for v0.2) |
| Mosaico mount | Magnets plus slide-on header, no screws |
| Add-ons | The base is the part to swap. It joins the head with one servo horn, one screw and a 3-pin connector (GND, 5 V, servo bus) |

## Hardware

Full list with quantities in [docs/bom.md](docs/bom.md). Wiring in [docs/wiring.md](docs/wiring.md).

- ESP-Mosaico core unit (V1.2)
- 2 x Feetech SCS0009 serial bus servos (pan and tilt)
- PN532 NFC module, APDS-9960 gesture sensor, MPR121 touch sensor
- SD3078 RTC module with a CR1220 coin cell
- 18650 cell with holder, USB-C charge and 5 V 2 A boost module, SS-12D00 slide switch
- 1000 uF capacitor across the servo supply and 1 kOhm resistor for the servo bus
- JST XH 3-pin connector pair with cable, and thin stranded wire (26 to 28 AWG)
- For the dock: 2x10 right-angle pin header (2.54 mm), 2 magnets 10 x 5 x 3 mm, 4 M3 nuts, 4 M3 x 10 screws, glue
- For the Stack-chan parts: 4 M2 x 4 screws and 2 M2 x 8 screws
- Printed parts: dock, shell, feet and the two bracket halves

The battery parts (cell, holder, charge module, switch) are for the base, which is not modelled yet. Until then the robot runs from the USB-C port of the Mosaico, which needs the dock in `case/fdm` and limits how far the head turns ([details](case/fdm/README.md#assembly-order)).

## Getting the printed parts

**Print them yourself.** Use the files in [`case/fdm`](case/fdm/), made for filament printers and already turned to their print position. PLA or PETG, 0.2 mm layers. They are designed to print without supports.

**Order them.** Any service that accepts STEP or STL works. Upload `case/mosaico_dock.step` and `case/shell_mosaicochan.step`, plus the feet and two bracket files from `case/third_party/stack-chan`. If the service prints in filament (FDM), send the files in `case/fdm` instead, and do not mix the two sets. For a robot that moves, prefer a tough material (MJF nylon or FDM PETG) over standard SLA resin, which is brittle around screws. The dock has no wall thinner than 1.2 mm. [docs/ordering.md](docs/ordering.md) has the settings and reference prices of a real quote.

## What is verified and what is not

Verified in CAD:
- The dock is a valid solid and exports a watertight STL.
- It does not intersect the Stack-chan `shell_SCS0009` STEP or a 44.9 x 44.9 x 11.1 mm block in the Mosaico position.
- Header pin positions, magnet positions and the M3 pattern come from direct measurement of the official STL and STEP files.
- The full robot (feet, bracket, shell, dock and a Mosaico block) has no interference at rest, pans freely and tilts from -5 to +45 degrees without collision. With servos modelled from the Feetech drawing, +40 is a safer upper limit. Details, masses and renders in [docs/validation.md](docs/validation.md).

Not verified yet:
- No part has been printed. Fit, magnet strength and header alignment are untested.
- The v0.2 magnet pockets are 0.62 mm off the official magnet position to fit a common magnet size. The hold with a 10 x 5 x 3 mm magnet behind 1.3 mm of plastic is untested.
- Which side is H1 (the dock assumes the viewer's right) and the pin 1 position. Check with a multimeter before applying power. The dock can be mirrored with one parameter.
- Whether the 3.3 V pin can supply the PN532 while it transmits.
- Free space inside the shell for all sensors with the SCS0009 bracket installed.

## Roadmap

- [ ] Print and test the dock, then tune clearances
- [ ] Sensor carrier for the PN532. The shell is open at the back and Stack-chan hangs its battery backpack on the bracket, so the carrier will hook onto the bracket the same way. It needs a printed bracket to check the fit
- [ ] Shell variant with a top window for the APDS-9960
- [ ] Battery base under the feet for the 18650, charger and switch
- [ ] Firmware: servo driver, avatar face, sensor drivers

The software for v1, a content robot that helps small sellers film, remake and publish videos, is specified in [docs/prd.md](docs/prd.md) and tracked in #21.

| Folder | Holds |
|---|---|
| [`firmware/`](firmware/) | ESP-IDF firmware for the ESP-Mosaico |
| [`server/`](server/) | Live voice server on the PC |
| [`web/`](web/) | QR upload page |
| [`workflows/`](workflows/) | Produce, remake, approval and publish workflows |
| [`evals/`](evals/) | Evals for the PRD's targets |

## Credits

- [Stack-chan](https://github.com/stack-chan/stack-chan) by Shinya Ishikawa and contributors, for the robot and the case this project builds on.
- [M5Stack StackChan](https://github.com/m5stack/StackChan), the product version that inspired this port.
- [ESP-Mosaico](https://mosaico.ai) by Espressif.

## License

MIT for the original files in this repository, see [LICENSE](LICENSE). The files under `case/third_party` are not MIT: they keep the licenses of their authors, listed in [`case/third_party/README.md`](case/third_party/README.md).
