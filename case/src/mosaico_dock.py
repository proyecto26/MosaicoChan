"""MosaicoChan dock v0.5

A front plate that replaces the M5Stack core on a Stack-chan v0 shell
(shell_SCS0009) and holds an ESP-Mosaico instead:

  * Four 10 x 5 x 3 mm blocks that STAND on their small face, one behind each
    corner magnet of the Mosaico, 3 mm sideways and 5 mm up and down. That is how
    loose blocks settle on the back of the module. Laid flat or turned diagonal
    they get pushed off. The lugs of the shell close the pockets.
  * Rails for the four screw heads that stick out of the back of the Mosaico.
    They let it sit flat and guide the slide, so there are no lips around it:
    the USB-C port is free and a second Mosaico can join on the left or on top.
  * An "ear" on the right side that hides a 2x10 right-angle pin header, and a
    window behind it. The header is plugged into the Mosaico by hand, wires
    already soldered. Then both lie flat on the plate and slide into the ear.
  * The M3 screws of the Stack-chan shell cut their own thread in the plate.
  * A bay in the back with room for the wires or a small board.

Coordinates (same frame as the Stack-chan shell STEP):
  X: left/right, +X is the viewer's right when looking at the face
  Y: depth, the dock back face is Y = 0 and the face points to -Y
  Z: up

Run:  python3 mosaico_dock.py            (writes ../mosaico_dock.step / .stl)
Requires: cadquery >= 2.4
"""
import os
import cadquery as cq

# ----------------------------------------------------------------- parameters
# Stack-chan v0 shell interface (measured on shell_SCS0009.stl)
SHELL_W = 54.0            # shell outer width and height
SHELL_R = 5.0             # shell outer corner radius
M3_PITCH = 21.86          # M3 hole offset from centre (both axes)
TAB_IN = 24.3             # the shell has 1 mm alignment tabs along its front corners, from
TAB_X, TAB_Z = 15.6, 19.2  # here outwards. The relief is an L that leaves the screw its thread,
TAB_CORNER = 1.6          # with this much cut off its corner, because the tabs are round there
TAB_DEPTH = 1.2
TAB_RELIEF = True         # False leaves the back flat (FDM set, whose shell has no tabs)

# ESP-Mosaico (measured on the official enclosure STL)
MOS_W = 44.9              # width and height
MOS_T = 11.1              # thickness

# Dock plate
T = 11.0                  # plate thickness: a 10 mm block, the skin and 0.2 mm of play
SKIN = 0.8                # plastic between magnet and Mosaico (0.65 in the official battery base)
BEVEL = 2.0               # front edge of the plate, only for looks
FIT = 0.2                 # gap between the Mosaico and the ear, where it stops

# Screws of the Mosaico: place from the official back cover, whose seats are 3.5 mm wide.
# On photos the heads are about 3.1 mm wide and 1 mm proud.
HEAD_X, HEAD_Z = 18.72, 15.04
RAIL_W = 4.0
RAIL_DEPTH = 1.6
SLIDE = 8.0               # the Mosaico goes on this far to the left and slides in

# Magnets of the Mosaico: 4 x 4 x 4 mm in the corners, about (19.4, 19.5) from the centre.
# Official parts that meet them: back cover (19.14, 19.33), charging holder (19.13, 19.13),
# battery base (19.23, 19.23). The M3 screw of the shell is just outside, at 21.86, and the
# rail just inside. The pocket goes between both, 1.4 mm further in and 0.8 mm further up.
MAG_X, MAG_Z = 18.0, 20.3
MAG_SIZE = (3.2, 5.2)     # pocket: across, up and down. The third side, 10 mm, is the depth

# The M3 x 10 screws from the shell cut their thread in this hole. Minor
# diameter of M3 is 2.46.
M3_TAP = 2.6
M3_DEPTH = 8.5            # blind, the front stays closed

# Ear with the 2x10 right-angle header (plugs into the right slot, H1)
EAR_HALF_Z = 15.0
EAR_CAV_HALF_Z = 13.5
EAR_X_IN = MOS_W / 2 + FIT          # 22.65, also the X stop for the Mosaico
EAR_CAV_X_OUT = 30.6      # the outer row of tails is at 29.34, or FIT further out when the Mosaico is pushed
                          # until it stops. That leaves room for joints 1.8 mm wide
EAR_WALL = 1.2
EAR_TOP = 8.2             # ear height above the plate front face
EAR_ROOF = 1.4
EAR_CHAMFER = 0.0         # 45 degree chamfer under the ear roof, shortens the bridge (FDM)
WINDOW_X = (17.0, 24.8)   # open through the plate. The inner edge is where the tails of the
                          # header are when the Mosaico goes on, the outer one the shell wall
POCKET_DEPTH = 5.0        # blind part under the ear: tails up to 3.2 mm, solder and wires

# Bay in the back. The brackets stay at least 4.1 mm behind the plate at any tilt.
BAY = (30.5, 44.0)        # width, height
BAY_WALL = 2.6            # plate left in front of it, 1.0 under the rails
BAY_CHAMFER = 0.0         # 45 degree chamfer around its floor, shortens the bridge (FDM)

POGO_WINDOW = False       # optional slot over the 7 rear pads (future use)
POGO_Z = -15.3            # same side as the USB-C port
POGO_HALF_X = 9.5
POGO_W = 3.2

