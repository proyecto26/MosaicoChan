"""Write case/solvespace/Dock.slvs, the native SolveSpace version of the dock.

Takes every size from mosaico_dock.py and writes one sketch and one extrusion per
feature. The sketches have no freedom left: what is on the right carries the
dimensions, what is on the left or below mirrors it, and depths that matter are
measured from the front. So the plastic in front of the magnets is one dimension,
and so is the width of the four pockets.

SolveSpace has X to the right, Y up and Z towards the viewer. The back of the dock
is Z = 0. The bevel around the front is left out, it is only for looks.

The file is written without entities and surfaces. SolveSpace adds them when it
regenerates the file, which this script asks its command line tool to do.

Only the dock that mosaico_dock.py makes by default is covered, with its ear on the
right and without the window for the rear pads.

Run:  python3 slvs_dock.py [path of solvespace-cli] [output file]
Requires: cadquery (through mosaico_dock.py) and solvespace-cli 3.x
"""
import math
import subprocess
import sys
from pathlib import Path

import mosaico_dock as md

OUT = Path(__file__).resolve().parents[1] / "solvespace" / "Dock.slvs"
XY, YZ, ZX = (1, 0, 0, 0), (.5, .5, .5, .5), (.5, -.5, -.5, -.5)      # u, v: X, Y / Y, Z / Z, X
ORIGIN, ACROSS, UP = "00010001", "00020000", "00030000"               # origin, planes X = 0 and Y = 0
# numbers SolveSpace gives to its constraints and to the copies an extrusion makes
SAME, DISTANCE, TO_PLANE, TO_FACE, IN_PLANE, ON_FACE = 20, 30, 31, 33, 41, 43
MIRROR_X, MIRROR_Y, LEVEL, UPRIGHT, DIAMETER, TANGENT, SAME_RADIUS = 61, 62, 80, 81, 90, 123, 130
FAR, NEAR = 1001, 1002


def sign(d):
    return (d > 1e-9) - (d < -1e-9)


