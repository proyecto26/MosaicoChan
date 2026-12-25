"""Checks the STL files in case/fdm against the parts they have to hold.

Works on the exported meshes with a second geometry library, so an error of the
CAD kernel in fdm_parts.py shows up here. It prints one line per check and ends
with an error if any of them fails.

The SCS0009 follows the Feetech drawing. The servo horn and the 2x10 header are
stand-ins with typical sizes: measure the real ones. The wires, how far PLA
bends and how the parts print are not covered.

Run:  python3 check_fdm.py [folder with the STL files]
Requires: numpy, trimesh, manifold3d (used with 2.5.5, 5.2.2 and 3.5.5)
"""
import hashlib
import os
import sys
from concurrent.futures import ThreadPoolExecutor
from importlib.metadata import version

import numpy as np
import trimesh
from manifold3d import Manifold, Mesh

FDM = sys.argv[1] if len(sys.argv) > 1 else os.path.normpath(
    os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "fdm"))
TOUCH = 0.05              # mm3 of overlap that still counts as touching (mesh noise)
SEAT = 16.46              # bracket height over the feet, from the servo and the horn stand-in
LAYER = 0.2

# name: file, turn about X from print position to assembly frame, lowest corner there
PARTS = {
    "dock": ("mosaico_dock_fdm", 90, (-27, -13.7, -27)),
    "shell": ("shell_mosaicochan_fdm", -90, (-27, 0, -27)),
    "feet": ("feet_SCS0009_fdm", 0, (-24, -23, 0)),
    "front": ("bracket_SCS0009_f_fdm", -90, (-24.74, -15.43, -3.59)),
    "back": ("bracket_SCS0009_b_fdm", 90, (-9.11, 6.35, -3.59)),
}
failed = []


def check(name, ok, detail):
    print("%-4s %s: %s" % ("ok" if ok else "FAIL", name, detail), flush=True)
    if not ok:
        failed.append(name)


def overlap(a, b):
    return (a ^ b).volume()


def box(x0, x1, y0, y1, z0, z1):
    return Manifold.cube([x1 - x0, y1 - y0, z1 - z0]).translate([x0, y0, z0])


def rod(axis, a, b, r, lo, hi):
    """Cylinder along an axis. a and b are its centre on the other two, in X, Y, Z order."""
    c = Manifold.cylinder(hi - lo, r, r, 96)
    if axis == "x":
        return c.rotate([0, 90, 0]).translate([lo, a, b])
    if axis == "y":
        return c.rotate([-90, 0, 0]).translate([a, lo, b])
    return c.translate([a, b, lo])


def join(parts):
    return sum(parts[1:], parts[0])


def load(name):
    file, turn, corner = PARTS[name]
    path = os.path.join(FDM, file + ".stl")
    mesh = trimesh.load(path)
    mesh.merge_vertices()
    flat = Manifold(Mesh(np.asarray(mesh.vertices, np.float32), np.asarray(mesh.faces, np.uint32)))
    check(name + " mesh", mesh.is_watertight and mesh.body_count == 1 and abs(mesh.bounds[0][2]) < 0.01,
          "closed %s, %d piece, sha256 %s" % (mesh.is_watertight, mesh.body_count,
                                              hashlib.sha256(open(path, "rb").read()).hexdigest()[:12]))
    # every separate area of a layer has to rest on the layer below
    air, z, below = [], LAYER / 2, None
    while z < mesh.bounds[1][2]:
        layer = flat.slice(z)
        for area in layer.decompose() if below is not None else ():
            if area.area() > 0.05 and (area ^ below).area() < 0.01:
                air.append(round(z, 1))
        below, z = layer, z + LAYER
    check(name + " layers", not air, "none starts in mid air" if not air else "in mid air at %s mm" % air)
    part = flat.rotate([turn, 0, 0])
    return part.translate([c - b for c, b in zip(corner, part.bounding_box()[:3])])


