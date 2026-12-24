"""MosaicoChan dock v0.2

A front plate that replaces the M5Stack core on a Stack-chan v0 shell
(shell_SCS0009) and holds an ESP-Mosaico instead:

  * 2 magnets (10 x 5 x 3 mm, a size that is easy to buy) behind a 1.3 mm
    skin, over the position the official ESP-Mosaico battery base uses.
    The pocket also takes two stacked 10 x 5 x 2 or one 10 x 4 x 4.
  * An "ear" on the right side that hides a 2x10 right-angle pin header.
    The Mosaico slides onto it from the left, so power, servo UART and I2C
    all go through the right module slot (H1) with no visible cable.
  * 4 captive M3 nuts on the Stack-chan shell screw pattern.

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
TAB_X = (15.6, 27.5)      # 1 mm alignment tabs on the shell front corners.
TAB_Z = (19.2, 27.5)      # The relief runs out to the plate edge, no thin rim
TAB_DEPTH = 1.2
TAB_RELIEF = True         # False leaves the back flat (FDM set, whose shell has no tabs)

# ESP-Mosaico (measured on the official enclosure STL)
MOS_W = 44.9              # width and height
MOS_T = 11.1              # thickness
PIN_ROWS_FROM_BACK = (2.23, 4.77)   # header rows, distance from the back face
PIN_SPAN = 25.4           # 10 pins at 2.54 mm

# Dock plate
T = 5.5                   # plate thickness
SKIN = 1.3                # plastic left between magnet and Mosaico
FIT = 0.2                 # clearance around the Mosaico

# Magnets, mid left / mid right. The official battery base has its magnets
# centred at X = 18.92. The pocket is 0.62 mm further in so that a 5 mm wide
# magnet still leaves a 1.3 mm wall to the wire slot.
MAG_X = 18.3
MAG_SIZE = (5.2, 10.4)    # pocket in X and Z for a 10 x 5 mm magnet
MAG_T = 3.0               # magnet thickness; the pocket is T - SKIN deep

# M3 nut traps (front face, hidden under the Mosaico)
M3_CLEAR = 3.4
NUT_AF = 5.7              # across flats, M3 nut is 5.5
NUT_DEPTH = 2.7

# Guide lips above and below the Mosaico. They stay under 2.2 mm so the
# USB-C port and the buttons on the bottom edge remain free.
LIP_H = 1.8
LIP_T = 1.8
LIP_HALF_LEN = 14.0
USB_GAP = 0.0             # gap in the middle of the bottom lip for a USB-C plug (FDM)

# Ear with the 2x10 right-angle header (plugs into the right slot, H1)
EAR_HALF_Z = 15.0
EAR_CAV_HALF_Z = 13.5
EAR_X_IN = MOS_W / 2 + FIT          # 22.65, also the X stop for the Mosaico
EAR_CAV_X_OUT = 30.2
EAR_WALL = 1.4
EAR_TOP = 8.2             # ear height above the plate front face
EAR_ROOF = 1.4
EAR_CHAMFER = 0.0         # 45 degree chamfer under the ear roof, shortens the bridge (FDM)
SLOT_X_IN = 22.2          # wire slot starts just under the Mosaico edge
SLOT_X_THROUGH = 24.8     # through part ends before the shell side wall
POCKET_DEPTH = 4.0        # blind part of the slot, for the header tails
SLOT_BEVEL = None         # (X, Y) bevel on the inner edge of the wire slot. The bent
                          # tails of the header pass over it on the way in (FDM)

POGO_WINDOW = False       # optional slot over the 7 rear pads (future use)
POGO_Z = 15.3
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

    # --- ear block (outer)
    ear_x_out = EAR_CAV_X_OUT + EAR_WALL
    ear = box(EAR_X_IN, ear_x_out, front - EAR_TOP, 0, -EAR_HALF_Z, EAR_HALF_Z)
    ear = ear.edges("|Y").edges(">X").fillet(2.0)
    dock = dock.union(ear)

    # --- guide lips
    lip_z0 = MOS_W / 2 + FIT
    for s in (+1, -1):
        z0, z1 = sorted((s * lip_z0, s * (lip_z0 + LIP_T)))
        dock = dock.union(box(-LIP_HALF_LEN, LIP_HALF_LEN, front - LIP_H, front, z0, z1))
    if USB_GAP:
        dock = dock.cut(box(-USB_GAP / 2, USB_GAP / 2, front - LIP_H, front,
                            -lip_z0 - LIP_T, -lip_z0))

    # --- ear cavity for the header body (open towards the Mosaico)
    cavity = box(EAR_X_IN - 1.0, EAR_CAV_X_OUT,
                 front - (EAR_TOP - EAR_ROOF), front,
                 -EAR_CAV_HALF_Z, EAR_CAV_HALF_Z)
    if EAR_CHAMFER:
        cavity = (cavity.faces("<Y").edges("|X or >X").chamfer(EAR_CHAMFER))
    dock = dock.cut(cavity)
    # --- blind pocket for the header tails
    dock = dock.cut(box(SLOT_X_IN, EAR_CAV_X_OUT, front, front + POCKET_DEPTH,
                        -EAR_CAV_HALF_Z, EAR_CAV_HALF_Z))
    # --- through slot: wires drop into the shell here
    dock = dock.cut(box(SLOT_X_IN, SLOT_X_THROUGH, front, 0,
                        -EAR_CAV_HALF_Z, EAR_CAV_HALF_Z))
    if SLOT_BEVEL:
        bx, by = SLOT_BEVEL
        dock = dock.cut(cq.Workplane("XY").polyline([(SLOT_X_IN - bx, front), (SLOT_X_IN, front), (SLOT_X_IN, front + by)])
                        .close().extrude(2 * EAR_CAV_HALF_Z).translate((0, 0, -EAR_CAV_HALF_Z)))

    # --- magnet pockets, inserted from the back
    for s in (+1, -1):
        cx = s * MAG_X
        dock = dock.cut(box(cx - MAG_SIZE[0] / 2, cx + MAG_SIZE[0] / 2,
                            front + SKIN, 0,
                            -MAG_SIZE[1] / 2, MAG_SIZE[1] / 2))

    # --- M3 holes with nut traps on the front face
    for sx in (+1, -1):
        for sz in (+1, -1):
            cx, cz = sx * M3_PITCH, sz * M3_PITCH
            hole = (cq.Workplane("XZ").center(cx, cz).circle(M3_CLEAR / 2)
                    .extrude(-T).translate((0, front, 0)))
            nut = (cq.Workplane("XZ").center(cx, cz).polygon(6, NUT_AF / 0.866025)
                   .extrude(-NUT_DEPTH).translate((0, front, 0)))
            dock = dock.cut(hole).cut(nut)

    # --- reliefs for the 1 mm alignment tabs of the shell (back face)
    for sx in (+1, -1) if TAB_RELIEF else ():
        for sz in (+1, -1):
            x0, x1 = sorted((sx * TAB_X[0], sx * TAB_X[1]))
            z0, z1 = sorted((sz * TAB_Z[0], sz * TAB_Z[1]))
            dock = dock.cut(box(x0, x1, -TAB_DEPTH, 0, z0, z1))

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
