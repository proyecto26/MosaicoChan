"""Estimate of the pull between the dock magnets and the magnets of the ESP-Mosaico.

Each magnet is modelled as two charged pole faces. There is no steel and no other
magnet nearby in the model, so use the numbers to compare layouts, not as the
force you will measure.

Seen on the bench: four loose 10 x 5 x 3 mm blocks on the back of a Mosaico end up
standing on their small face in the corners, 3 mm sideways and 5 mm up and down.
BENCH is where each one stood, read from a photo with a fitted camera, +-0.3 mm.
Laid flat across the corners they were pushed off.

Not known: which way the poles point. Two answers explain that pose, so every
layout is calculated for both:
  sideways   the magnets of the Mosaico point left or right, and the blocks are
             magnetised through their 3 mm, which is the usual way
  outwards   they point out of the back, and the blocks are magnetised along
             their 10 mm

Assumed: the Mosaico carries 4 x 4 x 4 mm N52 magnets (Br 1.45 T, the size its
official back cover holds) behind COVER mm of plastic, as that cover has, and the
blocks are N35 (Br 1.20 T), the usual grade when none is given.

Run:  python3 magnet_pull.py                      tables
      python3 magnet_pull.py --figure FILE.png    how the blocks sit
Requires: numpy, cadquery, and matplotlib for the drawing
"""
import sys

import numpy as np

import mosaico_dock as md

MU0 = 4e-7 * np.pi
INNER = (19.4, 19.5)      # magnets of the Mosaico, from its centre
COVER = 0.4               # plastic over them, as in the official back cover
N35, N52 = 1.20, 1.45
BENCH = [(-19.87, 19.70), (19.15, 19.70), (19.43, -19.06), (-20.43, -19.58)]      # seen from the front
X, Y, Z = 0, 1, 2         # Y points from the Mosaico into the dock
SIDEWAYS, OUTWARDS = 0, 1

# name, size along X, Y and Z, centre of the corner block, plastic of the dock over it, turn about Y,
# remanence, and the side it is magnetised along if the poles of the Mosaico are sideways or outwards
# The magnet of the Mosaico draws each block against two walls of its pocket, outwards and towards mid height.
def standing(size, pocket):
    return size, (md.MAG_X + (pocket[0] - size[0]) / 2, md.MAG_Z - (pocket[1] - size[2]) / 2)


DOCK = ("v0.5  standing in the plate", *standing((3, 10, 5), md.MAG_SIZE), md.SKIN, 0, N35, (X, Y))
PRINT = ("v0.5  filament dock, 0.6 mm of plastic", *standing((3, 10, 5), (3.3, 5.3)), 0.6, 0, N35, (X, Y))
LAYOUTS = [
    ("loose block standing on the back of the Mosaico", (3, 10, 5), INNER, 0.05, 0, N35, (X, Y)),
    DOCK,
    PRINT,
    ("v0.5  the same with a block of 9.7 x 4.4 x 2.5", *standing((2.5, 9.7, 4.4), (3.3, 5.3)), 0.6, 0, N35, (X, Y)),
    ("v0.4  lying across the corner", (10, 3, 5), (17.84, 18.97), 1.0, -45, N35, (Y, X)),
    ("v0.3  lying across, further in", (10, 3, 5), (16.5, 17.5), 1.3, -45, N35, (Y, X)),
    ("official battery base, 4 x 4 x 10 N52", (4, 10, 4), (19.23, 19.23), 0.65, 0, N52, (X, Y)),
]


def magnet(size, centre, axis, br, turn=0.0, step=0.4):
    """Points of both pole faces and the pole strength of each. turn: degrees about Y."""
    sides = [i for i in range(3) if i != axis]
    a, b = (g.ravel() for g in np.meshgrid(*(((np.arange(n) + .5) / n - .5) * size[i]
                                             for i in sides for n in [max(4, round(size[i] / step))])))
    points, poles = [], []
    for s in (1, -1):
        p = np.zeros((a.size, 3))
        p[:, sides[0]], p[:, sides[1]], p[:, axis] = a, b, s * size[axis] / 2
        points.append(p)
        poles.append(np.full(a.size, s * br / MU0 * size[sides[0]] * size[sides[1]] / a.size * 1e-6))
    p, c, s = np.vstack(points), np.cos(np.radians(turn)), np.sin(np.radians(turn))
    return np.c_[p[:, 0] * c - p[:, 2] * s, p[:, 1], p[:, 0] * s + p[:, 2] * c] + centre, np.concatenate(poles)


