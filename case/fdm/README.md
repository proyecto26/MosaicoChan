# Parts for FDM (filament) printers

Use these files on a home printer. The files one level up were made for MJF nylon, which prints without supports. On a filament printer some of their corners, rims and bosses start in mid air and can come out rough.

![Undersides of the original and FDM parts, with the areas printed in mid air in orange](../docs/fdm_before_after.png)

The STL files are already turned to their print position. Do not rotate them. The STEP files are in the assembly frame.

| File | Face on the bed | What changed |
|---|---|---|
| `mosaico_dock_fdm` | Back | Flat back with no corner cut-outs, looser fits for the Mosaico, nuts and magnets, shorter bridge in the ear |
| `shell_mosaicochan_fdm` | Front rim | Flat front rim with no 1 mm tabs, lugs flush with the rim, 45 degree slopes under the inner bosses, 3.4 mm screw holes, bold lettering |
| `feet_SCS0009_fdm` | Bottom | The rounded bottom edge is a 45 degree chamfer |
| `bracket_SCS0009_f_fdm` | Outer face | Flat outer face, rib under the round pivot tube |
| `bracket_SCS0009_b_fdm` | Outer face | Flat outer face, dovetail groove kept open |

**Print the dock and the shell from this folder together.** The FDM shell has no alignment tabs, so neither part fits the MJF version of the other. The four M3 screws align them.

## Settings to start with

- 0.4 mm nozzle, 0.2 mm layers (0.12 mm on the top of the feet if the rounded edge shows steps).
- 3 walls and 20 % infill, 4 walls for the brackets.
- Supports off. The longest bridge is the roof of the dock ear, about 24 mm. If it sags, add supports only there.
- Elephant foot compensation on (about 0.15 mm), and a brim for the shell if it lifts.

## PLA

PLA prints these shapes well, but it is brittle and gets soft above about 60 °C ([Prusa's PLA guide](https://help.prusa3d.com/article/pla_2062)).

- Use the temperatures on the spool. Prusa suggests 210 °C for the nozzle and 60 °C for the bed.
- Print the two brackets first. Press the servos in slowly, and file the pocket if they do not go in. PLA breaks along its layers when forced.
- Turn the M2 and M3 screws in slowly and stop when they are snug.
- Do not leave the robot in the sun or in a car. How warm the head gets with the servos running has not been measured.
- If a bracket cracks, print it again in PETG.

## Checks

Not printed yet, and not run through a slicer. Checked on the models:

- Every STL is one closed solid.
- In cross-sections every 0.2 mm, no layer starts in mid air and there are no loose pieces thinner than a nozzle line.
- The gaps between moving parts are the same as in the original parts. The smallest is 0.25 mm, between the pivot tube and the shell.
- Tilt is clear from -5 to +45 degrees and first touches the feet at -6, same as the original parts. Pan is clear every 30 degrees. This assumes the bracket height in [docs/validation.md](../../docs/validation.md), which is an estimate until a servo is measured.
- Servo fit, screw fit and anything that hangs on the dovetail are not checked.

## Rebuild

```
pip install cadquery matplotlib
python3 case/src/fdm_parts.py
```

The feet, brackets and shell are modified Stack-chan files and stay under Apache-2.0, see [`third_party`](../third_party/README.md).
