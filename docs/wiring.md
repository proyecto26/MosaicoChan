# Wiring

Everything connects through the right module slot (H1) of the ESP-Mosaico, using the 2x10 header hidden in the ear of the dock. Four wires from it power the face and move the head.

[![Inside the shell, seen from the right. The black and red wires go from GND and IN to the 5 V socket on top of the neck. The yellow wire goes from 47 through a resistor, and the blue one from 46, to the white wires of the two servos](images/wiring.jpg)](index.html#wires)

| Wire above | Name on the case, and pin | Goes to |
|---|---|---|
| Black | `GND` (20) | − of the 5 V socket, with the black wires of both servos |
| Red | `IN` (17) | + of the 5 V socket, with the red wires of both servos |
| Yellow | `47` (4) | 1 kOhm resistor, then the white wires of both servos |
| Blue | `46` (2) | The white wires of both servos, after [a check](#servo-bus) |

In step 10 of the [3D page](index.html#wires), pick a row to follow its wire. In [step 11](index.html#power) a [5 V supply](#power) plugs into the socket.

> **Check before powering.** With the screen facing you and the USB-C port down, H1 is the slot on the right and its power pins are at the top. This comes from the [Espressif guide](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32s31/esp-mosaico/user_guide.html) for V1.2, and the names are printed on the case. Still find `GND` with a multimeter, by continuity with the USB-C shell, before you solder anything. The + of the 5 V socket goes to `IN`. The pin marked `5V` (18) is an output, leave it free. A wrong 5 V connection can damage the board.

## H1 pins used

The even pins are the row next to the back of the case, and the odd pins the row next to the screen. Pins 1 and 2 are at the bottom.

| Pin | On the case | Signal | Used for |
|---|---|---|---|
| 2 | `46` | GPIO46 | Servo bus RX |
| 4 | `47` | GPIO47 | Servo bus TX, through 1 kOhm |
| 6 | `11` | GPIO11 | PN532 IRQ (optional) |
| 8 | `10` | GPIO10 | APDS-9960 INT (optional) |
| 11 | `38` | GPIO38 | MPR121 IRQ (optional) |
| 14 | `1` | GPIO1 | I2C SCL |
| 16 | `0` | GPIO0 | I2C SDA |
| 17 | `IN` | 5V_IN | 5 V from the socket on the neck, powers the Mosaico |
| 19 | `3V` | VCC_3V3 | 3.3 V for the sensors |
| 20 | `GND` | GND | Common ground |

Leave pins 1, 3, 5, 7 and 9 (`CODEC`) unconnected. They are shared with the audio codec. Pins 13 and 15 (`UART`) are UART0 and stay free for logs.

The 3.3 V and 5 V outputs of the slot are switched: the firmware has to drive GPIO60 low to enable them.

## Servo bus

The SCS0009 uses one data wire, the white one, for both directions. Its black wire is GND and its red wire 5 V.

```
GPIO47 (TX) --[ 1 kOhm ]--+
                          +---- DATA of both servos, pin 3 of the base connector
GPIO46 (RX) --------------+

5 V socket + --+---- V+ of both servos, IN of the Mosaico
               |
           [470 uF]
               |
5 V socket - --+---- GND of both servos, GND of the Mosaico
```

- Servo ID 1 is the pan axis (feet), ID 2 is the tilt axis (face), as in Stack-chan. Servos in an add-on start at ID 3.
- Both servos ship as ID 1. Change the ID of the tilt servo with only that one on the bus, before you join the white wires.
- Power the servos straight from the 5 V socket, not from the Mosaico.
- **Measure the white wire before you join `46`.** GPIO46 takes 3.3 V. The [servo datasheet](https://files.seeedstudio.com/products/Feetech/SCS0009-Specifications.pdf) accepts 2 to 5 V as a high level, so the 3.3 V of GPIO47 is enough, but it does not say how much the servo sends back. The last step of the [test of each servo](../firmware/README.md#first-each-servo-alone) measures it. Up to 3.3 V, join `46` straight. If it is more, or nobody has measured it, put a buffer between the white wire and `46`. The circuit on the last page of the datasheet has an SN74LVC1G125 there, powered at the voltage of the microcontroller. On the Mosaico that is the pin `3V`.
- Put the 470 µF capacitor between the red and the black wire of the plug of your supply. The leg next to the stripe is −. Its size is a first guess, and the pictures of the oscilloscope will tell if it has to be bigger.

## I2C sensors

All on SDA (pin 16) and SCL (pin 14), powered from 3.3 V (pin 19).

| Device | Address | Notes |
|---|---|---|
| PN532 NFC V3 | 0x24 | Set the mode switches to I2C |
| APDS-9960 | 0x39 | |
| MPR121 | 0x5A | 3.3 V only |
| SD3078 RTC | 0x32 | |

If the PN532 causes resets when it transmits, power it from the 5 V rail instead. Its board has its own regulator.

## Power

```
5 V, 2 A supply --> switch --> 2-pin plug --> 5 V socket on the neck --+-- both servos
                                                                       +-- H1 pin 17, IN (Mosaico)
```

The socket lies on top of the neck and opens to the back. The neck turns with the head, so no power wire crosses the pan joint.

- Use a supply of 5 V and 2 A with a 2-pin plug that fits the socket. It is the only way to power the robot today. There is [no battery yet](design-decisions.md#where-a-battery-could-go).
- Put a switch in its cable, where you reach it without coming near the head. It is what always stops the servos, also when the program hangs.
- Unplug the USB-C cable of the Mosaico before the head moves. It catches on the feet when the head turns more than about 28 degrees. With the servos off it can stay in. In the [schematic](https://dl.espressif.com/AE/Mosaico/SCH_SCH_ESP-Mosaico_CoreBoard_V1_2_1_2026-09-24.pdf) the port and `IN` have a diode each, so neither feeds the other, and the port does not power the servos.
- The Mosaico has [a 65 mAh battery of its own](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32s31/esp-mosaico/user_guide.html). Without the 5 V the servos go limp and the face stays on.

Before the servos get power for the first time, go through the [checks](validation.md#before-you-switch-the-5-v-on).

### Switch it on and off

> **Use a firmware that has `SERVO_NECK_STAGE` in its `config.h`.** With it the head stays limp until somebody holds down the orange button for 2 seconds, also after the 5 V have failed. Older ones hold the head after every start without asking. And when the 5 V fail while the Mosaico stays on, their next move goes on from the old angle and the head jumps: 47 degrees in a tenth of a second, with simulated servos.

Nobody has tried either of them on a real neck yet. So keep your hands away from the head whenever the 5 V come or go.

To switch it on:

1. Leave the 5 V off. If the Mosaico is not on yet, start it with its POWER button. With the servos off, the USB-C cable can stay in.
2. Read the [log](../firmware/README.md#logs) on your computer. It has to name the stage and the image that you flashed. At stage 1 and 2 the neck takes orders from your server, so the Mosaico also has to be connected to that one. The [firmware guide](../firmware/README.md#then-both-servos-without-the-head) says what to look at. If something is missing or different, or if you cannot read the log, leave the 5 V off.
3. Unplug the USB-C cable, and take everything out of the way of the head.
4. Switch the 5 V on. Nothing may move. If something does, switch them off.
5. Wait for "Hold the head still and press the orange button for 2 seconds". The button is on the top edge of the Mosaico. Hold the head straight with one hand, keep the button down for 2 seconds, and take your hands away. The neck holds the head there, and does not move it until 5 seconds after you have let go of the button ([more](../firmware/README.md#who-makes-the-neck-hold-the-head)). If it stays limp, let go of the button and press it again. If the screen shows the positions of the servos instead, the firmware is at stage 0 and the head stays limp.

Switch the 5 V off as well when the link to your server drops, and at the first smell, hot part or move that you did not expect.

To switch it off, switch the 5 V off. The head goes limp and can tip forward. Then look at the screen. If it is on, press POWER to turn the Mosaico off. Do not press it at a dark screen, because the same button turns the Mosaico on.

Before you open the robot or touch a wire, pull the 5 V plug and the USB-C cable, and turn the Mosaico off as well, because its own battery keeps it on. It is off when you have pressed POWER and seen the screen go dark. A screen that was already dark does not prove it: press POWER, wait for the picture, and press it again.

If the 5 V fail while the robot is on, the neck lets go and the screen asks you to switch off their 5 V. Do that, and look for the fault in the supply, the plug and the wires. Then go through all the steps from the first one again, before the 5 V come back. Do the same each time the screen says that the head servos do not answer, do not let go or were not found.

## Where the wires go

The [3D page](index.html#screws) shows them from step 7 on. They are drawn from typical sizes and have not been tried in a printed robot.

- **Servo leads.** In the CAD they come out through two windows in the front bracket, on the side of the dock. Bring them up over the bracket before you screw the dock on.
- **Header.** Solder the wires to the 3.2 mm tails before the header goes into the Mosaico. The joints can be up to 1.8 mm wide, and there are 2.75 mm behind the tails for the wires. They leave through the window in the dock.
- **5 V socket.** Stick it on top of the neck with 1 mm foam tape, open to the back. In the CAD the plug keeps 2.4 mm to the shell up to 40 degrees of tilt.
- **Cable of the supply.** Lead it out beside the back bracket, where there is more room: on the right, seen from behind. Do not lead it over the bracket. When the head looks up 40 degrees, only 1.2 mm are left there to the shell.
- **Joints.** The shell is open at the back. Pull the ends out there, join them outside, insulate each joint and tuck it in. The resistor goes in the wire of `47`.
- **Length.** Cut the four wires 12 cm long. In the CAD the longest way from the header to the open back is 7 cm, so about 5 cm stick out while you join them. You also need the spare length to take the face off: you slide it 8 mm to the left and lift it, with the wires still soldered.

## Base connector

The feet need no wires. A later base, with motors or a supply of its own, joins the head with one 3-pin JST XH pair. The pins are in the same order as on the plug of the SCS0009.

| Pin | Signal | Used for |
|---|---|---|
| 1 | GND | Common ground |
| 2 | 5 V | For the servos and the Mosaico |
| 3 | DATA | Servo bus, for servos in an add-on base |

- Wire all three pins in the head. A base without servos leaves pin 3 unconnected.
- Pin 3 joins the bus after the 1 kOhm resistor, at the same point as the two head servos.
- Use 22 AWG wire for GND and 5 V. XH contacts are rated for [3 A with that wire](https://www.digikey.co.uk/en/product-highlight/j/jst/xh-series-connectors), and for less with thinner wire.
- Use one 5 V supply at a time. If the base brings its own, leave the socket on the neck empty.
- If an add-on has its own motor supply, join its GND to pin 1 and keep its positive wire away from pin 2.
- The cable crosses the pan joint. Limit the pan to 90 degrees each side so it does not wind up. Its path through the feet and the bracket is not modelled yet.