# ------------------------------------------------------- parts that are bought
def servo(e=0.0):
    """SCS0009, output up, case top at Z = 0. e grows the faces the bracket holds,
    which stands for holes that print e too small per side."""
    body = box(-6.05 - e, 6.05 + e, -5.91 - e, 17.29 + e, -21.45, 0)
    boss = rod("z", 0, 0, 6.05 + e, -0.01, 3.8) ^ box(-6.05 - e, 6.05 + e, -5.91 - e, 20, -1, 4)
    lobe = box(-3, 3, 0, 6.2, -0.01, 3.8) + rod("z", 0, 6.2, 3, -0.01, 3.8)
    ears = box(-5.5 - e, 5.5 + e, -10.55, 21.95, -4.65 - e, -3.05 + e)
    return join([body, boss, lobe, ears, rod("z", 0, 0, 1.975, 3.7, 7.0)])


def pan_servo(e=0.0):
    return servo(e).rotate([180, 0, 0]).mirror([0, 1, 0]).translate([-0.727, -4.727, -1.59])


def tilt_servo(e=0.0):
    return servo(e).rotate([0, 90, 0]).translate([14.42, -4.727, 28.108])


def horn():
    arms = [box(-10, 10, -1.9, 1.9, 0.6, 2.1), box(-1.9, 1.9, -10, 10, 0.6, 2.1)]
    arms += [rod("z", x, y, 1.9, 0.6, 2.1) for x, y in ((10, 0), (-10, 0), (0, 10), (0, -10))]
    body = rod("z", 0, 0, 2.85, 0, 5.2) + join(arms)
    return body - rod("z", 0, 0, 1.95, -1, 1.0) - rod("z", 0, 0, 1.95, 1.9, 9)


def header(tail):
    """2x10 right-angle header. tail: length past the plastic body."""
    rows, pins = ((-7.73, 26.8), (-10.27, 29.34)), [(i - 4.5) * 2.54 for i in range(10)]
    out = [box(22.75, 25.29, -11.54, -6.46, -12.7, 12.7)]
    for y, x in rows:
        for z in pins:
            out.append(box(16.75, 22.75, y - .32, y + .32, z - .32, z + .32))
            out.append(box(25.29, x + .32, y - .32, y + .32, z - .32, z + .32))
            out.append(box(x - .32, x + .32, y, -6.46 + tail, z - .32, z + .32))
    return join(out)


CORNERS = [(x, z) for x in (21.86, -21.86) for z in (21.86, -21.86)]
MOSAICO = box(-22.45, 22.45, -16.6, -5.5, -22.45, 22.45)
NUTS = join([Manifold.cylinder(2.4, 5.5 / 2 / .866025, 5.5 / 2 / .866025, 6).rotate([-90, 0, 0]).translate([x, -5.2, z])
             for x, z in CORNERS])
SCREWS = join([rod("y", x, z, 1.5, -5.0, 5.0) + rod("y", x, z, 2.75, 5.0, 8.0) for x, z in CORNERS])
DRIVER = join([rod("y", x, z, 2.75, 8.0, 45) for x, z in CORNERS])
MAGNETS = box(15.8, 20.8, -4.2, -1.2, -5, 5) + box(-20.8, -15.8, -4.2, -1.2, -5, 5)
USB_PLUG = box(-6.175, 6.175, -12.67, -6.17, -42.45, -22.45)     # largest plug the USB-C spec allows


