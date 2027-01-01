"""MosaicoChan parts for FDM (filament) printers.

Builds case/fdm/ from the dock source and the STEP files in the repo. The
originals were ordered in MJF nylon, which prints without supports. On a
filament printer they have rounded corners, rims and bosses that start in mid
air. These versions keep the same mating geometry and remove those overhangs.

  STEP files: assembly frame, same as the originals.
  STL files:  already turned to their print position, flat on Z = 0.

The FDM dock and the FDM shell are a pair. The four 1 mm alignment tabs of the
stock shell are gone, so do not mix them with the MJF dock or shell.

Run:  python3 fdm_parts.py [dock feet bracket shell]
Requires: cadquery >= 2.4, and matplotlib for the font of the lettering. Set
MOSAICO_FONT to the path of a bold .ttf file to use another font.
"""
import math
import os
import struct
import sys
from collections import Counter

import cadquery as cq
from OCP.BRepPrimAPI import BRepPrimAPI_MakePrism
from OCP.gp import gp_Vec

import mosaico_dock as md

HERE = os.path.dirname(os.path.abspath(__file__))
CASE = os.path.normpath(os.path.join(HERE, ".."))
STACK = os.path.join(CASE, "third_party", "stack-chan")
OUT = os.path.join(CASE, "fdm")

# ----------------------------------------------------------------- parameters
FIT = 0.3                 # gap between the Mosaico and the ear (0.2 in the MJF dock)
RAIL_W = 4.1              # rails for the screw heads of the Mosaico (4.0 in the MJF dock)
M3_TAP = 2.8              # hole the M3 screws cut their thread in (2.6 in the MJF dock, holes print small)
MAG_SIZE = (3.3, 5.3)     # pocket for a standing magnet of 10 x 5 x 3 mm
SKIN = 0.6                # plastic in front of it, 3 layers over a gap of 3.3 mm (0.8 in the MJF dock)
M3_CLEAR = 3.4            # M3 clearance holes in the shell lugs (3.0 in stock)
LABEL = "mosaico-chan"
LABEL_LEN = 43.0          # length of the lettering along the side wall
LABEL_Y = 5.0             # centre of the lettering, distance from the front
LABEL_DEPTH = 0.5
RIB_T = 2.0               # thickness of the rib under the pivot tube
EAR_FIT = 0.15            # added per side to the slots for the servo ears (0.04 in stock)
BOSS_R = 6.25             # half holes around the servo boss (6.08 in stock, the boss is 6.05)
M2_CLEAR = 2.4            # hole for the M2 screw of the tilt servo (2.0 in stock)
PEG_LEN = 1.7             # full diameter part of the shell pivot peg (1.0 in stock)


def box(x0, x1, y0, y1, z0, z1):
    return cq.Workplane("XY").box(x1 - x0, y1 - y0, z1 - z0, centered=False).translate((x0, y0, z0))


def prism(face, vec):
    """Extrude a planar face along any vector, also an oblique one."""
    return cq.Workplane(obj=cq.Shape.cast(BRepPrimAPI_MakePrism(face.wrapped, gp_Vec(*vec)).Shape()))


def planar(solid, axis, sign, pos, tol=0.02):
    """Planar faces with normal sign*axis located at pos on that axis."""
    k = "XYZ".index(axis)
    out = []
    for f in solid.Faces():
        if f.geomType() != "PLANE":
            continue
        n = f.normalAt().toTuple()
        if n[k] * sign > 0.999 and abs(f.Center().toTuple()[k] - pos) < tol:
            out.append(f)
    return out


def volume(wp):
    return sum(s.Volume() for s in wp.solids().vals())


def add(part, extra):
    """Union that stops if material went missing. A failed boolean can return
    a valid solid without the new piece."""
    new, shared = volume(extra.cut(part)), volume(extra.intersect(part))
    assert abs(new + shared - volume(extra)) < 0.05, "cannot tell what the union adds"
    expected = volume(part) + new
    out = part.union(extra)
    assert abs(volume(out) - expected) < 0.05, "union lost %.2f mm3" % (expected - volume(out))
    return out


