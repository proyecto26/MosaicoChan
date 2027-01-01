# MosaicoChan

A [Stack-chan](https://github.com/stack-chan/stack-chan) style desktop robot built around the [ESP-Mosaico](https://mosaico.ai) instead of an M5Stack.

**[Build it in 3D](docs/index.html)** · **[SolveSpace project](case/solvespace/README.md)**

Download `docs/index.html` and open it in your browser. Scroll to take the robot apart on the desk and build it again in eleven steps, pick a part to see its print file, turn the head, or download a SolveSpace ZIP with the current pose. The page works offline.

<div align="center">
  
  [![MosaicoChan trailer: the robot smiles, comes apart into its printed parts on a cutting mat, changes filament color and is built again step by step](docs/images/mosaicochan_trailer.gif)](https://youtu.be/OxT5_NcI3DI)

</div>

*The v0.2 trailer, filmed frame by frame in the 3D viewer. [Watch it with sound on YouTube](https://youtu.be/OxT5_NcI3DI). The head pans freely and tilts from -5 to +45 degrees, the range checked for collisions in [docs/validation.md](docs/validation.md).*

| | | |
| --- | --- | --- |
| ![3/4 front view from the left](docs/images/photos/front_left.jpg) | ![3/4 front view from the right, with the mosaico-chan engraving](docs/images/photos/front_right.jpg) | ![Side view](docs/images/photos/side.jpg) |
| ![Back view, open shell with the servo bracket](docs/images/photos/back.jpg) | ![Head tilted up 30 degrees](docs/images/photos/tilt30.jpg) | ![Head turned 40 degrees](docs/images/photos/pan40.jpg) |

*Above: AI-generated photos, not real ones. They show the v0.2 dock. Codex made each one from a CAD render of the full assembly, used for the geometry, product images of the ESP-Mosaico, used for the module in its black version, and an earlier concept photo, used only for the setting and light. The screen face and the desk are invented, and the pin labels on the module are not legible. The exact geometry is in the drawing below.*

![MosaicoChan in CAD: cream shell and feet, green dock, and the ESP-Mosaico as its face](case/docs/assembly.png)

> **Dock v0.5 · CAD prototype.** The four magnets now stand in the corners, the way loose ones settle on the back of a real ESP-Mosaico. [See them through the plate](docs/index.html#dock) or [print the FDM dock](case/fdm/mosaico_dock_fdm.stl). Do not print the v0.2 dock: the module pushes magnets away from the place it used.

## How it works

The ESP-Mosaico is 44.9 x 44.9 x 11.1 mm, so it does not fit the 54 mm M5Stack shells. Instead of redesigning the whole robot, MosaicoChan keeps the proven Stack-chan v0 mechanics for the SCS0009 serial servo and replaces only the M5Stack with one new part, the **Mosaico dock**:

- **Magnetic mount.** The Mosaico has a magnet in each corner. A 10 × 5 × 3 mm block stands behind each one, under 0.8 mm of plastic (0.6 mm in the filament dock). The shell closes the pockets, so there is no glue. [Why there](docs/design-decisions.md#4-mosaico-mount-magnets-and-a-slide-on-header).
- **Removable face.** Lay the module flat on the dock and slide it 8 mm to the right. Its pins are already in the slot and disappear into the ear. Four grooves guide the screw heads on its back.
- **Open edges.** Nothing covers the other three sides. The USB-C port stays free, and there is room for another ESP-Mosaico on the left or on top.
- **Power at the neck.** A 5 V supply plugs into a small socket on top of the neck, which turns with the head. So no power wire crosses the joint that turns. There is [no battery yet](docs/design-decisions.md#where-a-battery-could-go).
- **Same screws as Stack-chan.** The dock goes on the four M3 holes of the stock `shell_SCS0009`. The M3 × 10 screws cut their own thread in the plate.

![Exploded view, from left to right: ESP-Mosaico, header, dock, four standing magnets, shell and four screws](case/docs/assembly_exploded.png)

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
| Power | A 5 V supply at the neck, with a switch in its cable. No battery yet |
| Mosaico mount | Magnets plus slide-on header, no screws |
| Add-ons | The base is the part to swap. It joins the head with one servo horn, one screw and a 3-pin connector (GND, 5 V, servo bus) |

## Hardware

Full list with quantities in [docs/bom.md](docs/bom.md). Wiring in [docs/wiring.md](docs/wiring.md).

- ESP-Mosaico core unit (V1.2)
- 2 x Feetech SCS0009 serial bus servos (pan and tilt)
- 5 V, 2 A power supply, with a switch in its cable
- 470 uF capacitor across the 5 V and 1 kOhm resistor for the servo bus
- JST XH 2-pin connector pair with 22 AWG cable, and thin stranded wire (26 to 28 AWG)
- For the dock: 2x10 right-angle pin header (2.54 mm), 4 magnets 10 x 5 x 3 mm, 4 M3 x 10 screws, foam tape
- For the Stack-chan parts: 4 M2 x 4 screws and 2 M2 x 8 screws
- Printed parts: dock, shell, feet and the two bracket halves
- To borrow for the first tests: a USB adapter for serial bus servos and an oscilloscope

The sensors (NFC, gestures, touch and a clock) come later, because their places in the head are not drawn yet.

A USB-C cable fits with the face on, but it limits how far the head turns ([details](case/fdm/README.md#assembly-order)).

## Getting the printed parts

**Print them yourself.** Use the files in [`case/fdm`](case/fdm/), made for filament printers and already turned to their print position. PLA or PETG, 0.2 mm layers. They are designed to print without supports.

**Order them.** Any service that accepts STEP or STL works. Upload `case/mosaico_dock.step` and `case/shell_mosaicochan.step`, plus the feet and two bracket files from `case/third_party/stack-chan`. If the service prints in filament (FDM), send the five parts in [`case/fdm`](case/fdm/) instead, and do not mix the two sets. For a robot that moves, prefer a tough material (MJF nylon or FDM PETG) over standard SLA resin, which is brittle around screws. [docs/ordering.md](docs/ordering.md) has the settings and reference prices of a real quote.

## What is verified and what is not

Verified in CAD:
- The dock is a valid solid and exports a watertight STL.
- It does not intersect the Stack-chan `shell_SCS0009` STEP or a 44.9 x 44.9 x 11.1 mm block in the Mosaico position. The module goes on with its header already plugged in and soldered, without touching the dock.
- A second ESP-Mosaico on the left or on top does not touch the dock or the shell.
- The M3 centres, the header rows and the screw heads of the Mosaico come from the reference models. The magnets stand as four loose blocks did on a real module ([measurements](case/README.md#measurements-used)).
- The full robot (feet, bracket, shell, dock and a Mosaico block) has no interference at rest, pans freely and tilts from -5 to +45 degrees without collision. With servos modelled from the Feetech drawing, +40 is a safer upper limit. Details, masses and renders in [docs/validation.md](docs/validation.md).

Taken from the [Espressif guide](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32s31/esp-mosaico/user_guide.html): with the screen facing you and the USB-C port down, the header goes into the slot on the right, with its power pins at the top. Their names are printed on the case ([wiring](docs/wiring.md)). Still find GND with a multimeter before applying power.

Not verified yet:
- Nobody has printed the v0.5 dock. Start with [the first print](docs/validation.md#the-first-print), by hand and without power. The pull is an estimate, 1.2 to 2.7 N per corner with N35 blocks ([how](case/src/magnet_pull.py)). Check it on your module, and how the M3 screws hold in your material.
- The height of the neck. The models use a gap of 4.67 mm between the feet and the brackets ([measure yours](docs/validation.md#the-first-print)).
- Powered movement. Test [each servo alone](docs/validation.md#each-servo-alone) before the build, and go through [these checks](docs/validation.md#before-you-switch-the-5-v-on) after it. The firmware that keeps the head still when the 5 V fail has only run against simulated servos.
- A battery. [Its place is not decided](docs/design-decisions.md#where-a-battery-could-go), and no cell or charger has been tried.
- The voltage the servos send back on their data wire. GPIO46 takes 3.3 V ([what to check](docs/wiring.md#servo-bus)).
- Whether the 3.3 V pin can supply the PN532 while it transmits.
- The places of the sensors inside the shell, and how well a tag reads through the back.

## Roadmap

- [ ] Print the v0.5 dock, measure the neck, then tune clearances
- [ ] Read a real tag through the back of the robot on the desk, then draw the holder of the PN532
- [ ] Shell variant with a top window for the APDS-9960
- [ ] Decide [where a battery goes](docs/design-decisions.md#where-a-battery-could-go), then test an exact cell and charger on the bench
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