class Native:
    def __init__(self):
        self.groups, self.params, self.requests, self.constraints = [], [], [], []
        self.plane = None
        self.group("#references", 5000)
        for r in (1, 2, 3):
            self.request(100, plane=None)
        for r, q in zip((1, 2, 3), (XY, YZ, ZX)):
            for i in range(3):
                self.param(r, 0x10 + i, 0)
            for i in range(4):
                self.param(r, 0x20 + i, q[i])

    # ------------------------------------------------------------- records
    def record(self, to, kind, values):
        to.append("".join("%s.%s=%s\n" % (kind, k, v) for k, v in values if v is not None) + "Add%s\n\n" % kind)

    def group(self, name, kind, remap=(), **more):
        self.g = len(self.groups) + 1
        seeds = "{\n" + "".join("    %d %s %d\n" % (i + 1, *m) for i, m in enumerate(remap)) + "}"
        self.record(self.groups, "Group", [("h.v", "%08x" % self.g), ("type", kind), ("order", self.g - 1), ("name", name)]
                    + [(k.replace("_", "."), v) for k, v in more.items()]
                    + [("visible", int(kind == 5100)), ("scale", 1), ("remap", seeds)])

    def request(self, kind, plane, construction=0):
        r = len(self.requests) + 1
        self.record(self.requests, "Request", [("h.v", "%08x" % r), ("type", kind), ("workplane.v", plane),
                                               ("group.v", "%08x" % self.g), ("construction", construction)])
        return r

    def param(self, owner, index, value):
        self.record(self.params, "Param", [("h.v.", "%08x" % ((owner << 16) + index)), ("val", "%.20f" % value)])

    def rule(self, kind, value=None, other=0, **where):
        self.record(self.constraints, "Constraint", [
            ("h.v", "%08x" % (len(self.constraints) + 1)), ("type", kind), ("group.v", "%08x" % self.g), ("workplane.v", self.plane),
            ("valA", None if value is None else "%.20f" % value), *((k + ".v", v) for k, v in where.items()),
            ("other", other), ("other2", 0), ("reference", 0), *([("disp.offset.x", 2), ("disp.offset.y", 2)] if value is not None else [])])

    # ------------------------------------------------------------- sketches
    def datums(self, face, depths):
        """Points on the Z axis: one on a face, the others this far behind it."""
        self.plane = None
        self.group("depth-datums", 5000)
        made = []
        for z in (md.T, *(md.T - d for d in depths)):
            r = self.request(101, plane=None, construction=1)
            for i, v in enumerate((0, 0, z)):
                self.param(r, 0x10 + i, v)
            made.append("%04x0000" % r)
            for plane in (ACROSS, UP):
                self.rule(IN_PLANE, ptA=made[-1], entityA=plane)
        self.rule(ON_FACE, ptA=made[0], entityA=face)
        for point, d in zip(made[1:], depths):
            self.rule(DISTANCE, d, ptA=made[0], ptB=point)
        return made

    def sketch(self, name, origin=ORIGIN):
        self.group(name, 5001, subtype=6000, predef_q_w=1, predef_origin_v=origin)
        self.plane = "%08x" % (0x80000000 + (self.g << 16))

    def shape(self, kind, places):
        r = self.request(kind, self.plane)
        for k, p in enumerate(places):
            for i in (0, 1):
                self.param(r, 0x10 + 3 * k + i, p[i])
        return r

    def outline(self, corners, centred="", mirror=None):
        """Closed outline, counterclockwise if it has arcs. A corner is (u, v) or (u, v, radius).

        centred: "v" keeps side 1 centred up and down, "uv" also side 0 left and right.
        mirror: (kind, sides) ties every corner to the one of another outline.
        Returns for each side its start, its end, its handle and its length.
        """
        n, reach = len(corners), []
        for i, (u, v, *r) in enumerate(corners):            # where the arc of each corner starts and ends
            r = r[0] if r else 0
            reach.append([(u + r * sign(t[0] - u), v + r * sign(t[1] - v)) for t in (corners[i - 1], corners[(i + 1) % n])] + [r])
        self.sides, arcs, chain = [], [], []
        for i in range(n):
            p, (q, onward, r) = reach[i][1], reach[(i + 1) % n]
            side = self.shape(200, (p, q))
            start, end, whole = ("%04x%04x" % (side, k) for k in (1, 2, 0))
            self.sides.append((start, end, whole, math.dist(p, q)))
            chain.append((start, end))
            if mirror:
                self.rule(mirror[0], ptA=mirror[1][i][0], ptB=start)
            elif i == 1 and "v" in centred:
                self.rule(MIRROR_Y, ptA=start, ptB=end)
            elif i == 0 and "u" in centred:
                self.rule(MIRROR_X, ptA=start, ptB=end)
            elif not (sign(p[0] - q[0]) and sign(p[1] - q[1])):
                self.rule(UPRIGHT if sign(p[1] - q[1]) else LEVEL, entityA=whole)
            if r:
                centre = [a + b - c for a, b, c in zip(q, onward, corners[(i + 1) % n])]
                arc = self.shape(500, (centre, q, onward))
                arcs.append(("%04x0000" % arc, i, (i + 1) % n))
                chain.append(("%04x0002" % arc, "%04x0003" % arc))
        for i, link in enumerate(chain):
            self.rule(SAME, ptA=chain[i - 1][1], ptB=link[0])
        for arc, before, after in arcs:                     # smooth, and all with the same radius
            self.rule(TANGENT, entityA=arc, entityB=self.sides[before][2])
            self.rule(TANGENT, other=1, entityA=arc, entityB=self.sides[after][2])
            if arc != arcs[0][0]:
                self.rule(SAME_RADIUS, entityA=arcs[0][0], entityB=arc)
        if arcs:
            self.rule(DIAMETER, 2 * max(c[2] for c in reach), entityA=arcs[0][0])
        self.anchor = self.sides[0][0]
        return self.sides

    def rectangle(self, u0, u1, v0, v1, **more):
        return self.outline([(u0, v0), (u1, v0), (u1, v1), (u0, v1)], **more)

    def lengths(self, *sides):
        for i in sides:
            self.rule(DISTANCE, self.sides[i][3], ptA=self.sides[i][0], ptB=self.sides[i][1])

    def place(self, point, u=None, v=None):
        for plane, value in ((ACROSS, u), (UP, v)):
            if value is not None:
                self.rule(TO_PLANE, value, ptA=point, entityA=plane)

    # ------------------------------------------------------------- solids
    def extrude(self, name, depth, cut=True, front=None, left=0):
        """Its depth is a dimension. With front: what it leaves up to the front is, or it goes right up to it."""
        s, (near, far, face) = self.g, ("%08x" % (0x80000000 + ((self.g + 1) << 16) + i) for i in (1, 2, 3))
        self.plane = None
        self.group(name, 5100, ((self.anchor, NEAR), (self.anchor, FAR), ("00000000", FAR)), opA_v="%08x" % s, subtype=7000,
                   meshCombine=int(cut), color="00b4cb31", predef_entityB_v="%08x" % (0x80000000 + (s << 16)))
        for i, v in enumerate((0, 0, depth / 2)):           # one sided: SolveSpace goes twice this far
            self.param(0x8000 + self.g, i, v)
        if not front:
            self.rule(DISTANCE, depth, ptA=near, ptB=far)
        elif left:
            self.rule(TO_FACE, left, ptA=front, entityA=face)
        else:
            self.rule(ON_FACE, ptA=front, entityA=face)
        return face

    def text(self):
        return ("\xb1\xb2\xb3SolveSpaceREVa\n\n\n" + "".join(self.groups + self.params + self.requests + self.constraints)).encode("latin1")


