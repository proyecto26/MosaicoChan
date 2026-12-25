# MosaicoChan case

One new printed part, the **Mosaico dock**. The feet and bracket come unchanged from Stack-chan case v0 for SCS0009, and are copied in [`third_party/stack-chan`](third_party/stack-chan/). The shell is `shell_mosaicochan.step` / `.stl`: the Stack-chan `shell_SCS0009` with its side engraving changed from "stack-chan" to "mosaico-chan" (same place, 0.5 mm deep, Liberation Sans 4.8 mm). It is a modified Apache-2.0 file; see [`third_party/README.md`](third_party/README.md).

| File | What it is |
|---|---|
| `mosaico_dock.step` | Editable CAD, import in any CAD program |
| `mosaico_dock.stl` | Ready to print |
| `src/mosaico_dock.py` | Parametric source ([CadQuery](https://github.com/CadQuery/cadquery)) |
| `third_party/` | Stack-chan parts and ESP-Mosaico reference models, each under its own license |

| Front | Back |
|---|---|
| ![Dock front](docs/dock_front.png) | ![Dock back](docs/dock_back.png) |

Size: 58.6 x 54 x 13.7 mm. Volume: 15.6 cm3. Thinnest wall: 1.2 mm.

## Features

- **Front:** four hex pockets for M3 nuts, two guide lips, and the ear with the header cavity.
- **Back:** two pockets for 10 x 5 x 3 mm magnets (two stacked 10 x 5 x 2 or one 10 x 4 x 4 also fit), the wire slot, and four reliefs for the alignment tabs of the shell.

## Explore and edit the assembly

Open [MosaicoChan.slvs](solvespace/MosaicoChan.slvs) in SolveSpace 3.3 from a checkout. The [editing guide](solvespace/README.md) covers the native dock sketches, linked STL parts and pose generator.

For the assembly in 3D, download [the standalone page](../docs/index.html) and open it locally. It shows the filament set in [`fdm/`](fdm/). The original parts go together in the same order. The servo bodies, horns, screws, header and display are drawn to illustrate the mechanism. The **SolveSpace** button packages the CAD files of the original parts with their relative links intact.

![All the parts laid out on a cutting mat in the 3D page: shell, feet, dock, ESP-Mosaico, brackets, servos, horns, header, magnets and screws](../docs/images/assembly-parts.jpg)

The page carries copies of the parts. After a part changes, run these from the repo root. With `--check` they only compare the copies with the checkout.

- `python case/src/viewer_parts.py` updates the parts shown in 3D from `case/fdm`. It needs the packages listed at the top of the file.
- `python case/solvespace/pack_viewer.py` updates the CAD download.

## Printing

**Printing with filament? Use the parts in [`fdm/`](fdm/)**, which are already turned to their print position. The notes below are for the original dock.

- PLA or PETG, 0.2 mm layers, 3 walls.
- Back face on the bed.
- Supports only inside the ear (the roof bridges 27 mm).

## Assembly

1. Press an M3 nut into each hex pocket on the front.
2. Glue the two magnets into the back pockets, pushed all the way in. **Check polarity first:** hold each magnet against the back of the Mosaico at its final position and mark the side that attracts.
3. Trim the bent tails of the 2x10 right-angle header to 2.5 mm past its plastic body, or it does not fit into the ear. Then solder thin wires flat along them (see [wiring](../docs/wiring.md)).
4. Plug the header into the right slot of the Mosaico, then bring the Mosaico close to the dock 7 to 8 mm to the left of its place. Slide it to the right, 1 to 2 mm above the plate, until the header tails pass the edge of the wire slot. Then lower it and slide the last 3 to 4 mm flat on the plate. The wires go through the slot. Try this once before soldering: the check does not include the wires.
5. With the Mosaico in place, glue the header body to the ear. The Mosaico acts as the jig, so the header ends up at the right height.
6. Once the glue has set, slide the Mosaico 6 mm to the left and lift it off.
7. Build the brackets, servos, shell and feet as a normal Stack-chan with SCS0009 servos. Do this before the dock goes on: the side walls of the shell have to open about 4.5 to 5 mm to let the servos in.
8. Screw the dock to the shell with four M3 x 10 screws from inside the shell, then slide the Mosaico back on.

The bottom lip of this dock is in the way of a normal USB-C plug, which only fits with the Mosaico off the dock. The dock in `fdm/` has a gap for it.

## Changing the design

Edit the parameters at the top of `src/mosaico_dock.py`, then:

```
pip install cadquery
python3 src/mosaico_dock.py
```

Useful parameters:

| Parameter | Default | Meaning |
|---|---|---|
| `SIDE` | `+1` | `-1` mirrors the dock, ear on the other side |
| `FIT` | `0.2` | Clearance around the Mosaico |
| `MAG_X` | `18.3` | Magnet pocket centre. The official base uses 18.92 |
| `MAG_SIZE` | `(5.2, 10.4)` | Pocket for a 10 x 5 mm magnet. Use `(4.1, 10.4)` with `MAG_X = 18.92` for 4 x 4 x 10 |
| `SKIN` | `1.3` | Plastic between magnet and Mosaico. Thinner holds stronger but may be flagged as a thin wall |
| `LIP_H` | `1.8` | Height of the guide lips. Keep it under 2.2 |
| `POGO_WINDOW` | `False` | Opens a slot over the 7 rear pads of the Mosaico |

## Measurements used

Taken from the official ESP-Mosaico enclosure STL, the official battery base STL and the Stack-chan `shell_SCS0009` STEP.

| Feature | Value (mm) |
|---|---|
| Mosaico body | 44.9 x 44.9 x 11.1 |
| Side slot holes | 2 x 10, 1 x 1 mm, pitch 2.54, centred on the edge |
| Slot rows, distance from the back face | 2.23 and 4.77 |
| USB-C port, distance from the back face | 2.24 to 5.6 |
| Magnets in the official base | 4 x 10 slots centred on the left and right edges, 18.92 from centre |
| Rear pad row in the official base | 7 holes, pitch 2.54, 15.3 above centre |
| Shell M3 holes | +/-21.86 from centre, both axes |
| Shell mounting lugs | 4.2 thick, back face 5.0 behind the shell front |
| Shell alignment tabs | 9.8 x 6.2, 1.0 proud of the shell front |