def force(on, by):
    """Newtons on the first magnet."""
    d = (on[0][:, None] - by[0][None]) * 1e-3
    return MU0 / (4 * np.pi) * ((on[1][:, None] * by[1])[..., None] * d / (d ** 2).sum(-1, keepdims=True) ** 1.5).sum((0, 1))


def corner(layout, poles, left=0.0, sx=1, sz=1):
    """Force on the magnet of the Mosaico in one corner: (to the right, towards the dock, up).

    The block is the way round that pulls with the module in place. left: how far the module still has to go.
    """
    _, size, (cx, cz), skin, turn, br, axes = layout
    block = magnet(size, (sx * cx, skin + size[1] / 2, sz * cz), axes[poles], br, turn * sx * sz)

    def cube(shift):
        return magnet((4, 4, 4), (sx * INNER[0] - shift, -COVER - 2, sz * INNER[1]), (X, Y)[poles], N52)
    way = 1 if force(cube(0), block)[1] > 0 else -1
    return way * force(cube(left), block)


def table():
    print("Pull on one corner of the Mosaico in newtons, and how hard it is drawn aside. The module weighs 0.31 N.")
    print("%-50s %18s %18s" % ("poles of the Mosaico:", "sideways", "outwards"))
    for layout in LAYOUTS:
        f = [corner(layout, p) for p in (SIDEWAYS, OUTWARDS)]
        print("%-50s %18s %18s" % (layout[0], *("%.1f, %.1f aside" % (v[1], np.hypot(v[0], v[2])) for v in f)))
    print()
    print("v0.5, all four corners, while the module slides in from the left: towards the dock / towards its place")
    for left in (0, 1, 2, 3, 4, 6, 8):
        f = [sum(corner(DOCK, p, left, sx, sz) for sx in (1, -1) for sz in (1, -1)) for p in (SIDEWAYS, OUTWARDS)]
        print("%-50s %18s %18s" % ("%d mm to go" % left, *("%+.1f / %+.1f" % (v[1], v[0]) for v in f)))


