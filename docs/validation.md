# Assembly validation (SolidCraft)

Checked on 2026-12-04 with SolidCraft 0.54.1 (`solidcraft-cli mcp --headless`), driven over its MCP server.
No STEP file in the repo was changed; the assembly below exists only in the exported files in
`case/docs/renders/`.

## Parts and placement

| Part | Source | Placed by (mm) |
| --- | --- | --- |
| feet | `case/third_party/stack-chan/feet_SCS0009.step` | as imported, Z up, base on Z = 0 |
| bracket_f, bracket_b | `case/third_party/stack-chan/bracket_SCS0009.step` | (0.7, 4.7, 12.8) |
| shell | `case/shell_mosaicochan.step` | (0.7, -17.5, 37.4) |
| dock | `case/mosaico_dock.step` (v0.2) | (0.7, -17.5, 37.4) |
| mosaico_block | 44.9 x 44.9 x 11.1 mm dummy, R3 corners (the real enclosure has R 1.5, measured on `esp-mosaico_enclosure.stl`), Y -16.6 to -5.5 | (0.7, -17.5, 37.4) |

Axes measured on the exact faces of the STEP files:

* Pan axis: servo horn pocket in the feet at X = 0, Y = 0. Bracket pan boss at X = -0.727, Y = -4.727,
  so the bracket translation leaves it 0.027 mm off in X and Y.
* Tilt axis: bracket at Y = -4.727, Z = 28.108; shell at Y = 17.500, Z = 3.500. After the moves both
  sit at Z = 40.90 (difference under 0.01 mm) and 0.027 mm apart in Y.

## Results

Positive tilt means the face looks up.

| Check | Result | Numbers |
| --- | --- | --- |
| a. Interference at tilt 0, every pair | PASS | 0 overlaps in 6 checked pairs. Closest: dock-shell and dock-Mosaico touch (0 mm, by design); bracket_f-shell 0.25 mm; feet-bracket 1.01 mm |
| b. Tilt sweep -10 to +45 in 5 degree steps | FAIL at -10 | First collision at -10: feet x dock 193.3 mm³, feet x shell 6.1 mm³. Clear from -5 to +45 (bracket-shell stays at 0.25 mm). 1 degree refinement: clear at -5, first contact at -6 (feet x dock 0.25 mm³) |
| c. Pan sweep, 30 degree steps (30 to 330) | PASS | No collision; feet to bracket stays at 1.01 mm at every step |
| d. Mass and centre of mass (PA12, 1.01 g/cm³) | PASS | See table below |
| e. Minimum wall thickness of the dock | NOT SUPPORTED | SolidCraft 0.54.1 has no wall-thickness command; not run |

