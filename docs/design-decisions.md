# Design decisions

These are the choices behind the first MosaicoChan design, with the measurements they rest on.

## Starting point

| Item | Size (mm) | Source |
|---|---|---|
| ESP-Mosaico core unit | 44.9 x 44.9 x 11.1 | Official enclosure STL |
| M5Stack shells (`shell_SCS0009`) | 54 x 42.5 x 54 | Stack-chan repo |
| `feet_SCS0009` | 48 x 37 x 8.2 | Stack-chan repo |
| `bracket_SCS0009_f` | 41.2 x 19.6 x 39.8 | Stack-chan repo |
| `bracket_SCS0009_b` | 25.5 x 10.6 x 39.8 | Stack-chan repo |

The Stack-chan shell, feet and bracket only depend on the servo, not on the M5Stack. The M5Stack is held by four M3 screws at +/-21.86 mm from the centre of the shell front. So the smallest change that makes the robot work with a Mosaico is a plate that uses those four holes and holds the Mosaico: the dock.

## 1. Servo bus: dedicated UART on the right slot

**Decision:** drive the SCS0009 bus from a second UART mapped to GPIO47 (TX) and GPIO46 (RX), both on the right module slot (H1).

Options considered:

- **Rear pogo pads.** The Mosaico has a row of pads on its back (GND, BOOT, RST, RX, TX, 5V, GND). They carry UART0, the same port used for boot messages and logs, so the servos would receive noise at every boot. Pogo pins are also hard to source and need precise placement.
- **UART0 on the side slot (pins 13 and 15).** Same UART0, same noise problem.
- **Any free GPIO on the side slot.** ESP32 chips can route a UART to almost any GPIO, and this design assumes the ESP32-S31 does too. GPIO46 and GPIO47 are free on H1 and are not shared with the audio codec.

The third option wins: no boot noise, logs stay available, and the same connector already carries power and I2C.

With the screen facing you and the USB-C port down, H1 is the slot on the right and its power pins are at the top ([Espressif guide](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32s31/esp-mosaico/user_guide.html)). That is why the ear of the dock is on that side.

## 2. Sensors: inside the head

**Decision:** PN532, APDS-9960, MPR121 and the RTC live inside the shell and share the I2C bus of the right slot (SDA GPIO0, SCL GPIO1).

Planned positions:

| Sensor | Position | Why |
|---|---|---|
| PN532 NFC | Hung on the back bracket, not fixed to the shell | The board is about 43 x 40 mm and cards tap on the robot's back. Fixed across the opening of the shell it hits the bracket even with the head level. In the CAD, 3 mm behind the bracket, the head stops at 34 degrees of tilt with the bare board and at 26 with a holder of 1.5 mm walls. From 12 mm behind it the tilt is free. The groove that Stack-chan made in this bracket for its battery cases can carry it |
| MPR121 touch | To be decided, electrodes made of copper tape under the top wall | Petting the head, like the product StackChan |
| APDS-9960 | Under the top wall, looking up | Detects a hand above the head. Needs a small window in the shell |
| SD3078 RTC | To be decided | It works in any place |

The I2C addresses do not collide: PN532 0x24, APDS-9960 0x39, MPR121 0x5A, SD3078 0x32. The Mosaico reserves 0x50 and 0x51 for module EEPROMs.

The bay in the back of the dock (30.5 × 44 × 8.4 mm) and the space under the roof are free for the small boards. Their places, and the shell window for the APDS-9960, are not modelled yet.

