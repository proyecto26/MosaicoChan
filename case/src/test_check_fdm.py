"""Checks the checks: spoils one part at a time and sees that check_fdm.py notices.

Each line of CASES is a mistake that a change of the CAD could make. The first ones
went through an earlier version of check_fdm.py.

Run:  python3 test_check_fdm.py
Requires: the same as check_fdm.py
"""
import contextlib
import io
import sys
from concurrent.futures import ThreadPoolExecutor

import check_fdm as c
from check_fdm import FRONT, box, rod

X, Z = c.CORNERS[3]                     # the corner at the bottom left
PX, PZ = -c.BLOCK[0], -c.BLOCK[1]

# what is wrong, the part, how to spoil it, the check that has to fail
CASES = [
    ("window for the wires closed at the back", "dock", lambda p: p + box(17, 24.8, -6, 0, -13.5, 13.5), "way of the four wires"),
    ("one M3 hole of 3.4 mm", "dock", lambda p: p - rod("y", X, Z, 1.7, -8.5, 0), "M3 thread"),
    ("bay 31.3 mm wide", "dock", lambda p: p - box(-15.65, 15.65, FRONT + 2.6, 0, -22, 22), "magnet pockets to bay"),
    ("ear on the other side", "dock", lambda p: p.mirror([1, 0, 0]), "ear on the right"),
    ("hole of the tilt screw closed", "shell", lambda p: p + box(24.3, 25.5, 15, 20, 1, 6), "M2 screw of the tilt servo"),
    ("hole of the pan screw closed", "feet", lambda p: p + box(-2, 2, -2, 2, 4.2, 5), "M2 screw of the pan servo"),
    ("one pocket 1 mm to the side", "dock",
     lambda p: p + box(PX - 1.7, PX + 1.7, -10, 0, PZ - 2.7, PZ + 2.7) - box(PX - 2.6, PX + .6, -10.2, 0, PZ - 2.6, PZ + 2.6),
     "standing block"),
    ("one pocket half as deep", "dock", lambda p: p + box(PX - 1.7, PX + 1.7, -10.4, -5, PZ - 2.7, PZ + 2.7), "four rear pockets"),
    ("hole in the skin of one corner", "dock", lambda p: p - rod("y", PX, PZ, .5, FRONT - 1, -9), "mm skin"),
    ("rail 0.6 mm wider in one corner", "dock", lambda p: p - box(-27, -16, FRONT, FRONT + 1.6, -17.7, -13), "magnet pockets to rails"),
    ("ear 1 mm less deep", "dock", lambda p: p + box(22.7, 30.6, FRONT - 6.9, FRONT - 5.8, -13.5, 13.5), "header"),
    ("lug gone behind one block", "shell", lambda p: p - box(PX - 4, PX + 4, -1, 6, PZ - 4, PZ + 4), "lug of the shell"),
    ("slot of a servo ear 0.5 mm narrower", "front", lambda p: p + box(-6.5, 5, -15, -10.7, 2.6, 3.3), "servos, holes 0.00"),
    ("back bracket 0.4 mm thicker", "back", lambda p: p + p.translate([0, .4, 0]), "gap at +40"),
    ("shell that touches the bracket at +40", "shell", lambda p: p + box(-6, 6, 14, 24, -25.5, -24), "tilt from -5"),
]


def run(name, s, part, pool):
    """The checks that look at this part. Returns the ones that failed."""
    c.failed.clear()
    with contextlib.redirect_stdout(io.StringIO()):
        if part in ("dock", "shell"):
            c.check_dock(name, s["dock"], s["shell"], *c.DOCKS[name])
        if part in ("shell", "feet", "front", "back"):
            c.check_neck(name, s, 0.0)
        if part != "dock":
            c.check_motion(name, s, pool)
    return list(c.failed)


def main():
    missed = 0
    with contextlib.redirect_stdout(io.StringIO()):
        both = c.sets()
    with ThreadPoolExecutor(4) as pool:
        for name, s in both.items():
            good = [f for part in ("dock", "shell") for f in run(name, s, part, pool)]
            if good:
                raise SystemExit("Run check_fdm.py first, the parts of the %s set do not pass: %s" % (name, good))
            for what, part, spoil, expected in CASES:
                found = run(name, {**s, part: spoil(s[part])}, part, pool)
                hit = [f for f in found if expected in f]
                missed += not hit
                print("%-4s %s, %s: %s" % ("ok" if hit else "FAIL", name, what, hit[0] if hit else "nobody noticed, only %s" % found), flush=True)
    print("%d mistakes went through" % missed if missed else "all noticed")
    return bool(missed)


if __name__ == "__main__":
    sys.exit(main())
