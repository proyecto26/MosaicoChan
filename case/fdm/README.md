# Parts for FDM (filament) printers

Use these files on a home printer. The files one level up were made for MJF nylon, which prints without supports. On a filament printer some of their corners, rims and bosses start in mid air and can come out rough.

![Undersides of the original and FDM parts, with the areas printed in mid air in orange](../docs/fdm_before_after.png)

The STL files are already turned to their print position. Do not rotate them. The STEP files are in the assembly frame.

| File | Face on the bed | What changed |
|---|---|---|
| `mosaico_dock_fdm` | Back | Flat back with no corner cut-outs, looser fits for the Mosaico, nuts and magnets, shorter bridge in the ear, 15 mm gap in the bottom lip for the USB-C plug, bevelled wire slot so the header goes in |
| `shell_mosaicochan_fdm` | Front rim | Flat front rim with no 1 mm tabs, lugs flush with the rim, 45 degree slopes under the inner bosses, 3.4 mm holes for the M3 screws and 2.4 mm for the M2 screw, longer pivot peg, bold lettering |
| `feet_SCS0009_fdm` | Bottom | The rounded bottom edge is a 45 degree chamfer |
| `bracket_SCS0009_f_fdm` | Outer face | Flat outer face, rib under the round pivot tube, more room for the servo ears and the round servo boss |
| `bracket_SCS0009_b_fdm` | Outer face | Flat outer face, dovetail groove kept open, more room for the servo ears |

**Print the dock and the shell from this folder together.** The FDM shell has no alignment tabs, so neither part fits the MJF version of the other. The four M3 screws align them.

## Settings to start with

- 0.4 mm nozzle, 0.2 mm layers (0.12 mm on the top of the feet if the rounded edge shows steps).
- 3 walls and 20 % infill, 4 walls for the brackets.
- Try with supports off. The longest bridge is the roof of the dock ear, about 24 mm. If it sags, add supports only there.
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

1. Lay both servos in the front bracket and close the back bracket over them.
2. Put a servo horn in its pocket inside the right wall of the shell.
3. Open the side walls by hand, a little at a time, and slide the servos in until the pivot tube sits on its peg and the servo shaft enters the horn. This is where PLA is most likely to crack.
4. Drive the M2 screw of the tilt servo from outside the right wall.
5. Fix the feet to the pan servo with the second horn and its M2 screw.
6. Prepare the dock (nuts, magnets and header) as in steps 1 to 6 of [the case guide](../README.md#assembly). Trim the header tails to 2.5 mm past the plastic body. With tails of 3.2 mm the header goes in only by itself, turned about 18 degrees, and not when it is already plugged into the Mosaico.
7. Screw the dock on with the four M3 screws from inside the shell. A driver up to 5.5 mm thick reaches them with the servos in place.
8. Slide the Mosaico 6 mm onto the header.

**USB cable.** There are about 18.6 mm between the USB-C port and the desk, so a straight plug longer than that does not fit. A 12 mm angled plug fits, but touches the feet when the head is level and turns more than about 6 degrees. Use the cable to charge or flash, and power a moving robot through the header ([wiring](../../docs/wiring.md)).

## Checks

Not printed yet, and not run through a slicer. Checked on the models, most of it with [`check_fdm.py`](../src/check_fdm.py), which prints each result and fails if one is out of its limit:

- Every STL is one closed solid.
- In cross-sections every 0.2 mm, no layer starts in mid air.
- Servos modelled from the Feetech drawing, the nuts, magnets, screws, Mosaico and a USB-C plug fit without touching the parts.
- Tilt is clear from -5 to +45 degrees and pan is clear all the way round, every 5 degrees. At +45 only 0.3 mm is left between the shell and the back bracket, so limit the firmware to +40, where more than 1 mm is left. This uses the bracket height of 16.5 mm in [docs/validation.md](../../docs/validation.md), which is an estimate until a servo and its horn are measured.
- The pivot peg goes 1.4 mm into its tube at full diameter (0.7 mm in the original shell), with 0.28 mm of play around it.
- By their geometry no part needs supports on the face listed above. A slicer and a first print still have to confirm it.
- The thinnest spot is about 0.35 mm, at the engraved lettering on the shell, so small details there can come out soft.
- Not checked: a real servo, anything that hangs on the dovetail, and the real horn and header. Feetech does not publish the size of the horn, and the header on the model has typical sizes.

### First print

Please write these down for the first set, so the sizes can be corrected:

- Width of both servo pockets and length of both ear slots, with a caliper, against the drawn sizes above.
- Whether the servos went in by hand, and whether anything had to be filed.
- Any crack or white line in the shell after the servos went in.
- Size of the servo horn and length of the header tails.
- Whether the head turns and tilts without rubbing once it is closed.
- Printer, filament and settings.

The set is good if the servos go in without filing, the shell has no cracks, and the head moves from -5 to +40 degrees of tilt and 90 degrees to each side without rubbing.

### Strength

Estimates for PLA with the walls, infill and print faces above. The goal was a safety factor of 2 or more.

| Load | Part | Safety factor |
|---|---|---|
| 30 N while plugging the Mosaico into the header (assumed force) | Dock | 4.0 |
| Servo stalled at its rated 2.3 kg·cm with the head held still | Shell | 8.1 |
| 10 N on the pivot tube, half of a 20 N push on the head (assumed force) | Front bracket | about 8 |

The table was calculated before the last changes to the dock, shell and front bracket. A simpler comparison of the old and new shapes under the same loads gives the same stress in the shell and bracket and 1 % more in the dock.

These figures cover one short push at room temperature. Drops, heat, repeated loads, pressing the servos in and the feet are not covered.

## Rebuild

```
pip install cadquery matplotlib trimesh manifold3d
python3 case/src/fdm_parts.py
python3 case/src/check_fdm.py
```

The feet, brackets and shell are modified Stack-chan files and stay under Apache-2.0, see [`third_party`](../third_party/README.md).
