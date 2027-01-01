# MosaicoChan in SolveSpace 3.3

Open this directory in a checkout, or extract the entire ZIP from the viewer first. Keep the paths inside `case` intact. All units are millimetres. The viewer is a snapshot and does not watch for CAD edits.

## Inspect the mechanism

Open `MosaicoChan.slvs` for the neutral assembly. Middle-drag to orbit, scroll to zoom and right-drag to pan. Double-click a group in the Property Browser to activate it. Use the group list to step through the assembly. Reactivate the last group to see everything.

- `Exploded.slvs` separates the six main pieces for inspection.
- `Pan40_Tilt30.slvs` shows a turned and raised head.
- `Current-pose.slvs` is included when the head is turned or tilted in the viewer at the moment of the download. The camera angle is independent of the joints.
- The browser and SolveSpace use the same joint axes. The linked groups are free to move. These files are static placements. The viewer also shows the servos, magnets, screws, header, wires and the 5 V plug, which these files leave out. The viewer uses the FDM set. The ZIP also contains the matching print mesh at `case/fdm/mosaico_dock_fdm.stl`. Use it only with the flat FDM shell.

## Edit parts

Save a copy of a design in this directory before editing. Exit and reopen the assembly to refresh saved links.

- `Dock.slvs` is the v0.5 dock for the shell with tabs, drawn in SolveSpace. Its sketches are fully constrained, and the four corners mirror one another. To change the plastic in front of the magnets, activate `magnet-pockets` and double-click 0.80. To fit other magnets, activate `pockets-outline` and edit 3.20 or 5.20: the four pockets follow. The rails for the screw heads (`rails-outline`), the M3 holes (`M3-outline`) and the bay in the back (`bay-outline`) work the same way. Go back to the last group to inspect the solid. Each sketch has its own dimensions, so check that mating features still fit. The bevel around the front is left out.
- [`slvs_dock.py`](https://github.com/proyecto26/MosaicoChan/blob/main/case/src/slvs_dock.py) writes `Dock.slvs` from the sizes in `mosaico_dock.py`. It overwrites the file, so work on a copy.
- `Module.slvs` is a solid 44.9 × 44.9 × 11.1 mm fit reference, with 3 mm corner radii. It leaves out the four screw heads on the back of the Mosaico.
- `Edit-shell.slvs`, `Edit-feet.slvs` and both `Edit-*-bracket.slvs` start with a linked triangle mesh and a workplane. The shell sketch lies on the right face at X = 27. The others start on XY at Z = 0. Draw a closed contour and extrude it with Union or Difference. Check that the extrusion reaches the mesh. The original STL has no editable feature history. To use an edited mesh in a new assembly, export it under a new STL name in its original local axes, change the corresponding path in a copy of `pose.py` and generate another pose.
- The neutral assembly links directly to the STL references plus `Dock.slvs` and `Module.slvs`. The edit templates leave those references untouched.

For another pose, run `python pose.py --pan -35 --tilt 20` in this directory. Use `python pose.py --exploded --output MyExploded.slvs` to create a fresh exploded layout. The script uses only the Python standard library and never overwrites an existing file. In the viewer frame Y points up, Z faces the viewer. Tilt is around X through (0, 44.6, 0), followed by pan about Y at the origin. The heights use a bracket 16.5 mm above the desk, an [estimate](https://github.com/proyecto26/MosaicoChan/blob/main/docs/validation.md#check-with-the-servos) until a servo and its horn are measured. To correct it, follow [If your neck is lower](https://github.com/proyecto26/MosaicoChan/blob/main/case/README.md#if-your-neck-is-lower). The tilt limits of −5° and +45° come from the project's CAD checks. The firmware stops at +40°. Angles illustrate geometry, not commands to send to motors.

## Manufacturing and attribution

The design is a prototype. Export one part at a time. Mating faces coincide in the assembled pose, so SolveSpace can report intersections when exporting the entire assembly as a single solid. Check individual solids, clearances and real hardware before printing. Use the project's original [print files](https://github.com/proyecto26/MosaicoChan/tree/main/case) for unchanged parts. This project shows that original set, made for MJF nylon. On a filament printer use the parts in [`case/fdm`](https://github.com/proyecto26/MosaicoChan/tree/main/case/fdm), and do not mix the two sets.

The feet and bracket meshes are the Stack-chan v0 SCS0009 parts by Shinya Ishikawa and contributors. The shell is the project's re-engraved version. All poses and the shell edit template use the same `../shell_mosaicochan.stl`. Its mesh was aligned to a fine grid and short edges in the lettering were simplified for SolveSpace. These meshes remain under Apache 2.0, included in `../third_party/stack-chan/LICENSE`. The dock and viewer are part of Proyecto 26's [MosaicoChan](https://github.com/proyecto26/MosaicoChan).
