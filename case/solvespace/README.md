# MosaicoChan in SolveSpace 3.3

Open this directory in a checkout, or extract the entire ZIP from the viewer first. Keep the paths inside `case` intact. All units are millimetres. The viewer is a snapshot and does not watch for CAD edits.

## Inspect the mechanism

Open `MosaicoChan.slvs` for the neutral assembly. Middle-drag to orbit, scroll to zoom and right-drag to pan. Double-click a group in the Property Browser to activate it. Use the group list to step through the assembly. Reactivate the last group to see everything.

- `Exploded.slvs` separates the six main pieces for inspection.
- `Pan40_Tilt30.slvs` shows a turned and raised head.
- `Current-pose.slvs` is included when the head is turned or tilted in the viewer at the moment of the download. The camera angle is independent of the joints.
- The browser and SolveSpace use the same joint axes. The linked groups are free to move. These files are static placements. Servo bodies, magnets, screws, wiring and the header are illustrated in the HTML viewer only. The viewer shows the filament versions of the printed parts from `case/fdm`, these files the original ones.

## Edit parts

Save a copy of a design in this directory before editing. Exit and reopen the assembly to refresh saved links.

- `Dock.slvs` is a native reconstruction of the v0.2 design. Activate a sketch such as `magnet-pockets`, then double-click a dimension to edit it. Go back to the last group to inspect the solid. The plate is 5.5 mm thick. The rear pockets are 4.2 mm deep, leaving 1.3 mm at the front. Other groups include the right ear, header cavity, tail clearance, wire route, M3 holes, hex recesses, alignment reliefs and guide lips. Some geometry is underconstrained. Features on different sketches are independent, so check mating features after changes.
- `Module.slvs` is a solid 44.9 × 44.9 × 11.1 mm fit reference, with 3 mm corner radii.
- `Edit-shell.slvs`, `Edit-feet.slvs` and both `Edit-*-bracket.slvs` start with a linked triangle mesh and a workplane. The shell sketch lies on the right face at X = 27. The others start on XY at Z = 0. Draw a closed contour and extrude it with Union or Difference. Check that the extrusion reaches the mesh. The original STL has no editable feature history. To use an edited mesh in a new assembly, export it under a new STL name in its original local axes, change the corresponding path in a copy of `pose.py` and generate another pose.
- The neutral assembly links directly to the STL references plus `Dock.slvs` and `Module.slvs`. The edit templates leave those references untouched.

For another pose, run `python pose.py --pan -35 --tilt 20` in this directory. Use `python pose.py --exploded --output MyExploded.slvs` to create a fresh exploded layout. The script uses only the Python standard library and never overwrites an existing file. In the viewer frame Y points up, Z faces the viewer. Tilt is around X through (0, 44.6, 0), followed by pan about Y at the origin. The heights use a bracket 16.5 mm above the desk, an [estimate](../../docs/validation.md#check-with-the-servos) until a servo and its horn are measured. To correct it, change `SEAT` in `pose.py` and generate the poses again. The tilt limits of −5° and +45° come from the project's CAD checks. The firmware stops at +40°. Angles illustrate geometry, not commands to send to motors.

## Manufacturing and attribution

The design is a prototype. Export one part at a time. Mating faces coincide in the assembled pose, so SolveSpace can report intersections when exporting the entire assembly as a single solid. Check individual solids, clearances and real hardware before printing. Use the project's original [print files](https://github.com/proyecto26/MosaicoChan/tree/main/case) for unchanged parts. This project shows that original set, made for MJF nylon. On a filament printer use the parts in [`case/fdm`](https://github.com/proyecto26/MosaicoChan/tree/main/case/fdm), and do not mix the two sets.

The feet and bracket meshes are the Stack-chan v0 SCS0009 parts by Shinya Ishikawa and contributors. The shell is the project's re-engraved version. All poses and the shell edit template use the same `../shell_mosaicochan.stl`. Its mesh was aligned to a fine grid and short edges in the lettering were simplified for SolveSpace. These meshes remain under Apache 2.0, included in `../third_party/stack-chan/LICENSE`. The dock and viewer are part of Proyecto 26's [MosaicoChan](https://github.com/proyecto26/MosaicoChan).