SIDE = +1                 # +1: ear on +X (viewer's right). -1 mirrors the part


def box(x0, x1, y0, y1, z0, z1):
    return (cq.Workplane("XY")
            .box(x1 - x0, y1 - y0, z1 - z0, centered=False)
            .translate((x0, y0, z0)))


def rounded_plate(half, radius, y0, y1):
    """Square plate in the XZ plane with rounded corners, from y0 to y1."""
    return (cq.Workplane("XZ")
            .rect(2 * half, 2 * half)
            .extrude(-(y1 - y0))          # XZ workplane normal is -Y
            .edges("|Y").fillet(radius)
            .translate((0, y0, 0)))


def build():
    half = SHELL_W / 2
    front = -T

    # --- plate
    dock = rounded_plate(half, SHELL_R, front, 0)
    if BEVEL:
        dock = dock.faces("<Y").edges().chamfer(BEVEL)

    # --- ear block (outer)
    ear = box(EAR_X_IN, EAR_CAV_X_OUT + EAR_WALL, front - EAR_TOP, 0, -EAR_HALF_Z, EAR_HALF_Z)
    dock = dock.union(ear.edges("|Y").edges(">X").fillet(2.0))

    # --- ear cavity for the header body (open towards the Mosaico)
    cavity = box(EAR_X_IN - 1.0, EAR_CAV_X_OUT, front - (EAR_TOP - EAR_ROOF), front,
                 -EAR_CAV_HALF_Z, EAR_CAV_HALF_Z)
    if EAR_CHAMFER:
        cavity = cavity.faces("<Y").edges("|X or >X").chamfer(EAR_CHAMFER)
    dock = dock.cut(cavity)
    # --- room for the header tails, and the window the wires go through
    dock = dock.cut(box(WINDOW_X[0], EAR_CAV_X_OUT, front, front + POCKET_DEPTH,
                        -EAR_CAV_HALF_Z, EAR_CAV_HALF_Z))
    dock = dock.cut(box(*WINDOW_X, front, 0, -EAR_CAV_HALF_Z, EAR_CAV_HALF_Z))

    # --- bay with room for the wires or a small board
    bay = box(-BAY[0] / 2, BAY[0] / 2, front + BAY_WALL, 0, -BAY[1] / 2, BAY[1] / 2)
    if BAY_CHAMFER:
        bay = bay.faces("<Y").edges().chamfer(BAY_CHAMFER)
    dock = dock.cut(bay)

    for sz in (+1, -1):
        for sx in (+1, -1):
            # --- rail for a screw head, from where the Mosaico goes on to where it stays
            x0 = max(sx * HEAD_X - SLIDE - RAIL_W / 2, -half)
            dock = dock.cut(box(x0, sx * HEAD_X + RAIL_W / 2, front, front + RAIL_DEPTH,
                                sz * HEAD_Z - RAIL_W / 2, sz * HEAD_Z + RAIL_W / 2))

            # --- pocket for a standing block, open at the back
            cx, cz = sx * MAG_X, sz * MAG_Z
            dock = dock.cut(box(cx - MAG_SIZE[0] / 2, cx + MAG_SIZE[0] / 2, front + SKIN, 0,
                                cz - MAG_SIZE[1] / 2, cz + MAG_SIZE[1] / 2))
            # --- hole the M3 screw threads into
            dock = dock.cut(cq.Workplane("XZ").center(sx * M3_PITCH, sz * M3_PITCH)
                            .circle(M3_TAP / 2).extrude(M3_DEPTH))

            # --- relief for the 1 mm alignment tabs of the shell (back face)
            if TAB_RELIEF:
                a, b, out = TAB_IN, TAB_IN - TAB_CORNER, half + .5
                ell = [(TAB_X, a), (b, a), (a, b), (a, TAB_Z), (out, TAB_Z), (out, out), (TAB_X, out)]
                dock = dock.cut(cq.Workplane("XZ").polyline([(sx * x, sz * z) for x, z in ell]).close()
                                .extrude(TAB_DEPTH))

    # --- optional window over the rear pogo pads
    if POGO_WINDOW:
        dock = dock.cut(box(-POGO_HALF_X, POGO_HALF_X, front, 0,
                            POGO_Z - POGO_W / 2, POGO_Z + POGO_W / 2))

    if SIDE < 0:
        dock = dock.mirror("YZ")
    return dock


def mosaico_dummy():
    """Bounding block of the ESP-Mosaico in its docked position (for checks)."""
    h = MOS_W / 2
    return box(-h, h, -T - MOS_T, -T, -h, h)


if __name__ == "__main__":
    here = os.path.dirname(os.path.abspath(__file__))
    out = os.path.normpath(os.path.join(here, ".."))
    part = build()
    cq.exporters.export(part, os.path.join(out, "mosaico_dock.step"))
    cq.exporters.export(part, os.path.join(out, "mosaico_dock.stl"),
                        tolerance=0.02, angularTolerance=0.1)
    bb = part.val().BoundingBox()
    print("mosaico_dock: %.2f x %.2f x %.2f mm, volume %.2f cm3" % (
        bb.xlen, bb.ylen, bb.zlen, part.val().Volume() / 1000))