def one(wp):
    """Clean the result and check that it is a single valid solid."""
    solids = wp.clean().solids().vals()
    assert len(solids) == 1, "expected 1 solid, got %d" % len(solids)
    assert solids[0].isValid()
    return cq.Workplane(obj=solids[0])


# ----------------------------------------------------------------------- dock
def dock():
    """The same dock with other numbers. They go back afterwards, for whoever uses mosaico_dock next."""
    other = dict(FIT=FIT, EAR_X_IN=md.MOS_W / 2 + FIT, RAIL_W=RAIL_W, M3_TAP=M3_TAP, MAG_SIZE=MAG_SIZE, SKIN=SKIN,
                 TAB_RELIEF=False, EAR_CHAMFER=1.2, BAY_CHAMFER=2.0)
    before = {k: getattr(md, k) for k in other}
    try:
        vars(md).update(other)
        return one(md.build())
    finally:
        vars(md).update(before)


# ----------------------------------------------------------------------- feet
def feet():
    """The 1 mm bottom fillet becomes a 45 degree chamfer around it."""
    part = cq.importers.importStep(os.path.join(STACK, "feet_SCS0009.step"))
    c = 2 - math.sqrt(2)                       # tangent to a 1 mm radius
    for x0, x1 in ((-24, -1), (1, 24)):
        pad = box(x0, x1, -23, 14, 0, 1).edges("|Z").fillet(2).faces("<Z").edges().chamfer(c)
        part = add(part, pad.cut(cq.Workplane("XY").circle(2.9).extrude(1)))
    return one(part)


# -------------------------------------------------------------------- brackets
def bracket(which):
    """Fill the outer wall out to the level of its bosses, so it lies flat.

    The dovetail groove on the back half stays open up to the top edge: the
    battery box or a sensor carrier slides into it from above.
    """
    solids = cq.importers.importStep(os.path.join(STACK, "bracket_SCS0009.step")).solids().vals()
    front = min(solids, key=lambda s: s.BoundingBox().ymin)
    s = front if which == "f" else [x for x in solids if x is not front][0]
    bb = s.BoundingBox()
    part = cq.Workplane(obj=s)
    bed, sign = (bb.ymin, -1) if which == "f" else (bb.ymax, +1)
    groove = (cq.Workplane("XY").polyline([(-3.3, 14.3), (3.3, 14.3), (3.3, 14.87), (2.09, 17), (-2.09, 17), (-3.3, 14.87)])
              .close().extrude(12).translate((0, 0, 26.2)))
    wall = [f for f in s.Faces() if f.geomType() == "PLANE" and f.normalAt().y * sign > 0.999
            and 2.3 < (bed - f.Center().y) * sign < 3.0 and f.Area() > 10]
    assert len(wall) == 1
    level, x0 = wall[0].Center().y, wall[0].BoundingBox().xmin
    fill = prism(wall[0], (0, bed - level, 0))
    # the face runs 0.01 mm past the corner boss: without this it leaves a loose fin
    fill = fill.cut(box(13.3, 20, -20, 20, 20.05, 40))
    # close the V grooves between the wall and the bosses
    ya, yb = sorted((bed, level - 0.3 * sign))
    fill = fill.union(box(-8.9, 7.4, ya, yb, 5.0, 8.3))
    fill = fill.union(box(4.7 if which == "f" else x0, 7.8, ya, yb, 20.0, 36.16))
    part = add(part, fill.cut(groove) if which == "b" else fill)
    if which == "f":
        # rib and 45 degree flanks under the horizontal pivot tube
        y, z = -4.727, 28.108
        q = 2.70 / math.sqrt(2)                # flanks start just inside the tube (radius 2.78)
        h = RIB_T / 2
        tip = y - 2 * q + h                    # where the flanks meet the rib
        rib = (cq.Workplane("YZ").polyline([
            (y, z - q), (y - q, z - q), (tip, z - h), (bed, z - h),
            (bed, z + h), (tip, z + h), (y - q, z + q), (y, z + q)]).close()
            .extrude(24.4 - 8.5).translate((-24.4, 0, 0)))
        bore = cq.Workplane("YZ").center(y, z).circle(1.78).extrude(2.0).translate((-24.74, 0, 0))
        part = add(part, rib.cut(bore))

    # room for the servos: holes print a little small, and the stock slots and
    # half holes leave under 0.05 mm per side
    e = EAR_FIT
    y0, y1 = (bed - 1, -10.7) if which == "f" else (12.3, bed + 1)
    part = part.cut(box(-6.27 - e, 4.81 + e, y0, y1, 1.42 - e, 3.10 + e))       # pan servo ear
    part = part.cut(box(9.73 - e, 11.41 + e, y0, y1, 22.57 - e, 33.65 + e))     # tilt servo ear
    if which == "f":
        part = part.cut(cq.Workplane("XY").center(-0.727, -4.727).circle(BOSS_R).extrude(2.0).translate((0, 0, -3.65)))
        part = part.cut(cq.Workplane("YZ").center(-4.727, 28.108).circle(BOSS_R).extrude(2.0).translate((14.48, 0, 0)))
    return one(part)