The usable tilt range is therefore about -5 to +45 degrees. If the firmware ever drives the head
down, limit it to -5 degrees. [Check with the servos](#check-with-the-servos) repeats this at a
corrected height.

### Bracket seat height (the 12.8 mm estimate)

At Z = 12.8 the underside of the bracket is 1.01 mm above the top of the feet (Z 9.21 vs 8.20), and
the bracket would touch the feet at Z = 11.79. The real seat height is set by the SCS0009 servo itself
(output spline to body flange), and no servo model is in these files, so it can't be confirmed here.
12.8 leaves a 1 mm running gap, which is consistent with a free pan; measure it on the first print.

**Correction, 2026-12-24:** 12.8 is too low. See the next section.

### Check with the servos

Done on 2026-12-24 with an SCS0009 modelled from the [Feetech drawing](https://files.seeedstudio.com/products/Feetech/SCS0009-Specifications.pdf),
on the parts in `case/fdm`. The servo horn is a stand-in, because Feetech does not publish its size.

* At 12.8 the shaft of the pan servo would sit 1.2 mm inside the feet. With the horn in its pocket the
  bracket sits at about 16.5 mm and the tilt axis at about 44.6 mm. The SolveSpace files and the web
  viewer use these heights. The renders and the Blender file still use 12.8 and 40.9.
* At 16.5 the head no longer reaches the feet when it looks down. The dock touches the front bracket
  past -14 degrees.
* Looking up, the shell touches the back bracket at 47 degrees. The gap is 0.3 mm at +45 and more than
  1 mm at +40, so the firmware stops at +40.
* Pan is clear all the way round at -5, 0 and +45 degrees of tilt, in 5 degree steps, without a cable.
* The side walls of the shell have to open 4.5 to 5 mm in total for the servos to go in. The original
  Stack-chan shell needs the same.

### Mass properties

| Part | Size X x Y x Z (mm) | Volume (mm³) | Mass (g) |
| --- | --- | --- | --- |
| feet | 48.0 x 37.0 x 8.2 | 13 410 | 13.54 |
| bracket_f | 41.2 x 19.6 x 39.8 | 3 912 | 3.95 |
| bracket_b | 25.5 x 10.6 x 39.8 | 3 903 | 3.94 |
| shell | 54.0 x 42.5 x 54.0 | 15 105 | 15.26 |
| dock | 58.6 x 13.7 x 54.0 | 15 466 | 15.62 |
| mosaico_block (dummy) | 44.9 x 11.1 x 44.9 | 22 292 | 22.51 |
| **Total** | | | **74.83** |

Centre of mass of the whole robot (feet frame):

* Tilt 0: (1.17, -12.73, 32.16) mm
* Tilt +45: (1.17, -9.84, 41.37) mm

Both fall inside the feet footprint (X -24 to 24, Y -23 to 14). At tilt 0 it is 10.3 mm from the
front edge.

The dummy block is solid PA12 at the density the check asked for, so its 22.5 g is not the real
module's weight. Weigh the ESP-Mosaico when it arrives and redo this check; the servos are not
modelled either.

## Exports (`case/docs/renders/`)

* `mosaicochan_assembly.step` and `mosaicochan_assembly.glb`: tilt 0, pan 0
* `34_front_left.png`, `34_front_right.png`, `side.png`, `back.png`, `top.png`
* `tilt30_side.png` (head up 30 degrees) and `pan40_34_front.png` and `pan40_front.png` (head turned 40 degrees; the second with the camera in front of the base)

These are CAD renders on a white background, not photos.

## Cross-check in Blender

The exported `mosaicochan_assembly.glb` was imported into Blender through its MCP server and checked independently of SolidCraft:

* Bounding boxes of all six parts match the SolidCraft numbers to 0.01 mm, so the export kept the assembly placement.
* Mesh volumes match within 0.1 % (for example shell 15 109 vs 15 105 mm³, dock 15 465 vs 15 466 mm³).
* Every part is watertight once the glTF seam vertices are merged (0 non-manifold edges).
* Triangle collision tests (BVH overlap) give the same answers as SolidCraft. At tilt 0 the only contacts are the faces of the dock touching the shell and the Mosaico block, which are touching by design. Tilt is clear from -5 to +45 degrees and collides with the feet at -10. Pan is clear at every 30 degree step.

## Realistic images (AI generated)

`docs/images/ai-renders/` holds seven photo-style images of the same views. Each was made by Codex's image generation tool from one of the CAD renders above, used as the only reference. They are AI-generated illustrations, not photos of a printed robot. The screen face and the material finish are invented, and small details such as extra holes may differ from the model.

`validation_sheet.jpg` shows each view in three columns: the SolidCraft render, a Blender render of the exported GLB, and the AI image. What the comparison shows:

* Kept in all seven: the cube shell with the three round side holes and the square slot, the dock with the ear on the right of the module, the low two-pad base, and no invented neck or legs.
* Tilt 30: the head is raised by about the same angle and the base stays flat.
* Pan 40: the first attempt barely showed the turn, so it was generated again with a more explicit description of the pose. The image in the folder is the second one.
* 3/4 right: generated again after the shell label changed, and shows "mosaico-chan" engraved on the side as in the CAD.
* Back: the details inside the open back are only approximate.

## Shell with the MosaicoChan label

The shell in this check is `case/shell_mosaicochan.step`: the Stack-chan shell with its side engraving changed to "mosaico-chan". The change is limited to the outer 0.5 mm of the right wall, so the bounding box is identical and volume grows by 5.7 mm³. All the checks above were run again with it and give the same results.

## Shell STL in SolveSpace

SolveSpace 3.3 reported self-intersections when re-exporting the original shell alone. CGAL detected zero intersecting triangle pairs in both versions. This was a compatibility adjustment to the mesh. The STEP design and upstream Stack-chan files are unchanged.

The replacement uses the original local axes. Vertices were rounded to a 1/16384 mm grid, then short edges in the recessed lettering were simplified. SolveSpace now exports the individual shell without the warning. The Blender scene and the web display still use the earlier visual geometry. The downloadable SolveSpace ZIP uses the updated print STL.

| Check | Previous STL | Updated STL |
|---|---:|---:|
| Triangles | 64,322 | 63,092 |
| Size X × Y × Z (mm) | 54 × 42.5 × 54 | 54 × 42.5 × 54 |
| Signed volume (mm³) | 15,106.746 | 15,106.697 |
| Connected closed components | 1 | 1 |

For a surface comparison, sample the vertices, all three edge midpoints per triangle, face centroids and one random barycentric point per face in each direction (NumPy default RNG, seed 26). The largest point-to-triangle distance observed with libigl was 0.0018 mm across 700,717 samples. This is a sampled result, not a bound on physical fit.

To repeat the export check, run `solvespace-cli export-mesh -t 0.02 -o "%-check.stl" case/solvespace/Edit-shell.slvs` from the repo root. Inspect the log for warnings. The assembled view has coincident mating surfaces, so export each part separately.

## Desk photos (AI generated)

`docs/images/photos/` holds the README pictures: a 16:9 hero and six 9:16 portrait shots (3/4 left, 3/4 right, side, back, tilt 30, pan 40). Codex made each one from three references: the matching CAD render from `case/docs/renders/`, which sets the geometry; two product images of the ESP-Mosaico, so the module appears as it really is (black version: a display that fills the front, rows of square holes and a pin label table on the side wall, USB-C between two buttons on the bottom edge, vents and an orange slide switch on the top edge); and the earlier head-only concept photo, used only for the setting and light. The prompt also gives the module's real corner radius, about 1.5 mm on its 44.9 mm square, because the CAD stand-in has R3 and the first images made the module look like a soft rounded tile. A first try put the label table and the USB-C on the front of the module; the three front views were generated again with an explicit correction. The pan 40 photo uses its own CAD render (`case/docs/renders/pan40_front.png`): the head turned 40 degrees, with the camera in front of the base, so the display is seen at a natural angle. The first version used the edge-on view of `pan40_34_front.png`, and the module came out distorted. Each image was compared with its CAD render. All keep the shell holes and slot, the dock screws, the ear block, the bracket in the open back and the two-pad base. The 3/4 right view shows the "mosaico-chan" engraving, reading from bottom to top. In the pan 40 view the base faces the camera and the head is clearly turned. These are illustrations, not photos of a printed robot.

## Blender assembly with pan and tilt

`case/docs/mosaicochan_assembly.blend` holds the parts to print, imported from the repo STLs and placed with the offsets above: `MC_dock` (v0.2), `MC_shell` (`shell_mosaicochan`), `MC_feet`, `MC_bracket_f` and `MC_bracket_b`, plus the official ESP-Mosaico enclosure as a reference (`MC_esp_mosaico_enclosure`, an open bezel, so the module shows no display). Units are millimetres. Every bounding box matches the SolidCraft assembly to 0.01 mm.

Two empties drive the movement. `PAN_axis_Z` sits on the pan axis (centre of the horn pocket in the feet) and carries the brackets and the head. `TILT_axis_X` sits on the tilt axis (Z = 40.9 mm) and carries the shell, the dock and the module; its X rotation is minus the tilt, limited to -5..+45 degrees. The pan limit is +-90 degrees.

In the bracket the pan servo pocket is 12.46 mm wide for the 12.1 x 23.2 mm SCS0009 body (12.36 mm for the tilt servo), standing, with the output down into the feet; the tilt servo lies above it with its output to the right wall of the shell and a pin into the left wall. The servos are not modelled.

The stored actions `PAN_axis_Z_demo_anim` and `TILT_axis_X_demo_anim` (275 frames) made the earlier README animation (replaced by the trailer `docs/images/mosaicochan_trailer.gif`): pan +-40, tilt +30, +45 and -5, then two combined poses. A triangle overlap test at those poses finds no contact between the head and the feet. The file opens in a still pose: pan 15, tilt 15 (face up).