def figure(path):
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    from matplotlib.patches import Circle, FancyBboxPatch, Rectangle

    INK, SOFT, BLUE, AMBER = "#14211b", "#52625a", "#5b8fd6", "#f2a33a"
    fig, (a, b, c) = plt.subplots(1, 3, figsize=(15, 6.4), dpi=110)
    corners = [(sx, sz) for sx in (1, -1) for sz in (1, -1)]

    def module(ax, blocks):
        for sx, sz in corners:
            ax.add_patch(Rectangle((sx * INNER[0] - 2, sz * INNER[1] - 2), 4, 4, fc=AMBER, ec="#8a5200", lw=1))
            ax.add_patch(Circle((sx * md.HEAD_X, sz * md.HEAD_Z), 1.55, fc="#c9d0cd", ec=INK, lw=1))
        for x, z in blocks:
            ax.add_patch(Rectangle((x - 1.5, z - 2.5), 3, 5, fc=BLUE, ec="#1f4f96", lw=1.2, alpha=.85))
        ax.set_xlim(-29, 29)
        ax.set_ylim(-29, 29)

    a.set_title("On the bench", fontsize=14, fontweight="bold", loc="left", color=INK)
    a.add_patch(Rectangle((-22.45, -22.45), 44.9, 44.9, fc="#f5f7f6", ec=INK, lw=1.4))
    module(a, BENCH)
    a.text(0, 0, "where four loose blocks\nstood on the back of\na real ESP-Mosaico", ha="center", va="center", fontsize=12, color=SOFT)

    b.set_title("Dock v0.5, from the front", fontsize=14, fontweight="bold", loc="left", color=INK)
    b.add_patch(FancyBboxPatch((-22, -22), 44, 44, boxstyle="round,pad=5", fc="#dfe7e3", ec=INK, lw=1.4))
    b.add_patch(Rectangle((md.WINDOW_X[0], -13.5), md.WINDOW_X[1] - md.WINDOW_X[0], 27, fc="white", ec=SOFT, lw=1))
    for sx, sz in corners:
        x0, x1 = max(sx * md.HEAD_X - md.SLIDE - md.RAIL_W / 2, -27), sx * md.HEAD_X + md.RAIL_W / 2
        b.add_patch(Rectangle((x0, sz * md.HEAD_Z - md.RAIL_W / 2), x1 - x0, md.RAIL_W, fc="white", ec=SOFT, lw=1))
        b.add_patch(Circle((sx * md.M3_PITCH, sz * md.M3_PITCH), 1.5, fc="none", ec=INK, lw=1.6))
    b.add_patch(Rectangle((-22.45, -22.45), 44.9, 44.9, fc="none", ec="#7a8a83", lw=1, ls="--"))
    module(b, [(sx * md.MAG_X, sz * md.MAG_Z) for sx, sz in corners])
    b.text(-2, 1.5, "%.1f to %.1f N" % tuple(corner(DOCK, p)[1] for p in (SIDEWAYS, OUTWARDS)), ha="center", fontsize=25, fontweight="bold", color="#17694a")
    b.text(-2, -4.5, "towards the dock, per corner\n(estimate)", ha="center", fontsize=11, color=SOFT)

    c.set_title("Cut through a corner, from above", fontsize=14, fontweight="bold", loc="left", color=INK)
    for x, y, w, h, colour, edge in (
            (8, -6, 14.45, 6, "#f5f7f6", INK), (INNER[0] - 2, -COVER - 4, 4, 4, AMBER, "#8a5200"), (8, 0, 19, md.T, "#cfdad5", INK),
            (md.MAG_X - 1.6, md.SKIN, 3.2, md.T - md.SKIN, "white", SOFT), (md.MAG_X - 1.5, md.SKIN, 3, 10, BLUE, "#1f4f96"),
            (15.7, md.T, 11.3, 5, "#aebbb5", INK)):
        c.add_patch(Rectangle((x, y), w, h, fc=colour, ec=edge, lw=1.2))
    for y, text in ((-4.6, "ESP-Mosaico"), (4.6, "dock, %g mm" % md.T), (md.T + 2.4, "shell")):
        c.text(8.6, y, text, fontsize=12, color=INK, va="center")
    for text, tip, at in (("%g mm of plastic" % md.SKIN, (md.MAG_X - 1, md.SKIN / 2), (8.6, 1.9)), ("block, 10 mm", (md.MAG_X + 1.2, 6), (21.2, 6.3))):
        c.annotate(text, tip, at, fontsize=10.5, color=SOFT, arrowprops=dict(arrowstyle="-", color=SOFT))
    c.set_xlim(7, 29.5)
    c.set_ylim(17, -7)

    for ax in (a, b, c):
        ax.set_aspect("equal")
        ax.axis("off")
    fig.text(.5, .035, "Amber: the magnets inside the ESP-Mosaico. Blue: the 10 x 5 x 3 mm blocks. Grey dots: the screw heads on its back. "
             "Rings: the M3 screws of the shell.\nThe two numbers are for the two pole directions that explain how the blocks stood. "
             "The module weighs 0.31 N.", ha="center", fontsize=10.5, color=SOFT)
    fig.subplots_adjust(left=.01, right=.99, top=.93, bottom=.12, wspace=.03)
    fig.savefig(path, facecolor="white")
    print("wrote", path)


if __name__ == "__main__":
    if "--figure" in sys.argv:
        figure(sys.argv[sys.argv.index("--figure") + 1])
    else:
        table()