# ----------------------------------------------------------------------- shell
def shell():
    src = cq.importers.importStep(os.path.join(CASE, "shell_mosaicochan.step"))
    s = src.solids().vals()[0]
    part = src

    # 45 degree wedges under the bosses inside the side walls. Outlines are
    # (z, y) with y up when printing: the lower edge of each boss, 0.03 mm inside it
    def arc(z, y, rad, a0, a1, n=12):
        return [(z + rad * math.cos(math.radians(a0 + (a1 - a0) * i / n)),
                 y + rad * math.sin(math.radians(a0 + (a1 - a0) * i / n))) for i in range(n + 1)]

    accessory = arc(15.25, 17.5, 3.77, 180, 360)
    wedges = [                                 # side, x of the boss face, top, lower edge
        (-1, 19.90, 17.5, accessory),
        (+1, 19.90, 17.5, accessory),
        (+1, 21.553, 17.5, arc(-6.5, 17.5, 4.10, 180, 268) + [(-0.6, 13.22)]),
        (+1, 21.553, 17.5, [(7.6, 13.22), (13.5, 13.48), (15.25, 13.76)]),
        (+1, 21.553, 13.5, [(-0.65, 7.35), (1.0, 7.35)]),
        (+1, 21.553, 13.5, [(6.0, 7.35), (7.65, 7.35)]),
        (+1, 23.253, 7.5, arc(3.5, 7.5, 4.10, 180, 360)),
    ]
    # the servo horn drops into the cross-shaped pocket, keep its path open down to
    # the floor at 23.25, and the round accessory hole next to it
    horn = box(10, 23.5, 15.0, 20.0, -9.0, 17.8).union(box(10, 23.5, 0.0, 30.0, 1.0, 6.0))
    hole = cq.Workplane("YZ").center(17.5, 15.25).circle(2.45).extrude(60).translate((-30, 0, 0))
    for side_x, face_x, top, low in wedges:
        run = 25.05 - face_x + 0.3             # ends 0.3 mm inside the side wall
        outline = low + [(low[-1][0], top + run + 1), (low[0][0], top + run + 1)]
        pts = [cq.Vector(side_x * (face_x + 0.03), y, z) for z, y in outline]
        face = cq.Face.makeFromWires(cq.Wire.makePolygon(pts, close=True))
        wedge = prism(face, (side_x * run, -run, 0)).cut(box(-40, 40, top, 60, -40, 40))
        part = add(part, wedge.cut(horn).cut(hole))

    # lugs flush with the front rim, then remove the 1 mm alignment tabs
    for f in planar(s, "Y", -1, 0.8):
        part = add(part, prism(f, (0, -0.8, 0)))
    part = part.cut(box(-40, 40, -5, 0, -40, 40))
    for sx in (+1, -1):
        for sz in (+1, -1):
            part = part.cut(cq.Workplane("XZ").center(sx * 21.86, sz * 21.86)
                            .circle(M3_CLEAR / 2).extrude(-5.2))

    # longer pivot peg on the left wall, and clearance for the M2 screw on the right.
    # The stock peg has 1 mm of full diameter and a 1 mm rounded tip. The new one
    # ends at the same depth, so the walls do not have to open further for it. The
    # stock peg goes out with a square of wall: unions with its curved faces fail
    wall = planar(s, "X", +1, -25.05)[0].Center().x
    part = part.cut(box(wall - 0.8, -22.5, 15.2, 19.8, 1.2, 5.8))
    full = wall + PEG_LEN
    peg = (cq.Workplane("XY").polyline([(wall - 0.4, 0), (wall - 0.4, 1.5), (full, 1.5), (wall + 2, 0.9), (wall + 2, 0)]).close()
           .revolve(360, (0, 0, 0), (1, 0, 0)).translate((0, 17.5, 3.5)))
    peg = peg.union(box(wall - 0.8, wall, 15.2, 19.8, 1.2, 5.8))
    part = add(part, peg)
    part = part.cut(cq.Workplane("YZ").center(17.5, 3.5).circle(M2_CLEAR / 2).extrude(10).translate((20, 0, 0)))

    # bold lettering: strokes wider than a 0.4 mm nozzle line
    # (cut a clean pocket first: filling the old letters directly leaves a
    # face that does not mesh)
    part = part.cut(box(26.3, 28.0, 0.8, 7.4, -21.9, 21.9))
    part = add(part, box(26.3, 27.0, 0.8, 7.4, -21.9, 21.9))
    font = os.environ.get("MOSAICO_FONT")
    if not font:
        import matplotlib
        font = os.path.join(matplotlib.get_data_path(), "fonts", "ttf", "DejaVuSans-Bold.ttf")
    side = cq.Plane(origin=(27.0, LABEL_Y, 0), xDir=(0, 0, 1), normal=(1, 0, 0))
    size = 5.0
    width = cq.Workplane(side).text(LABEL, size, 1, fontPath=font).val().BoundingBox().zlen
    label = cq.Workplane(side).text(LABEL, size * LABEL_LEN / width, -LABEL_DEPTH, fontPath=font)
    return one(part.cut(label))