def main():
    print(", ".join("%s %s" % (k, version(k)) for k in ("numpy", "trimesh", "manifold3d")))
    dock, shell, feet, front, back = (load(k) for k in PARTS)
    back = back.translate([0, 0.31, 0])                     # closed over the servo ears

    for name, thing in dict(Mosaico=MOSAICO, nuts=NUTS, screws=SCREWS, magnets=MAGNETS,
                            header=header(2.5), plug=USB_PLUG).items():
        v = overlap(thing, dock) + overlap(thing, shell)
        check("dock with the " + name, v < TOUCH, "overlap %.2f mm3" % v)

    # the two halves meet in the middle of the servos, so each one is checked on its side
    for e in (0.0, 0.05):
        servos = pan_servo(e) + tilt_servo(e)
        v = overlap(front, servos - box(-50, 50, 5, 50, -50, 50)) + overlap(back.translate([0, 0.04 + e, 0]), servos)
        check("servos, holes %.2f mm small per side" % e, v < TOUCH, "overlap %.2f mm3" % v)

    tilt_horn = horn().rotate([0, -90, 0]).translate([23.85, 17.5, 3.5])
    pan_horn = horn().translate([0, 0, 5.44])
    v = overlap(pan_horn, feet)
    check("horn in the feet", v < TOUCH, "overlap %.2f mm3" % v)
    pack = join([front, back, pan_servo(), tilt_servo()])
    # shell frame to bracket frame
    in_shell = pack.translate([0, 22.227, -24.608])
    tube = front.translate([0, 22.227, -24.608])
    v = overlap(tube, shell)
    check("pivot tube on its peg", v < TOUCH, "overlap %.2f mm3" % v)
    peg = overlap(shell, box(-23.42, -23.40, 15.9, 19.1, 1.9, 5.1)) / 0.02
    check("pivot peg 1.6 mm from the wall", peg > 6.9, "%.2f mm2, a full 3 mm circle is 7.07" % peg)
    v = max(overlap(DRIVER.translate([0, -17.5, -3.5]).rotate([-t, 0, 0]).translate([0, 17.5, 3.5]), in_shell)
            for t in (-5, 0, 20, 45))
    check("5.5 mm driver past the servos", v < TOUCH, "overlap %.2f mm3" % v)

    # header plugged into the Mosaico: down near the dock 7 to 8 mm to the left, to the right
    # over the edge of the wire slot, then down and flat along the plate. No turning needed.
    # Lifted at the end, the corners of the plastic body rub on the roof of the ear
    moving = header(2.5) + MOSAICO
    way = [(-7.65, -14), (-7.65, -2.5), (-6.85, -1.7), (-5.45, -1.7), (-4.5, -0.75), (-3.75, 0), (0, 0)]
    v = max(overlap(moving.translate([a[0] + (b[0] - a[0]) * k / 20, a[1] + (b[1] - a[1]) * k / 20, 0]), dock)
            for a, b in zip(way, way[1:]) for k in range(21))
    check("header and Mosaico into the ear", v < TOUCH, "overlap %.2f mm3 on the way" % v)

    # how far the side walls of the shell open to let the servos in, horn already in the shell
    half = [shell ^ box(-99, 0, -99, 99, -99, 99), (shell ^ box(0, 99, -99, 99, -99, 99)) + tilt_horn]

    def opening(part, wall, sign):
        lo, hi = 0.0, 8.0
        if overlap(part, wall) < TOUCH:
            return 0.0
        while hi - lo > 0.05:
            mid = (lo + hi) / 2
            lo, hi = (mid, hi) if overlap(part.translate([-sign * mid, 0, 0]), wall) > TOUCH else (lo, mid)
        return hi

    worst = max(sum(opening(in_shell.translate([0, -s, 0]), w, k) for w, k in zip(half, (-1, 1)))
                for s in (0.5, 1, 2, 3, 5, 8, 13, 20))
    check("shell opening for the servos", worst < 5.1, "%.1f mm in total" % worst)

    # movement
    place = [0.727, 4.727, SEAT]
    still = {"front bracket": front, "back bracket": back, "pan servo": pan_servo(),
             "tilt servo": tilt_servo() - box(18.3, 30, -20, 20, 0, 60)}       # the shaft sits in the horn
    still = {k: v.translate(place) for k, v in still.items()}
    axis = SEAT + 28.108
    head_parts = join([shell, dock, MOSAICO, SCREWS]).translate([0.727, -17.5, SEAT + 24.608 - axis])

    def head(t):
        return head_parts.rotate([-t, 0, 0]).translate([0, 0, axis])

    def tilt(t):
        return max(overlap(head(t), part) for part in list(still.values()) + [feet])

    with ThreadPoolExecutor(4) as pool:
        v = max(pool.map(tilt, range(-5, 46)))
        check("tilt from -5 to +45", v < TOUCH, "largest overlap %.2f mm3 in steps of 1 degree" % v)
        gap = head(40).min_gap(still["back bracket"], 3)
        check("gap at +40", gap > 1.0, "%.2f mm between the head and the back bracket" % gap)
        robot = {t: join([head(t)] + list(still.values())) for t in (-5, 0, 45)}
        v = max(pool.map(lambda a: overlap(robot[a[0]].rotate([0, 0, a[1]]), feet),
                         [(t, p) for t in robot for p in range(-180, 180, 5)]))
        check("pan all the way round", v < TOUCH, "largest overlap %.2f mm3 in steps of 5 degrees" % v)

    print("%d failed" % len(failed) if failed else "all passed")
    return bool(failed)


if __name__ == "__main__":
    sys.exit(main())
