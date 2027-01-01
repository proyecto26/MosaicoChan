# Bill of materials (dock v0.5)

Quantities are for one robot that runs from a 5 V supply. Parts under "later" are not needed to build it.

## Electronics

| Qty | Part | Notes |
|---|---|---|
| 1 | ESP-Mosaico core unit, V1.2 | |
| 2 | Feetech SCS0009 serial bus servo | Pan and tilt |
| 1 | Power supply, 5 V and 2 A | Powers the servos and the Mosaico. For the first tests, one with a current limit |
| 1 | Switch for its cable, 3 A or more | Within reach of your hand. It is what always stops the servos |
| 1 | JST XH 2-pin connector pair with 22 AWG cable, 2.5 mm pitch | The 5 V socket on the neck, and the plug for the supply ([how](wiring.md#power)). The contacts are rated for 3 A with that wire, and for less with thinner wire |
| 1 | 470 uF electrolytic capacitor, 10 V, 8 × 12 mm | Across the 5 V, at the plug of the supply. Its size is a first guess |
| 1 | 1 kOhm resistor | Servo bus TX, in the wire of pin `47` |
| 1 | SN74LVC1G125 buffer, on a small board | Servo bus RX, in the wire of pin `46`. You can leave it out if the white wire of your servos was measured at 3.3 V or less ([why](wiring.md#servo-bus)) |
| | Thin stranded wire, 26 to 28 AWG | Header to the 5 V socket and the servos. 12 cm for each of the [four main wires](wiring.md) |

The two servos ship with the same bus ID. Give one of them a different ID before connecting both, with only that servo on the bus.

## To test the servos

[Each servo](validation.md#each-servo-alone) has to pass a test before it goes into the robot. The tools for it can be borrowed:

| Qty | Tool | Notes |
|---|---|---|
| 1 | USB adapter for serial bus servos | For example the [Waveshare Bus Servo Adapter (A)](https://docs.waveshare.com/Bus_Servo_Adapter_A) or the Feetech FE-URT-1. Feed it with your 5 V supply: the voltage goes straight to the servo, and the 9 V and more that some of them are sold for are too much for this one |
| 1 | Oscilloscope | To see the 5 V fail and come back, and to measure the white wire |

## For the dock

| Qty | Part | Notes |
|---|---|---|
| 1 | 2x10 right-angle male pin header, 2.54 mm | Plugs into the right slot of the Mosaico. Keep the solder joints on its tails under 1.8 mm wide |
| 4 | Neodymium block 10 × 5 × 3 mm | One standing in each corner. No glue, the shell keeps them in |
| 4 | M3 x 10 screw, machine thread | From inside the shell. They cut their own thread in the dock, no nuts. Stainless is better: plain steel, 0.8 mm from the magnets, takes part of their pull |
| | Double-sided foam tape, 1 mm | Under the 5 V socket |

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

These files are for a print service in MJF nylon. On a filament printer, print the files in [`case/fdm`](../case/fdm/) instead. Do not mix the dock and shell of the two sets.

## Buying notes

- **Magnets.** Put one block near a corner on the back of the Mosaico. If it stands up there by itself, on its small face, it works in this dock. Blocks sold as 10 × 5 × 3 mm can be smaller: the ones tried here measure about 9.7 × 4.4 × 2.5 mm on photos, and still fit.
- **Right-angle header.** Sold in bags of 10 as "2x10 double row right angle male, 2.54 mm". A 2x20 strip cut in half also works. The CAD uses 6 mm pins and 3.2 mm tails.
- **Small hardware.** M3 x 10 screws, M2 screws, the resistor, the capacitor and wire are cheaper at a local electronics shop than shipped one by one.
- **Printed parts.** See [ordering.md](ordering.md) for the settings and prices of a print service order.

## Sensors, for later

The firmware already reads the first three, but the places of all of them in the head are [not drawn yet](design-decisions.md#2-sensors-inside-the-head). Get them only if you want to try them on the bench.

| Qty | Part | Notes |
|---|---|---|
| 1 | PN532 NFC V3 module | I2C mode |
| 1 | APDS-9960 proximity, light and gesture sensor | |
| 1 | MPR121 capacitive touch module | |
| 1 | SD3078 RTC module | The breakout with a CR1220 holder is the common one |
| 1 | CR1220 coin cell | Backup for the RTC. Some modules ship without it |

## For a base with motors, later

| Qty | Part | Notes |
|---|---|---|
| 1 | JST XH 3-pin connector pair with cable, 2.5 mm pitch | Between base and head: GND, 5 V and servo data ([pins](wiring.md#base-connector)). 22 AWG for GND and 5 V |

## Not needed with the dock

The first parts list for this project had two long-pin 10-pin female headers and Dupont jumper wires, to plug into the side slot from outside. The dock replaces them with the right-angle header and soldered wires. Keep them for bench testing before the dock is printed.