def build():
    if md.SIDE != 1 or md.POGO_WINDOW:
        raise SystemExit("This script only draws the dock with SIDE = +1 and POGO_WINDOW = False.")
    f, half = Native(), md.SHELL_W / 2

    f.sketch("plate-outline")
    s = f.outline([(u * half, v * half, md.SHELL_R) for u, v in ((-1, -1), (1, -1), (1, 1), (-1, 1))], centred="uv")
    f.rule(DISTANCE, md.SHELL_W, ptA=s[1][0], ptB=s[3][1])
    f.rule(DISTANCE, md.SHELL_W, ptA=s[0][0], ptB=s[2][1])
    face = f.extrude("plate", md.T, cut=False)
    front, rail_floor, tail_floor = f.datums(face, (md.RAIL_DEPTH, md.POCKET_DEPTH))

    out = md.EAR_CAV_X_OUT + md.EAR_WALL
    f.sketch("ear-outline")
    s = f.outline([(md.EAR_X_IN, -md.EAR_HALF_Z), (out, -md.EAR_HALF_Z, 2), (out, md.EAR_HALF_Z, 2), (md.EAR_X_IN, md.EAR_HALF_Z)], centred="v")
    f.lengths(3)
    f.place(s[3][0], u=md.EAR_X_IN)
    f.place(s[1][0], u=out)
    f.extrude("ear", md.T + md.EAR_TOP, cut=False, front=front, left=-md.EAR_TOP)

    def slot(name, origin, u0, u1):                         # the three spaces of the header
        f.sketch(name, origin)
        s = f.rectangle(u0, u1, -md.EAR_CAV_HALF_Z, md.EAR_CAV_HALF_Z, centred="v")
        f.lengths(3)
        f.place(s[0][0], u=u0)
        f.place(s[1][0], u=u1)

    slot("header-outline", front, md.EAR_X_IN - 1, md.EAR_CAV_X_OUT)
    f.extrude("header-room", md.EAR_TOP - md.EAR_ROOF)
    slot("tails-outline", tail_floor, md.WINDOW_X[0], md.EAR_CAV_X_OUT)
    f.extrude("tail-room", md.POCKET_DEPTH, front=front)
    slot("window-outline", ORIGIN, *md.WINDOW_X)
    f.extrude("wire-window", md.T, front=front)

    f.sketch("bay-outline")
    f.rectangle(-md.BAY[0] / 2, md.BAY[0] / 2, -md.BAY[1] / 2, md.BAY[1] / 2, centred="uv")
    f.lengths(0, 1)
    f.extrude("cell-bay", md.T - md.BAY_WALL, front=front, left=md.BAY_WALL)

    f.sketch("rails-outline", rail_floor)
    v0, v1 = md.HEAD_Z - md.RAIL_W / 2, md.HEAD_Z + md.RAIL_W / 2
    u0, u1 = md.HEAD_X - md.SLIDE - md.RAIL_W / 2, md.HEAD_X + md.RAIL_W / 2
    right = f.rectangle(u0, u1, v0, v1)
    f.lengths(0, 1)
    f.place(right[1][0], u1, v0)
    f.rectangle(u0, u1, -v0, -v1, mirror=(MIRROR_Y, right))
    u0, u1 = -half - .5, -md.HEAD_X + md.RAIL_W / 2         # these run out of the plate
    left = f.rectangle(u0, u1, v0, v1)
    f.place(left[0][0], u=u0)
    f.place(left[1][0], u=u1)
    f.rule(LEVEL, ptA=right[0][0], ptB=left[1][0])
    f.rule(LEVEL, ptA=right[3][0], ptB=left[2][0])
    f.rectangle(u0, u1, -v0, -v1, mirror=(MIRROR_Y, left))
    f.extrude("screw-head-rails", md.RAIL_DEPTH, front=front)

    def mirrored(first, corners):                           # the same outline in the other three corners
        f.outline([(-u, v) for u, v in corners], mirror=(MIRROR_X, first))
        below = f.outline([(u, -v) for u, v in corners], mirror=(MIRROR_Y, first))
        f.outline([(-u, -v) for u, v in corners], mirror=(MIRROR_X, below))

    f.sketch("pockets-outline")
    u0, v0 = md.MAG_X - md.MAG_SIZE[0] / 2, md.MAG_Z - md.MAG_SIZE[1] / 2
    u1, v1 = u0 + md.MAG_SIZE[0], v0 + md.MAG_SIZE[1]
    s = f.rectangle(u0, u1, v0, v1)
    f.lengths(0, 1)
    f.place(s[0][0], u0, v0)
    mirrored(s, [(u0, v0), (u1, v0), (u1, v1), (u0, v1)])
    f.extrude("magnet-pockets", md.T - md.SKIN, front=front, left=md.SKIN)

    f.sketch("M3-outline")
    holes = {}
    for u, v in ((1, 1), (-1, 1), (1, -1), (-1, -1)):
        c = f.shape(400, ((u * md.M3_PITCH, v * md.M3_PITCH),))
        f.param(c, 0x40, md.M3_TAP / 2)
        holes[u, v] = "%04x0001" % c
        if (u, v) == (1, 1):
            first = "%04x0000" % c
            f.rule(DIAMETER, md.M3_TAP, entityA=first)
            f.place(holes[1, 1], md.M3_PITCH, md.M3_PITCH)
        else:
            f.rule(SAME_RADIUS, entityA=first, entityB="%04x0000" % c)
            f.rule(MIRROR_X if u < 0 else MIRROR_Y, ptA=holes[1, v if u < 0 else 1], ptB=holes[u, v])
    f.anchor = holes[1, 1]
    f.extrude("M3-threads", md.M3_DEPTH)

    f.sketch("shell-tabs-outline")
    a, b, end = md.TAB_IN, md.TAB_IN - md.TAB_CORNER, half + .5
    ell = [(md.TAB_X, a), (b, a), (a, b), (a, md.TAB_Z), (end, md.TAB_Z), (end, end), (md.TAB_X, end)]
    s = f.outline(ell)
    f.place(s[0][0], md.TAB_X, a)
    f.place(s[1][0], u=b)
    f.place(s[2][0], a, b)
    f.place(s[3][0], v=md.TAB_Z)
    f.place(s[5][0], end, end)
    mirrored(s, ell)
    f.extrude("shell-tabs", md.TAB_DEPTH)
    return f.text()


if __name__ == "__main__":
    cli = sys.argv[1] if len(sys.argv) > 1 else "solvespace-cli"
    out = Path(sys.argv[2]) if len(sys.argv) > 2 else OUT
    out.write_bytes(build())
    done = subprocess.run([cli, "regenerate", str(out)], capture_output=True, text=True)
    print((done.stdout + done.stderr).strip() or "regenerated", out)
    sys.exit(done.returncode)