The place of the PN532 is a proposal too. Nobody has [read a tag](validation.md#reading-a-tag-through-the-back) through the back of the robot. A reader that stands beside the robot does not need it.

## 3. Power: a 5 V supply at the neck

**Decision:** the robot runs from a supply of 5 V and 2 A. It plugs into a small socket on top of the neck, and powers the servos directly and the Mosaico through `IN`.

- **No power wire crosses the pan joint,** because the neck turns with the head.
- **The servos do not hang from the Mosaico.** Two blocked ones ask for about 1.6 A, and nobody knows if the 5 V output of its slot gives that much.
- **One switch always stops the head.** It is in the cable of the supply, so it does not depend on any program.

### Where a battery could go

There is none yet, and its place is not decided. These were compared in CAD. The weights and the balance are estimates, with printed parts of solid nylon:

| | Robot, deep × high | Weight | Inside the feet, up to 90 degrees of pan | Inside the feet, worst pan | Inertia around the pan axis |
|---|---:|---:|---:|---:|---:|
| No battery | 64.6 × 68.1 mm | 122 g | 9.9 mm | 1.9 mm | 82 kg mm² |
| Backpack on the neck, 1000 mAh | 86.2 × 68.1 mm | 161 g | 12.5 mm | 11.9 mm | 129 kg mm² |
| Inside the head, 600 mAh | 64.6 × 68.1 mm | 146 g | 10.1 mm | 2.0 mm | 93 kg mm² |
| In the base, 600 mAh | 64.6 × 72.7 mm | 138 g | 12.1 mm | 12.1 mm | 82 kg mm² |

"Inside the feet" is the distance from the centre of mass to the nearest edge of the feet: the bigger, the harder it is to tip over.

- **A backpack on the neck** is how the [battery cases of Stack-chan](https://github.com/stack-chan/stack-chan/tree/develop/case/backpack) do it. It has room for the biggest cell and balances the face. It was drawn for v0.5 and dropped, because 22 mm behind the shell are too much for a robot this small.
- **Inside the head** the robot keeps its size. The cell would stand in the bay of the dock, right behind the Mosaico, so somebody has to measure first how warm the two get. It also tilts with the face, and the tilt servo holds a little more.
- **In the base** it is steady, but the base gets 4.6 mm higher and two power wires bend each time the neck turns.
- **In the neck,** behind the servos, is where the [StackChan of M5Stack](https://docs.m5stack.com/en/StackChan) has it. Here both servos alone already take that depth.

Wherever it goes, it needs a charger with a 5 V booster that can move this head. With the numbers of the servo datasheet, and 0.3 A as a guess for the Mosaico, that is 0.9 A at 5 V with both servos at their rated load and 1.9 A with both blocked. A cell at 3.7 V would have to give about 1.5 and 3.8 A for it. The best board found so far, the [Adafruit 6106](https://www.adafruit.com/product/6106), is sold for 1 A. So an exact cell and an exact board have to pass a bench test before anything is printed for them.

## 4. Mosaico mount: magnets and a slide-on header

The Mosaico is held by the four magnets in the corners of its back cover, like its own accessories.

**What a real module does.** Four loose 10 × 5 × 3 mm blocks on its back went to the corners and stood up on their small face, 3 mm across and 5 mm up and down. Laid flat or diagonally, they were pushed off towards the corners. A photo with a fitted camera puts them 19.7 mm to the side and 19.5 mm up or down from the centre, ±0.3 mm. The dock copies that pose.

![Where the loose blocks stood, the same pose in the dock, and a cut through a corner](../case/docs/dock_magnets.png)

Estimates from [`case/src/magnet_pull.py`](../case/src/magnet_pull.py), towards the dock and per corner. Nobody has measured which way the poles of the Mosaico point. Two answers explain how the blocks stood, so there are two columns:

| Layout | Poles sideways | Poles outwards |
|---|---:|---:|
| Loose block standing on the module | 2.9 N | 5.3 N |
| v0.5, standing, 0.8 mm of plastic (nylon dock) | 1.2 N | 2.4 N |
| v0.5, standing, 0.6 mm of plastic (filament dock) | 1.4 N | 2.7 N |
| Draft v0.4, lying across the corner | 1.1 N | 0.1 N |
| Official battery base, 4 × 4 × 10 mm N52 | 2.3 N | 4.6 N |

The module weighs 0.31 N. The model assumes N35 blocks and 0.4 mm of cover over 4 × 4 × 4 mm N52 magnets. Use it to compare layouts, not as the force you will feel.

The v0.2 dock had two blocks at mid height. Two drafts after it, v0.3 and v0.4, had four, lying diagonally. The test on the module ruled them all out. In the model v0.4 pulls 1.1 N at best, with 1.2 N to the side.

- **Between two screws.** The M3 screw of the shell is at (21.86, 21.86) and the screw head of the Mosaico at (18.72, 15.04). The pocket goes between them, at (18.0, 20.3). There are 0.81 mm of plastic to the M3 hole in the filament dock and 0.96 mm in the nylon one.
- **No nuts and no glue.** The M3 screws cut 5.0 mm of thread in the plate. The lugs of the shell are right behind the pockets, so the blocks cannot come out.
- **Grooves for the screw heads.** Four screws stick out about 1 mm from the back of the Mosaico. Without the grooves it would rest on them, 1 mm away from the plate. They also guide the slide, so the plate needs no lips around the module.
- **Open on three sides.** A USB-C plug fits with the face on, and a second Mosaico fits on the left or on top. Checked in CAD, not with a second module.
- **The header goes in by hand.** With the wires already soldered, you push it into the right slot of the Mosaico while you can see it. Then the module lies flat on the plate, 8 mm to the left, and slides right until it stops. The tails, with solder joints up to 1.8 mm wide, travel through the window of the plate and end up inside the ear.
- **The magnets help at the end.** With 3 mm to go they already pull the module into place, with 3 to 5 N in the model. At 8 mm they push it away a little, up to 1 N, so press it lightly when it goes on. That is also why it lifts off easily there.
- **0.8 mm of plastic in front of the magnets** in the nylon dock, because print services flag thinner walls. The filament dock has 0.6 mm, which is three layers.

The two magnetometers of the Mosaico (BMM150) will see four more magnets behind it, as they do with the official base. Whether the firmware then reports an accessory has not been tested.

To remove the Mosaico: slide it 8 mm to the left, then lift.

## 5. Add-ons: swap the base

**Decision:** the head stays the same and the base is the part to change. The feet and any later base, for example one with wheels, attach in the same way.

| Where | What is there | Notes |
|---|---|---|
| Under the pan servo | Pocket for a servo horn and one M2 screw from below | Copy both from `feet_SCS0009`. The other four printed parts do not change |
| Base connector | GND, 5 V and the servo bus | [Pins](wiring.md#base-connector). Add-on servos start at ID 3 |
| Sides of the shell | Three 4.8 mm holes on each side, 8 mm apart | The size and spacing of LEGO Technic. They tilt with the head |

A base can be wider than the feet and as deep as it needs. This is the room under the head at any pan and from -5 to +45 degrees of tilt, measured on the parts in `case/fdm` with nothing plugged into the USB-C port:

| Distance from the pan axis | Lowest point of the head above the underside of the feet |
|---|---|
| Up to 36 mm | 11.8 mm |
| 36 to 42 mm | 13.9 mm |
| 42 to 48 mm | 15.2 mm |
| 48 to 53 mm | 22.8 mm |
| More than 53 mm | The head does not reach |

The feet are 8.2 mm tall. The heights use the estimated bracket height of 16.5 mm in [validation.md](validation.md#check-with-the-servos), so measure again after the first print.

### What a base with wheels would need

Nothing here is designed or tested yet.

- **Battery first.** A robot that drives cannot stay on a cable. The cells compared [above](#where-a-battery-could-go) are small for motors.
- **More current.** The [servo datasheet](https://files.seeedstudio.com/products/Feetech/SCS0009-Specifications.pdf) gives 0.8 A for a stalled SCS0009 at 4.8 V. Two of them can already ask for 1.6 A, so wheels need a bigger supply or their own.
- **Motors.** The same datasheet lists a motor mode besides the angle mode, so an SCS0009 could drive a wheel on the same bus. Its speed drops with load.
- **Width.** The robot weighs an estimated 113 to 125 g, with its centre about 36 mm high and 12 to 13 mm towards the face. Put the wheels or casters about 40 mm or more from the pan axis on every side, and the battery low.
- **Support.** The whole robot stands on one horn and one screw, with no bearing. A base that moves should also hold the bracket, whose underside is 12.9 mm above the desk today.
- **Access.** The M2 screw goes in from below, so a deep base needs an opening or a removable plate.

## Open questions

- What voltage do the servos send back on their data wire? If it is more than 3.3 V, GPIO46 needs a level shifter or a divider ([wiring](wiring.md#servo-bus)).
- How hard do the four corners hold in a printed dock? If it is too little, the first thing to try is less plastic in front of the magnets (`SKIN`).
- Where does a battery go, and which cell and charger can move this head ([so far](#where-a-battery-could-go))? Limiting the torque of the servos could lower the peaks. Nobody has tried that on an SCS0009.
- How big is the gap between the feet and the brackets on a real neck? The models use 4.67 mm ([how to measure it](validation.md#the-first-print)).
- Where do the MPR121, the APDS-9960 and the RTC go?
