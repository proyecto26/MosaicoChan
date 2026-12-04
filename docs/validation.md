# Assembly validation (SolidCraft)

Checked on 2026-12-04 with SolidCraft 0.54.1 (`solidcraft-cli mcp --headless`), driven over its MCP server.
No STEP file in the repo was changed; the assembly below exists only in the exported files in
`case/docs/renders/`.

## Parts and placement

| Part | Source | Placed by (mm) |
| --- | --- | --- |
| feet | `case/third_party/stack-chan/feet_SCS0009.step` | as imported, Z up, base on Z = 0 |
| bracket_f, bracket_b | `case/third_party/stack-chan/bracket_SCS0009.step` | (0.7, 4.7, 12.8) |
| shell | `case/third_party/stack-chan/shell_SCS0009.step` | (0.7, -17.5, 37.4) |
| dock | `case/mosaico_dock.step` (v0.2) | (0.7, -17.5, 37.4) |
| mosaico_block | 44.9 x 44.9 x 11.1 mm dummy, R3 corners, Y -16.6 to -5.5 | (0.7, -17.5, 37.4) |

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
down, limit it to -5 degrees.

### Bracket seat height (the 12.8 mm estimate)

At Z = 12.8 the underside of the bracket is 1.01 mm above the top of the feet (Z 9.21 vs 8.20), and
the bracket would touch the feet at Z = 11.79. The real seat height is set by the SCS0009 servo itself
(output spline to body flange), and no servo model is in these files, so it can't be confirmed here.
12.8 leaves a 1 mm running gap, which is consistent with a free pan; measure it on the first print.

### Mass properties

| Part | Size X x Y x Z (mm) | Volume (mm³) | Mass (g) |
| --- | --- | --- | --- |
| feet | 48.0 x 37.0 x 8.2 | 13 410 | 13.54 |
| bracket_f | 41.2 x 19.6 x 39.8 | 3 912 | 3.95 |
| bracket_b | 25.5 x 10.6 x 39.8 | 3 903 | 3.94 |
| shell | 54.0 x 42.5 x 54.0 | 15 100 | 15.25 |
| dock | 58.6 x 13.7 x 54.0 | 15 466 | 15.62 |
| mosaico_block (dummy) | 44.9 x 11.1 x 44.9 | 22 292 | 22.51 |
| **Total** | | | **74.82** |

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
* `tilt30_side.png` (head up 30 degrees) and `pan40_34_front.png` (head turned 40 degrees)

These are CAD renders on a white background, not photos.
