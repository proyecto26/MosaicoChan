# Bill of materials (v0.2)

Quantities are for one robot.

## Electronics

| Qty | Part | Notes |
|---|---|---|
| 1 | ESP-Mosaico core unit, V1.2 | |
| 2 | Feetech SCS0009 serial bus servo | Pan and tilt |
| 1 | PN532 NFC V3 module | I2C mode |
| 1 | APDS-9960 proximity, light and gesture sensor | |
| 1 | MPR121 capacitive touch module | |
| 1 | SD3078 RTC module | |
| 1 | CR1220 coin cell | Backup for the RTC. Some modules ship without it |
| 1 | EVE INR18650 cell, 3.6 V 2500 mAh | |
| 1 | 18650 holder, panel-mount type | |
| 1 | USB-C charge and 5 V 2 A boost module | |
| 1 | SS-12D00 slide switch | |
| 1 | 1000 uF 50 V electrolytic capacitor | Across the servo supply |
| 1 | 1 kOhm resistor | Servo bus TX |
| 1 | JST XH 3-pin connector pair with cable, 2.5 mm pitch | Between base and head: GND, 5 V and servo data ([pins](wiring.md#base-connector)). 22 AWG for GND and 5 V |
| | Thin stranded wire, 26 to 28 AWG | Header to sensors and servos |

The two servos ship with the same bus ID. Give one of them a different ID before connecting both, with only that servo on the bus.

## For the dock

| Qty | Part | Notes |
|---|---|---|
| 1 | 2x10 right-angle male pin header, 2.54 mm | Plugs into the right slot of the Mosaico |
| 2 | Neodymium magnet 10 x 5 x 3 mm, magnetised through the 3 mm | Two stacked 10 x 5 x 2 or one 10 x 4 x 4 also fit the pocket |
| 4 | M3 hex nut | Captive in the dock |
| 4 | M3 x 10 screw | From inside the shell into the dock |
| | Epoxy or cyanoacrylate glue | Magnets and header |

## For the Stack-chan parts

From the [Stack-chan case v0 guide](https://github.com/stack-chan/stack-chan/blob/3834f06d8430e006380d530852ccc43b9c986671/case/README.md):

| Qty | Part |
|---|---|
| 4 | M2 x 4 screw |
| 2 | M2 x 8 screw |

## Printed parts

| Qty | Part | File |
|---|---|---|
| 1 | Mosaico dock | `case/mosaico_dock.step` or `.stl` |
| 1 | Shell | `case/shell_mosaicochan` |
| 1 | Feet | `case/third_party/stack-chan/feet_SCS0009` |
| 1 | Bracket, front and back | `case/third_party/stack-chan/bracket_SCS0009_f` and `_b` |

These files are for a print service in MJF nylon. On a filament printer, print the five files in [`case/fdm`](../case/fdm/) instead. Do not mix the dock and shell of the two sets.

## Buying notes

- **Magnets.** 10 x 5 x 3 mm blocks come in packs of 20 for a few dollars. Check the polarity against the Mosaico before gluing: hold the magnet on the back of the Mosaico, mark the outer face, and put that face towards the skin of the pocket.
- **Right-angle header.** Sold in bags of 10 as "2x10 double row right angle male, 2.54 mm". A 2x20 strip cut in half also works.
- **SD3078.** The breakout with a CR1220 holder is the common one.
- **Small hardware.** M3 nuts, M3 x 10 screws, M2 screws, the resistor, the capacitor and wire are cheaper at a local electronics shop than shipped one by one.
- **18650 cells** are restricted in air mail. Buy them locally.
- **Printed parts.** See [ordering.md](ordering.md) for the settings and prices of a print service order.

## Not needed with the dock

The first parts list for this project had two long-pin 10-pin female headers and Dupont jumper wires, to plug into the side slot from outside. The dock replaces them with the right-angle header and soldered wires. Keep them for bench testing before the dock is printed.