def write_stl(solid, path, tol=0.01, angle=0.1):
    """Binary STL with welded points. Stops if the mesh is not closed."""
    points, triangles = solid.tessellate(tol, angle)
    points = [tuple(round(c, 3) + 0.0 for c in p.toTuple()) for p in points]
    faces = [tuple(points[i] for i in t) for t in triangles]
    faces = [f for f in faces if len(set(f)) == 3]
    edges = Counter()
    for f in faces:
        for i in range(3):
            edges[(f[i], f[(i + 1) % 3])] += 1
    bad = [e for e, n in edges.items() if edges[(e[1], e[0])] != n]
    assert not bad, "%s: %d open edges, first %s" % (path, len(bad), bad[0])
    with open(path, "wb") as out:
        out.write(b"MosaicoChan FDM part, millimetres".ljust(80) + struct.pack("<I", len(faces)))
        for a, b, c in faces:
            u, v = [b[i] - a[i] for i in range(3)], [c[i] - a[i] for i in range(3)]
            n = (u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0])
            k = math.sqrt(sum(x * x for x in n)) or 1.0
            out.write(struct.pack("<12fH", *(x / k for x in n), *a, *b, *c, 0))


PARTS = {                 # name: (builder, direction that points up when printing)
    "dock": [("mosaico_dock_fdm", dock, "-Y")],
    "feet": [("feet_SCS0009_fdm", feet, "+Z")],
    "bracket": [("bracket_SCS0009_f_fdm", lambda: bracket("f"), "+Y"),
                ("bracket_SCS0009_b_fdm", lambda: bracket("b"), "-Y")],
    "shell": [("shell_mosaicochan_fdm", shell, "+Y")],
}
TURN = {"+Z": 0, "+Y": 90, "-Y": -90}                     # rotation about X


if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    for key in sys.argv[1:] or PARTS:
        for name, build, up in PARTS[key]:
            part = build()
            cq.exporters.export(part, os.path.join(OUT, name + ".step"))
            flat = part.rotate((0, 0, 0), (1, 0, 0), TURN[up])
            bb = flat.val().BoundingBox()
            flat = flat.translate((-bb.center.x, -bb.center.y, -bb.zmin))
            write_stl(flat.val(), os.path.join(OUT, name + ".stl"))
            print("%s: %.2f x %.2f x %.2f mm, volume %.2f cm3" % (
                name, bb.xlen, bb.ylen, bb.zlen, part.val().Volume() / 1000), flush=True)
