# Parts for FDM (filament) printers

Use these files on a home printer. The files one level up were made for MJF nylon, which prints without supports. On a filament printer some of their corners, rims and bosses start in mid air and can come out rough.

![Undersides of the original and FDM parts, with the areas printed in mid air in orange](../docs/fdm_before_after.png)

The STL files are already turned to their print position. Do not rotate them. The STEP files are in the assembly frame.

| File | Face on the bed | What changed |
|---|---|---|
| `mosaico_dock_fdm` | Back | Flat back without shell tab reliefs, looser pockets for the magnets and more play for the Mosaico, 0.6 mm of plastic in front of the magnets, 2.8 mm holes for the M3 screws to thread into, shorter bridges in the ear and in the bay in the back |
| `shell_mosaicochan_fdm` | Front rim | Flat front rim with no 1 mm tabs, lugs flush with the rim, 45 degree slopes under the inner bosses, 3.4 mm holes for the M3 screws and 2.4 mm for the M2 screw, longer pivot peg, bold lettering |
| `feet_SCS0009_fdm` | Bottom | The rounded bottom edge is a 45 degree chamfer |
| `bracket_SCS0009_f_fdm` | Outer face | Flat outer face, rib under the round pivot tube, more room for the servo ears and the round servo boss |
| `bracket_SCS0009_b_fdm` | Outer face | Flat outer face, dovetail groove kept open, more room for the servo ears |

**Print the dock and the shell from this folder together.** The FDM shell has no alignment tabs, so neither part fits the MJF version of the other. The four M3 screws align them.

## Settings to start with

- 0.4 mm nozzle, 0.2 mm layers (0.12 mm on the top of the feet if the rounded edge shows steps).
- 3 walls and 20 % infill, 4 walls for the brackets.
- Try with supports off. The longest bridges are in the dock: the floor of the bay, about 26.5 mm, and the roof of the ear, about 24 mm. If one sags, add supports only there. The floor of the bay can sag a little, nothing rests on it.
- Elephant foot compensation on (about 0.15 mm), and a brim for the shell if it lifts.

## PLA

