"""Checks the STL files of both print sets against the parts they have to hold.

The filament set is case/fdm, the nylon set the files in case/ and
case/third_party/stack-chan. Works on the exported meshes with a second geometry
library, so an error of the CAD kernel shows up here. It prints one line per check
and ends with an error if any of them fails. test_check_fdm.py spoils the parts on
purpose, to check the checks.

The SCS0009 follows the Feetech drawing. The servo horns and the 2x10 header are
stand-ins with typical or largest sizes: measure the real ones. The height of the
neck comes from neck.py. Only a dock with its ear on the right is covered, the one
that mosaico_dock.py makes by default. How the wires bend, how far the material
bends and how the parts print are not.

Run:  python3 check_fdm.py [folder with the STL files of the filament set]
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

import neck

CASE = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
FDM = sys.argv[1] if len(sys.argv) > 1 else os.path.join(CASE, "fdm")
STACK = "third_party/stack-chan/"
TOUCH = 0.05              # mm3 of overlap that still counts as touching (mesh noise)
LAYER = 0.2

# name: filament file, nylon file, turn about X from print position to assembly frame, lowest corner there
PARTS = {
    "dock": ("mosaico_dock_fdm", "mosaico_dock", 90, (-27, -19.2, -27)),
    "shell": ("shell_mosaicochan_fdm", "shell_mosaicochan", -90, (-27, 0, -27)),
    "feet": ("feet_SCS0009_fdm", STACK + "feet_SCS0009", 0, (-24, -23, 0)),
    "front": ("bracket_SCS0009_f_fdm", STACK + "bracket_SCS0009_f", -90, (-24.74, -15.43, -3.59)),
    "back": ("bracket_SCS0009_b_fdm", STACK + "bracket_SCS0009_b", 90, (-9.11, 6.35, -3.59)),
}
SHUT = np.array([0, 0.31, 0])           # the back half of the bracket closes this far back, over the ears of the servos
failed = []


def check(name, ok, detail):
    print("%-4s %s: %s" % ("ok" if ok else "FAIL", name, detail), flush=True)
    if not ok:
        failed.append(name)


def overlap(a, b):
    return (a ^ b).volume()


def room(fits, most, step=0.05):
    """How far something goes before it no longer fits. It stops looking at most."""
    far = 0.0
    while far < most and fits(far + step):
        far += step
    return far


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


def read(path):
    mesh = trimesh.load(path)
    mesh.merge_vertices()
    return mesh, Manifold(Mesh(np.asarray(mesh.vertices, np.float32), np.asarray(mesh.faces, np.uint32)))


def put(flat, name):
    """From the print position to the assembly frame."""
    turn, corner = PARTS[name][2:]
    part = flat.rotate([turn, 0, 0])
    b = part.bounding_box()
    return part.translate([c - lowest for c, lowest in zip(corner, b)])


def load(name):
    """A part of the filament set."""
    path = os.path.join(FDM, PARTS[name][0] + ".stl")
    mesh, flat = read(path)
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
    return put(flat, name)


def nylon(name):
    """A part of the nylon set. Its files are in the assembly frame already."""
    mesh, part = read(os.path.join(CASE, PARTS[name][1] + ".stl"))
    check("MJF " + name + " mesh", mesh.is_watertight and not part.is_empty(), "closed %s" % mesh.is_watertight)
    return part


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


def tilt_horn():
    """In the shell, on the floor of its pocket."""
    return horn().rotate([0, -90, 0]).translate([23.85, 17.5, 3.5])


# Keep these nominal hardware dimensions independent of the CAD generators.
FRONT = -11.0             # front face of the dock, where the back of the Mosaico rests
INNER = (19.4, 19.5)      # corner magnets of the Mosaico, 4 x 4 mm, read from a photo
BLOCK = (18.0, 20.3)      # where the dock puts its blocks
HEAD = (18.72, 15.04)     # screws of the Mosaico, from the official back cover
CORNERS = [(x, z) for x in (21.86, -21.86) for z in (21.86, -21.86)]


def four(place):
    return [(sx * place[0], sz * place[1]) for sx in (1, -1) for sz in (1, -1)]


def header(tail, joint=0.0):
    """2x10 right-angle header. tail: length past the plastic body. joint: radius of a soldered tail."""
    rows, pins = ((FRONT - 2.23, 26.8), (FRONT - 4.77, 29.34)), [(i - 4.5) * 2.54 for i in range(10)]
    out = [box(22.75, 25.29, FRONT - 6.04, FRONT - 0.96, -12.7, 12.7)]
    for y, x in rows:
        for z in pins:
            out.append(box(16.75, 22.75, y - .32, y + .32, z - .32, z + .32))
            out.append(box(25.29, x + .32, y - .32, y + .32, z - .32, z + .32))
            out.append(box(x - .32, x + .32, y, FRONT - 0.96 + tail, z - .32, z + .32))
            if joint:
                out.append(rod("y", x, z, joint, FRONT - 0.96, FRONT - 0.66 + tail))
    return join(out)


def mosaico():
    """Body and the four screw heads on its back, as large as the seats of the official cover."""
    return join([box(-22.45, 22.45, FRONT - 11.1, FRONT, -22.45, 22.45)]
                + [rod("y", x, z, 1.75, FRONT - 0.01, FRONT + 1.2) for x, z in four(HEAD)])


def blocks(width, height, y0, y1):
    return join([box(x - width / 2, x + width / 2, y0, y1, z - height / 2, z + height / 2) for x, z in four(BLOCK)])


MOSAICO = mosaico()
MAGNETS = blocks(3, 5, FRONT + 0.8, FRONT + 10.8)         # as deep as they can be, in the MJF dock
# M3 x 10 from inside the shell, 2.98 mm at most. They cut their thread in the dock, so
# there only the core has to pass (minor diameter 2.46) and the rest is what holds.
SCREW = [rod("y", x, z, 1.49, -5.0, 5.0) + rod("y", x, z, 2.75, 5.0, 8.0) for x, z in CORNERS]
SCREWS = join(SCREW)
CORES = join([rod("y", x, z, 1.23, -5.0, 5.0) for x, z in CORNERS])
DRIVER = join([rod("y", x, z, 2.75, 8.0, 45) for x, z in CORNERS])
# The four wires, 1.7 mm with their insulation: from behind the solder joint of their pin to the
# window, and through it out of the back. Pins 2, 4 and 20 are in the row next to the back.
WIRES = join([rod("x", FRONT + 3.8, z, .85, 21, x + .9) + rod("y", 21.85, z, .85, FRONT + 2.95, 8)
              for x, z in ((26.8, -11.43), (26.8, -8.89), (29.34, 8.89), (26.8, 11.43))])
USB_PLUG = box(-6.175, 6.175, FRONT - 7.17, FRONT - 0.67, -42.45, -22.45)     # largest plug the USB-C spec allows


def check_dock(name, dock, shell, width, height, skin, tap):
    ear = dock.bounding_box()
    if not (ear[0] > -27.1 and ear[3] > 30):
        return check(name + " ear on the right", False, "the rest of the checks need it there, with SIDE = +1")
    joined = header(3.2, 0.9)       # with solder or heat-shrink tube 1.8 mm wide on every tail
    for what, thing in dict(Mosaico=MOSAICO, magnets=MAGNETS, header=joined, plug=USB_PLUG).items():
        v = overlap(thing, dock) + overlap(thing, shell)
        check(name + " dock with the " + what, v < TOUCH, "overlap %.2f mm3" % v)
    v = overlap(WIRES, dock) + overlap(WIRES, shell) + overlap(WIRES, joined)
    check(name + " way of the four wires out of the back", v < TOUCH, "overlap %.2f mm3 with wires of 1.7 mm" % v)
    v = overlap(CORES, dock) + overlap(SCREWS, shell)
    check(name + " dock with the screws", v < TOUCH, "overlap %.2f mm3 outside the thread" % v)
    # The whole way in from the back, including the print allowance of the pocket.
    v = overlap(dock, blocks(width - .002, height - .002, FRONT + skin, 0))
    check(name + " four rear pockets", v < TOUCH, "obstruction %.4f mm3" % v)
    missing = (blocks(width, height, FRONT, FRONT + skin) - dock).volume()
    check(name + " %.1f mm skin" % skin, missing < TOUCH, "missing %.4f mm3" % missing)

    # The empty spaces that are really in the mesh, between the skin and the reliefs for the shell.
    holes = (box(-27, 27, FRONT + skin + .1, -1.3, -27, 27) - dock).decompose()

    def hole(x, y, z):
        """The one that has this point in it."""
        spot = box(x - .1, x + .1, y - .1, y + .1, z - .1, z + .1)
        found = [k for k, h in enumerate(holes) if overlap(h, spot) > .004]
        return found[0] if found else None

    pockets = [hole(x, -5, z) for x, z in four(BLOCK)]
    if None in pockets:
        return check(name + " pockets", False, "%d of 4 not found" % pockets.count(None))
    sizes, faces = [], []
    for (x, z), k in zip(four(BLOCK), pockets):
        x0, _, z0, x1, _, z1 = holes[k].bounding_box()
        sizes.append(max(abs(x1 - x0 - width), abs(z1 - z0 - height)))
        # how much of the block faces the magnet of the Mosaico
        centre = (abs(x0 + x1) / 2, abs(z0 + z1) / 2)
        face = [max(0, min(c + h, i + 2) - max(c - h, i - 2)) for c, h, i in zip(centre, (1.5, 2.5), INNER)]
        faces.append(face[0] * face[1])
    check(name + " standing block over each magnet of the Mosaico", max(sizes) < .01 and min(faces) > 7,
          "pockets %.2f x %.2f within %.3f, at least %.1f of 15 mm2 facing" % (width, height, max(sizes), min(faces)))

    def wall(others):
        """The thinnest plastic between a pocket and another space."""
        return min(0.0 if k in (None, p) else holes[p].min_gap(holes[k], 4) for p, k in zip(pockets, others))

    for label, others, least in (("M3 holes", [hole(x, -5, z) for x, z in CORNERS], 0.8),
                                 ("rails", [hole(x, FRONT + skin + .3, z) for x, z in four(HEAD)], 0.5),
                                 ("bay", [hole(0, -5, 0)] * 4, 1.0)):
        gap = wall(others)
        check(name + " magnet pockets to " + label, gap >= least, "%.3f mm at the thinnest, at least %.1f" % (gap, least))
    v = (overlap(MAGNETS, shell) + overlap(MAGNETS, SCREWS) + overlap(MAGNETS, dock)
         + overlap(CORES, dock) + overlap(dock, shell))
    check(name + " magnets, shell and hardware", v < TOUCH, "overlap %.4f mm3" % v)
    # The lug of the shell behind each block keeps it in, without glue.
    behind = min((blocks(3, 5, FRONT + skin + 10, 3) ^ shell ^ box(x - 5, x + 5, -5, 9, z - 5, z + 5)).volume() for x, z in four(BLOCK))
    check(name + " lug of the shell behind each block", behind > 5, "%.1f mm3 in the way of the block" % behind)
    # Length of thread each screw has in the plate, from the plastic it displaces.
    grip = min(overlap(screw, dock) for screw in SCREW) / (np.pi * (1.49**2 - (tap / 2)**2))
    check(name + " M3 thread in the plate", grip >= 3.5, "%.2f mm for the worst screw, in a %.1f mm hole" % (grip, tap))

    # Header already in the Mosaico: straight onto the plate 8 mm to the left, then flat to the
    # right, past its place until it stops at the ear.
    moving, fixed = joined + MOSAICO, dock + MAGNETS
    stop = room(lambda d: overlap(MOSAICO.translate([d, 0, 0]), dock) < TOUCH, 1, .01)
    way = [(-8, -12), (-8, 0), (0, 0), (stop, 0)]
    v = max(overlap(moving.translate([a[0] + (b[0] - a[0]) * k / 48, a[1] + (b[1] - a[1]) * k / 48, 0]), fixed)
            for a, b in zip(way, way[1:]) for k in range(49))
    check(name + " Mosaico with its soldered header onto the plate", v < TOUCH and stop < .4,
          "overlap %.3f mm3 on the way, and it stops %.2f mm past its place" % (v, stop))
    body = header(0) ^ box(22.7, 25.3, -20, 0, -13, 13)
    roof = room(lambda d: overlap(body.translate([0, -d, 0]), dock) < TOUCH, 5)
    floor = room(lambda d: overlap(header(3.2 + d), dock) < TOUCH, 10)
    check(name + " room around the header", roof > .4 and 2.5 < floor < 10,
          "%.2f mm in front of its body, %.2f behind 3.2 mm tails for solder and wires" % (roof, floor))
    # Another Mosaico on the left or on top.
    for label, thing in (("a second Mosaico on the left", MOSAICO.translate([-44.9, 0, 0])),
                         ("a second Mosaico on top", MOSAICO.translate([0, 0, 44.9]))):
        v = overlap(thing, dock) + overlap(thing, shell)
        check(name + " with " + label, v < TOUCH, "overlap %.2f mm3" % v)


def check_neck(name, s, slots):
    """Servos in the brackets, horns in the feet and the shell. slots: how much smaller than drawn the holes may print."""
    shell, feet, front, back = s["shell"], s["feet"], s["front"], s["back"].translate(SHUT)
    # the two halves meet in the middle of the servos, so each one is checked on its side
    for e in (0.0, 0.05):
        servos = pan_servo(e) + tilt_servo(e)
        v = overlap(front, servos - box(-50, 50, 5, 50, -50, 50)) + overlap(back.translate([0, 0.04 + e, 0]), servos)
        label = "%s servos, holes %.2f mm small per side" % (name, e)
        if e <= slots:
            check(label, v < TOUCH, "overlap %.2f mm3" % v)
        else:
            print("note %s: overlap %.2f mm3, file the slots of the ears if they print small" % (label, v), flush=True)
    v = overlap(horn().translate([0, 0, 5.44]), feet)
    check(name + " horn in the feet", v < TOUCH, "overlap %.2f mm3" % v)
    v, more = overlap(tilt_horn(), shell), overlap(tilt_horn().translate([.1, 0, 0]), shell)
    check(name + " horn in the shell", v < TOUCH < more, "overlap %.2f mm3, %.2f when it goes 0.1 mm deeper" % (v, more))
    # an M2 screw with its head, from outside into the shaft of each servo
    for label, part, screw in (("tilt", shell, rod("x", 17.5, 3.5, .97, 21.6, 30) + rod("x", 17.5, 3.5, 2, 25.55, 30)),
                               ("pan", feet, rod("z", 0, 0, .97, -3, 8.3) + rod("z", 0, 0, 2, -3, 3.8))):
        v = overlap(screw, part)
        check(name + " M2 screw of the " + label + " servo", v < TOUCH, "overlap %.3f mm3" % v)

    # shell frame to bracket frame
    parts = join([front, back, pan_servo(), tilt_servo()]).translate([0, 22.227, -24.608])
    v = overlap(front.translate([0, 22.227, -24.608]), shell)
    check(name + " pivot tube on its peg", v < TOUCH, "overlap %.2f mm3" % v)
    v = max(overlap(DRIVER.translate([0, -17.5, -3.5]).rotate([-t, 0, 0]).translate([0, 17.5, 3.5]), parts)
            for t in (-5, 0, 20, 45))
    check(name + " 5.5 mm driver past the servos", v < TOUCH, "overlap %.2f mm3" % v)

    # how far the side walls of the shell open to let the servos in, horn already in the shell
    half = [shell ^ box(-99, 0, -99, 99, -99, 99), (shell ^ box(0, 99, -99, 99, -99, 99)) + tilt_horn()]

    def opening(part, wall, sign):
        lo, hi = 0.0, 8.0
        if overlap(part, wall) < TOUCH:
            return 0.0
        while hi - lo > 0.05:
            mid = (lo + hi) / 2
            lo, hi = (mid, hi) if overlap(part.translate([-sign * mid, 0, 0]), wall) > TOUCH else (lo, mid)
        return hi

    worst = max(sum(opening(parts.translate([0, -d, 0]), w, k) for w, k in zip(half, (-1, 1)))
                for d in (0.5, 1, 2, 3, 5, 8, 13, 20))
    check(name + " shell opening for the servos", worst < 5.1, "%.1f mm in total" % worst)


def check_motion(name, s, pool):
    feet, back = s["feet"], s["back"].translate(SHUT)
    still = [s["front"], back, pan_servo(), tilt_servo() - box(18.3, 30, -20, 20, 0, 60)]      # the shaft sits in the horn
    still = [part.translate([0.727, 4.727, neck.SEAT]) for part in still]
    axis = neck.SEAT + 28.108
    parts = join([s["shell"], s["dock"], MOSAICO, SCREWS, MAGNETS, header(3.2, 0.9)]).translate([0.727, -17.5, neck.SEAT + 24.608 - axis])

    def head(t):
        return parts.rotate([-t, 0, 0]).translate([0, 0, axis])

    def tilt(t):
        return max(overlap(head(t), part) for part in still + [feet])

    v = max(pool.map(tilt, range(-5, 46)))
    check(name + " tilt from -5 to +45", v < TOUCH, "largest overlap %.2f mm3 in steps of 1 degree" % v)
    gap = head(40).min_gap(still[1], 3)
    check(name + " gap at +40", gap > 1.0, "%.2f mm from the head to the back bracket" % gap)
    robot = {t: join([head(t)] + still) for t in (-5, 0, 45)}
    v = max(pool.map(lambda a: overlap(robot[a[0]].rotate([0, 0, a[1]]), feet),
                     [(t, p) for t in robot for p in range(-180, 180, 5)]))
    check(name + " pan all the way round", v < TOUCH, "largest overlap %.2f mm3 in steps of 5 degrees" % v)


def sets():
    """Both print sets."""
    return {"FDM": {k: load(k) for k in PARTS}, "MJF": {k: nylon(k) for k in PARTS}}


# width and height of the magnet pockets, plastic in front of them, M3 hole
DOCKS = {"FDM": (3.3, 5.3, 0.6, 2.8), "MJF": (3.2, 5.2, 0.8, 2.6)}


def main():
    print(", ".join("%s %s" % (k, version(k)) for k in ("numpy", "trimesh", "manifold3d")))
    print("neck with %.2f mm between the feet and the brackets, an estimate until somebody measures it" % neck.GAP)
    both = sets()
    peg = overlap(both["FDM"]["shell"], box(-23.42, -23.40, 15.9, 19.1, 1.9, 5.1)) / 0.02
    check("FDM pivot peg 1.6 mm from the wall", peg > 6.9, "%.2f mm2, a full 3 mm circle is 7.07" % peg)
    with ThreadPoolExecutor(4) as pool:
        for name, s in both.items():
            check_dock(name, s["dock"], s["shell"], *DOCKS[name])
            check_neck(name, s, 0.05 if name == "FDM" else 0.0)
            check_motion(name, s, pool)

    print("%d failed" % len(failed) if failed else "all passed")
    return bool(failed)


if __name__ == "__main__":
    sys.exit(main())
