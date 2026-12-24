# Design decisions (v0.2)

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

## 2. Sensors: inside the head

**Decision:** PN532, APDS-9960, MPR121 and the RTC live inside the shell and share the I2C bus of the right slot (SDA GPIO0, SCL GPIO1).

Planned positions:

| Sensor | Position | Why |
|---|---|---|
| PN532 NFC | Hung on the back bracket, not fixed to the shell | The board is about 43 x 40 mm and cards tap on the robot's back. Fixed across the opening of the shell it hits the bracket even with the head level. 3 mm behind the bracket the head can still tilt up to about 39 degrees |
| MPR121 touch | Behind the dock, electrodes made of copper tape under the top wall | Petting the head, like the product StackChan |
| APDS-9960 | Under the top wall, looking up | Detects a hand above the head. Needs a small window in the shell |
| SD3078 RTC | Anywhere behind the dock | No placement constraint |

The I2C addresses do not collide: PN532 0x24, APDS-9960 0x39, MPR121 0x5A, SD3078 0x32. The Mosaico reserves 0x50 and 0x51 for module EEPROMs.

The back cover and the shell window are not modelled yet. In v0.1 the sensors are held with double-sided tape.

## 3. Battery: base under the feet

**Decision:** the 18650 cell, the USB-C charge and boost module, the slide switch and the 1000 uF capacitor go in a base under the feet. Three wires (GND, 5 V and servo data) run up to the head through [one connector](wiring.md#base-connector). The battery base does not use the data wire. It is there for later bases with servos.

An 18650 cell is 65 mm long, about 77 mm with a holder. The head is 54 mm wide, so the cell cannot fit inside it in any orientation. A base also lowers the centre of gravity, which helps when the head moves.

The base is planned for v0.2. It needs the real dimensions of the holder and the boost module.

## 4. Mosaico mount: magnets and a slide-on header

**Decision:** two magnets hold the Mosaico against the dock, and it slides sideways onto a fixed 2x10 pin header.

- Magnet positions follow the official battery base, which has its magnets centred on the left and right edges, 18.92 mm from the centre. The official base leaves about 0.85 mm of plastic over them; the dock uses 1.3 mm so that no wall is thinner than 1.2 mm, which print services ask for.
- Since v0.2 the pockets take 10 x 5 x 3 mm magnets. The official base uses 4 x 4 x 10 mm, a size that is hard to find in small quantities, while 10 x 5 x 3 is sold everywhere. The pockets moved 0.62 mm towards the centre (18.3 mm) so the wider magnet keeps a 1.3 mm wall to the wire slot. A 10 x 5 magnet still covers the 4 x 10 footprint of the official position almost completely.
- The side slots have 2 x 10 holes at 2.54 mm pitch, centred on the edge, 2.23 mm and 4.77 mm from the back face. The ear of the dock holds a right-angle header at that height.
- Two lips 1.8 mm tall guide the slide. They are lower than the USB-C port (2.2 mm from the back) so the port and the buttons stay free. The plastic around a USB-C plug still hits the bottom lip: the dock in `case/fdm` has a 15 mm gap there, the original dock does not.
- The left side is open. That is where the Mosaico slides in, and where the camera module plugs.

To remove the Mosaico: slide it 6 mm to the left, then lift.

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
| Up to 36 mm | 12.2 mm |
| 36 to 42 mm | 15.7 mm |
| 42 to 48 mm | 20.4 mm |
| More than 49 mm | The head does not reach |

The feet are 8.2 mm tall. The heights use the estimated bracket height of 16.5 mm in [validation.md](validation.md#check-with-the-servos), so measure again after the first print.

### What a base with wheels would need

Nothing here is designed or tested yet.

- **Battery first.** A robot that drives cannot stay on the USB cable.
- **More current.** The [servo datasheet](https://files.seeedstudio.com/products/Feetech/SCS0009-Specifications.pdf) gives 0.8 A for a stalled SCS0009 at 4.8 V. Two of them already take most of the 2 A of the boost module, so wheels need a bigger supply or their own.
- **Motors.** The same datasheet lists a motor mode besides the angle mode, so an SCS0009 could drive a wheel on the same bus. Its speed drops with load.
- **Width.** The robot weighs an estimated 130 to 150 g, with its centre about 35 mm high and 9 to 11 mm towards the face. Put the wheels or casters about 40 mm or more from the pan axis on every side, and the battery low.
- **Support.** The whole robot stands on one horn and one screw, with no bearing. A base that moves should also hold the bracket, whose underside is 12.9 mm above the desk today.
- **Access.** The M2 screw goes in from below, so a deep base needs an opening or a removable plate.

## Open questions

- Is H1 on the viewer's right? The Espressif guide names the slots left and right but the files here cannot confirm the viewpoint. Set `SIDE = -1` in `case/src/mosaico_dock.py` to mirror the dock.
- Is the magnet pull enough with only two magnets when the head tilts fast? If not, stack two magnets per pocket and increase the plate thickness.