PLA is brittle and gets soft above about 60 °C ([Prusa's PLA guide](https://help.prusa3d.com/article/pla_2062)).

- Use the temperatures on the spool. Prusa suggests 210 °C for the nozzle and 60 °C for the bed.
- Print the two brackets first and try the servos in them. The slots for the servo ears are 11.38 x 1.98 mm, for ears of 11 x 1.6 mm. The pockets are 12.46 mm wide for the pan servo and 12.36 mm for the tilt servo, for a 12.1 mm body. On the model the servos still go in when every hole prints 0.05 mm too small per side, and start to rub at 0.1 mm.
- Press the servos in slowly, and file the pocket if they do not go in. PLA breaks along its layers when forced.
- Turn the M2 and M3 screws in slowly and stop when they are snug.
- Do not leave the robot in the sun or in a car. How warm the head gets with the servos running has not been measured.
- If a bracket cracks, print it again in PETG.

## Assembly order

Put the servos in the shell before the dock. The side walls of the shell have to open about 4.5 to 5 mm in total to let the servos in, and with the dock screwed on they cannot. The original Stack-chan shell opens the same amount.

1. [Test each servo alone](../../docs/validation.md#each-servo-alone). Then lay both in the front bracket and close the back bracket over them.
2. Put a servo horn in its pocket inside the right wall of the shell.
3. Open the side walls by hand, a little at a time, and slide the servos in until the pivot tube sits on its peg and the servo shaft enters the horn. This is where PLA is most likely to crack.
4. Drive the M2 screw of the tilt servo from outside the right wall.
5. Fix the feet to the pan servo with the second horn and its M2 screw.
6. Stand the magnets in the dock, as in step 1 of [the case guide](../README.md#assembly). Leave the Mosaico lying on the dock, switched off. It holds the magnets.
7. Bring both servo leads up over the bracket. Then screw the dock on with the four M3 screws from inside the shell. They cut their own thread in the dock, so turn them slowly and stop when the head touches. A driver up to 5.5 mm thick reaches them with the servos in place.
8. Slide the Mosaico 8 mm to the left and lift it off. Push the header, with its [four wires](../../docs/wiring.md) soldered, into the right slot. The 3.2 mm tails fit as they come, with solder joints up to 1.8 mm wide.
9. Pass the wires through the window, lay the Mosaico flat 8 mm to the left with its screw heads in the grooves, press it lightly and slide it right until it stops at the ear.
10. Stick the 5 V socket on top of the neck. Pull the ends of the wires out through the open back of the shell, join them with the socket and the servo leads, and tuck them in. [Measure the white wires](../../docs/wiring.md#servo-bus) before you join `46`.
11. Do the [checks before power](../../docs/validation.md#before-you-switch-the-5-v-on). Then push in the plug of the supply and [switch it on](../../docs/wiring.md#switch-it-on-and-off).

**USB cable.** There are about 18.6 mm between the USB-C port and the desk, so a straight plug longer than that does not fit. A 12 mm angled plug fits, but touches the feet when the head is level and turns more than about 28 degrees. From 10 degrees of tilt upwards it turns freely. Use the cable to charge or flash with the servos off, and take it out before the head moves. The 5 V of a moving robot come in at the neck ([wiring](../../docs/wiring.md)).

### Screws in the dock

Print the dock with at least 3 walls, so the M3 holes have solid plastic around them: the screws form their thread there, 0.81 mm from the magnet pockets. PETG takes this better than PLA. If a hole strips, a drop of cyanoacrylate in it and a second pass of the screw the next day brings the thread back.

## Checks

The earlier set was printed once. The v0.5 dock and the shell that goes with it have only been checked in CAD, most of it with [`check_fdm.py`](../src/check_fdm.py), which prints each result and fails if one is out of its limit:

- Every STL is one closed solid.
- In cross-sections every 0.2 mm, no layer starts in mid air.
- Servos modelled from the Feetech drawing, the magnets, screws, Mosaico and a USB-C plug fit without touching the parts. Each screw has 5.0 mm of thread in the dock.
- The Mosaico goes on with its header plugged in and reaches its place without touching the dock, with solder joints up to 1.8 mm wide. There are 2.75 mm behind the 3.2 mm tails for the wires.
- A second Mosaico on the left or on top touches neither the dock nor the shell.
- Tilt is clear from -5 to +45 degrees and pan is clear all the way round, every 5 degrees. At +45 only 0.3 mm is left between the shell and the back bracket, so the firmware stops at +40, where more than 1 mm is left. This uses a gap of 4.67 mm between the feet and the brackets, an estimate until [somebody measures it](../README.md#if-your-neck-is-lower).
- The pivot peg goes 1.4 mm into its tube at full diameter (0.7 mm in the original shell), with 0.28 mm of play around it.
- By their geometry no part needs supports on the face listed above. A slicer and a first print still have to confirm it.
- The thinnest spot is about 0.35 mm, at the engraved lettering on the shell, so small details there can come out soft.
- Not checked: a real servo, and the real horn and header. Feetech does not publish the size of the horn, and the header on the model has typical sizes.

### First print

Go through [the first print](../../docs/validation.md#the-first-print) by hand, without power. Please write these down for the first set, so the sizes can be corrected:

- Width of both servo pockets and length of both ear slots, with a caliper, against the drawn sizes above.
- Whether the servos went in by hand, and whether anything had to be filed.
- Any crack or white line in the shell after the servos went in.
- Whether each block drops into its pocket and stays, and how hard the module is to lift with all four in.
- Whether the Mosaico lies flat with its screw heads in the grooves, and slides without catching.
- Whether the M3 screws bite in the 2.8 mm holes without splitting the plate.
- Width of the solder joints on the header, and whether it still goes all the way into the ear.
- Size of the servo horn, and how deep the shaft goes into it in the feet and in the shell.
- The gap between the top of the feet and the underside of the brackets, with the horn and its screw in.
- Whether the head turns and tilts without rubbing once it is closed.
- Printer, filament and settings.

The set is good if the servos go in without filing, the shell has no cracks, and the head moves from -5 to +40 degrees of tilt and 90 degrees to each side without rubbing.

### Strength estimates for the earlier print

Estimates for PLA with the walls, infill and print faces above. The goal was a safety factor of 2 or more.

| Load | Part | Safety factor |
|---|---|---|
| 30 N while plugging the Mosaico into the header (assumed force) | Dock | 4.0 |
| Servo stalled at its rated 2.3 kg·cm with the head held still | Shell | 8.1 |
| 10 N on the pivot tube, half of a 20 N push on the head (assumed force) | Front bracket | 8.1 |

These estimates are from 2026-12-24. The dock result is for the v0.2 dock and does not apply to v0.5.

These figures cover one short push at room temperature. Drops, heat, repeated loads, pressing the servos in and the feet are not covered.

## Rebuild

The [case guide](../README.md#changing-the-design) has the whole list of commands. These files come out of `case/src/fdm_parts.py`, and `case/src/check_fdm.py` checks them.

The feet, brackets and shell are modified Stack-chan files and stay under Apache-2.0, see [`third_party`](../third_party/README.md).
