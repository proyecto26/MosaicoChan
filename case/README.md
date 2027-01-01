# MosaicoChan case · dock v0.5

The new printed part is the **Mosaico dock**. The feet and bracket come unchanged from Stack-chan case v0 for SCS0009, and are copied in [`third_party/stack-chan`](third_party/stack-chan/). The shell is `shell_mosaicochan.step` / `.stl`: the Stack-chan `shell_SCS0009` with its side engraving changed from "stack-chan" to "mosaico-chan" (same place, 0.5 mm deep, Liberation Sans 4.8 mm). It is a modified Apache-2.0 file; see [`third_party/README.md`](third_party/README.md).

| File | What it is |
|---|---|
| `mosaico_dock.step` | Editable CAD, import in any CAD program |
| `mosaico_dock.stl` | Ready to print |
| `src/mosaico_dock.py` | Parametric source ([CadQuery](https://github.com/CadQuery/cadquery)) |
| `third_party/` | Stack-chan parts and ESP-Mosaico reference models, each under its own license |

| Front | Back |
|---|---|
| ![Dock front](docs/dock_front.png) | ![Dock back](docs/dock_back.png) |

Size 58.8 × 54 × 19.2 mm. Volume 18.15 cm³ for the original shell, 18.56 cm³ for FDM. Choose the dock that matches the shell. A flat FDM dock cannot seat over the alignment tabs of the original shell.

## Features

- **Front.** Four grooves take the screw heads that stick out of the back of the Mosaico, so it lies flat. They also guide it while it slides. The ear on the right hides the header, with room for solder joints up to 1.8 mm wide. The other three sides are open, for the USB-C cable or another ESP-Mosaico.
- **Back.** A pocket in each corner where a 10 × 5 × 3 mm block stands, a bay with room for wires or a small board, a window for the wires, the holes for the M3 screws and four reliefs for the shell tabs. The FDM pair omits the tabs and reliefs.

[![X-ray view of the dock lying on the back of the Mosaico: a blue block stands in each corner, over the amber magnet of the Mosaico, with the M3 screw as a ring beside it](docs/dock_xray.png)](../docs/index.html#dock)

At [step 6](../docs/index.html#dock), select **X-ray** for this view or **Replay fit** to watch the blocks go in. Your blocks are blue, the magnets inside the Mosaico are amber and the rings are the M3 screws.

### Where the magnets go

![Left, where four loose blocks stood on the back of a real ESP-Mosaico, one in each corner. Middle, dock v0.5 from the front with its blocks in the same pose, an estimated 1.2 to 2.4 N towards the dock per corner. Right, a cut through a corner, with 0.8 mm of plastic between the block and the module](docs/dock_magnets.png)

The Mosaico holds a 4 × 4 × 4 mm magnet in each corner. On the back of a real one, loose 10 × 5 × 3 mm blocks end up in those corners, standing on their small face, 3 mm across and 5 mm up and down. Laid flat or diagonally they are pushed away. In the dock the blocks stand in the plate as they stood on the module. That is why the plate is 11 mm thick.

A pocket cannot go exactly behind the magnet. The M3 screw of the shell is just outside it, and the screw head of the Mosaico just inside. The pocket fits between them, 1.4 mm closer to the middle and 0.8 mm further up or down.

[`src/magnet_pull.py`](src/magnet_pull.py) estimates 1.2 to 2.4 N towards the dock per corner in nylon, and 1.4 to 2.7 N in the filament dock, which has 0.6 mm of plastic in front of the magnets. Two directions of the poles explain how the blocks stood, and the range covers both. The same model gives 2.3 to 4.6 N for the official battery base. The module weighs 0.31 N. Measure yours before you trust these numbers.

## Explore and edit the assembly

Open [MosaicoChan.slvs](solvespace/MosaicoChan.slvs) in SolveSpace 3.3 from a checkout. The [editing guide](solvespace/README.md) covers the native dock sketches, linked STL parts and pose generator.

For the assembly in 3D, download [the standalone page](../docs/index.html) and open it locally. It shows the filament set in [`fdm/`](fdm/). The original parts go together in the same order. The servo bodies, horns, screws, header and display are drawn to illustrate the mechanism. The **SolveSpace** button packages the CAD files of the original parts with their relative links intact.

![All the parts laid out on a cutting mat in the 3D page: shell, feet, dock, ESP-Mosaico, brackets, servos, horns, header, resistor, magnets, screws, 5 V socket, and the cable of the supply with its plug, capacitor and switch](../docs/images/assembly-parts.jpg)

The page carries copies of the parts and of the CAD files, so the page has to be refreshed [after a change](#changing-the-design).

## Printing

**Printing with filament? Use the parts in [`fdm/`](fdm/).** They are already turned to their print position and have shorter bridges. The parts in this folder are for MJF nylon, which prints without supports ([how to order](../docs/ordering.md)).

## Assembly

The [3D page](../docs/index.html#dock) shows these steps from 6 to 11. Before you start, [test each servo alone](../docs/validation.md#each-servo-alone). Turn the Mosaico off first with its POWER button, because it has a small battery inside. Leave the 5 V for the end.

1. **Magnets.** Lay the Mosaico face down on a soft cloth and put the dock on top of it, in its final place. Drop a block into each corner pocket, standing up. The right way round it snaps down, and its end is level with the plate. If it jumps back out, give it half a turn. If that fails, turn it end over end. Leave the Mosaico lying there, switched off: it holds the blocks until the shell closes the pockets.
2. **Head.** Build the brackets, servos, shell and feet as a normal Stack-chan with SCS0009 servos. Do this before the dock goes on: the side walls of the shell have to open about 4.5 to 5 mm to let the servos in. Then bring both servo leads up over the bracket. They come out at its front, and the dock closes that side.
3. **Screws.** Screw the dock to the shell with four M3 x 10 screws from inside the shell. They cut their own thread in the dock: turn each one slowly, straight, and stop when the head touches. Do not take them out more often than you need to. From here on the shell keeps the blocks in.
4. **Header.** Slide the Mosaico 8 mm to the left and lift it off. Solder four wires to the header, on the pins that the case calls `GND`, `IN`, `47` and `46` ([wiring](../docs/wiring.md)), then push it into the right slot of the Mosaico with your fingers, short tails towards the back. There is no blind plugging: you see every pin go in.
5. **Face.** Pass the wires through the window of the dock. Lay the Mosaico flat on the plate, 8 mm to the left of its place, with its four screw heads in the grooves. Press it lightly and slide it right until it stops at the ear. The magnets take over for the last 3 mm or so. The header goes along and ends up hidden inside.
6. **Wires.** Stick the 5 V socket on top of the neck with foam tape, open to the back. Pull the ends of the wires out through the open back of the shell and join them there: `GND` with the − of the socket and the black servo wires, `IN` with the + and the red ones, and `47` through the 1 kOhm resistor with the white ones. `46` goes to the white ones too, but [measure them first](../docs/wiring.md#servo-bus). Insulate the joints and tuck them in.
7. **Power.** Do the [checks before power](../docs/validation.md#before-you-switch-the-5-v-on). They also say which firmware the neck needs. Push the plug of the supply in with its switch off, and lead the cable out beside the back bracket. Then [switch it on](../docs/wiring.md#switch-it-on-and-off).

To take the face off, slide it 8 mm to the left and lift it. The wires come with it, so leave them long enough.

## Changing the design

Edit the files on the left. The ones on the right come out of them, so a change made there is lost at the next run.

| Edit | Writes |
|---|---|
| The top of `src/mosaico_dock.py` | `mosaico_dock.step` and `.stl` |
| The magnets in `src/mosaico_dock.py` and `src/magnet_pull.py` | `docs/dock_magnets.png`, with the poles and the estimated pull |
| `GAP` in `src/neck.py`, the height of the neck | Nothing by itself. The checks and the 3D page read it |
| `src/fdm_parts.py` | Everything in `fdm/`, from the files above and the Stack-chan ones |
| `src/slvs_dock.py` | `solvespace/Dock.slvs`, with the sizes of `mosaico_dock.py` |
| `SEAT` in `solvespace/pose.py` | The three poses in `solvespace/` |
| Text and drawing of `docs/index.html` | The page itself. `viewer_parts.py` and `pack_viewer.py` only replace the parts and the CAD files inside it |

After a change run this from the repo root, in this order. `check_fdm.py` stops you if a part no longer fits.

```
pip install cadquery trimesh manifold3d matplotlib scipy pillow
python3 case/src/mosaico_dock.py
python3 case/src/fdm_parts.py
python3 case/src/check_fdm.py
python3 case/src/magnet_pull.py --figure case/docs/dock_magnets.png
python3 case/src/slvs_dock.py
python3 case/src/viewer_parts.py
python3 case/solvespace/pack_viewer.py
```

`slvs_dock.py` also needs `solvespace-cli`. If it is not on your `PATH`, give its path after the name of the script. The last two scripts take `--check`, which only compares the page with the files. `pack_viewer.py` also stops when a pose is not what `pose.py` writes. The assembly in `docs/renders/`, the Blender file and the other pictures are made by hand from these files.

### If your neck is lower

The height of the neck is an estimate, because nobody has measured a servo with its horn in the feet. Build the neck with the horn and its screw, and measure the gap between the top of the feet and the underside of the brackets. The models use 4.67 mm.

With any gap from 2.5 mm up, use the files as they are. In the CAD the head clears the feet there. With less, look again at how the horn sits. Write your number in `GAP` and run the list above, and the checks and the 3D page will be about your robot.

The dock, the shell, the feet and the brackets never change. For the SolveSpace poses, set `SEAT` in `pose.py` to your gap plus 11.79, delete the three poses and write them again before `pack_viewer.py`:

```
cd case/solvespace
python3 pose.py --output MosaicoChan.slvs
python3 pose.py --exploded --output Exploded.slvs
python3 pose.py --pan 40 --tilt 30 --output Pan40_Tilt30.slvs
```

### Parameters

Useful parameters of the dock:

| Parameter | Default | Meaning |
|---|---|---|
| `SIDE` | `+1` | `-1` mirrors the dock, ear on the other side |
| `MAG_X`, `MAG_Z` | `18.0`, `20.3` | Centre of each block, from the centre of the dock |
| `MAG_SIZE` | `(3.2, 5.2)` | Pocket, across and up. The FDM generator uses 3.3 × 5.3 |
| `T` | `11.0` | Thickness of the plate: the 10 mm of the block, the skin and 0.2 mm of play |
| `SKIN` | `0.8` | Plastic between magnet and Mosaico. Thinner holds stronger: the official base has 0.65, the FDM generator uses 0.6. A print service flags walls under 0.8 mm |
| `RAIL_W`, `RAIL_DEPTH` | `4.0`, `1.6` | Grooves for the screw heads of the Mosaico |
| `SLIDE` | `8.0` | How far to the left the Mosaico goes on |
| `BAY`, `BAY_WALL` | `(30.5, 44.0)`, `2.6` | Width and height of the bay in the back, and the plastic left in front of it. The bay is 8.4 mm deep |
| `M3_TAP` | `2.6` | Hole the M3 screws cut their thread in. The FDM generator uses 2.8, because holes print small |
| `FIT` | `0.2` | Gap between the Mosaico and the ear, where it stops |
| `POGO_WINDOW` | `False` | Opens a slot over the 7 rear pads of the Mosaico. It comes out in the bay |

## Measurements used

Taken from the official ESP-Mosaico enclosure STL, [back cover](https://mosaico.ai/en/hardware/76P2pMyERm96) and battery base STL, the Stack-chan `shell_SCS0009` STEP, and photos of a real ESP-Mosaico with four loose magnets on its back.

| Feature | Value (mm) |
|---|---|
| Mosaico body | 44.9 x 44.9 x 11.1 |
| Side slot holes | 2 x 10, 1 x 1 mm, pitch 2.54, centred on the edge |
| Slot rows, distance from the back face | 2.23 and 4.77 |
| USB-C port, distance from the back face | 2.24 to 5.6 |
| Loose 10 × 5 × 3 blocks on the back of a real Mosaico | Standing, 3 across and 5 up and down, centred about 19.7 to the side and 19.5 up or down. Read from a photo, ±0.3 |
| Magnets of the Mosaico | 4 × 4 × 4, one per corner. The model uses (19.4, 19.5) from the centre |
| Official parts that meet them, from the centre | Back cover (19.14, 19.33), [battery base](third_party/README.md#esp-mosaico) (19.23, 19.23) with 0.65 of plastic in front |
| Screws on the back of the Mosaico | Seats 3.5 wide at (±18.72, ±15.04) in the back cover. On photos the heads are about 3.1 wide and stick out about 1 |
| Rear pad row in the official base | 7 holes, pitch 2.54, 15.3 above centre |
| Shell M3 holes | +/-21.86 from centre, both axes |
| Shell mounting lugs | 4.2 thick, back face 5.0 behind the shell front |
| Shell alignment tabs | 9.8 x 6.2, 1.0 proud of the shell front |
