"""Generate a SolveSpace pose next to Dock.slvs. Positive tilt raises the face."""
import argparse
from math import radians, sin, cos
from pathlib import Path

STACK = "../third_party/stack-chan/"
SEAT = 16.5  # bracket above the desk, an estimate until a servo and its horn are measured
HEAD = SEAT + 24.6  # centre of the shell and the dock
PIVOT = SEAT + 28.1  # tilt axis
# The assembly faces the default XY view. Y is up, Z points out of the screen.
PARTS = [
    ("feet", STACK + "feet_SCS0009.stl", (0, 0, 0), (0, 0, 0)),
    ("front-bracket", STACK + "bracket_SCS0009_f.stl", (.7, SEAT, -4.7), (24, 12, 0)),
    # 0.3 mm behind the front half, where it closes over the ears of the servos
    ("back-bracket", STACK + "bracket_SCS0009_b.stl", (.7, SEAT, -5), (34, 12, -14)),
    ("shell", "../shell_mosaicochan.stl", (.7, HEAD, 17.5), (12, 44, -58)),
    ("magnetic-dock", "Dock.slvs", (.7, HEAD, 17.5), (-14, 33, 26)),
    ("module", "Module.slvs", (.7, HEAD, 28.5), (-25, 35, 60)),
]

def pose(pan, tilt, exploded=False):
    result = bytearray(b"\xb1\xb2\xb3SolveSpaceREVa\n\n\n")
    def record(kind, **values):
        for key, value in values.items():
            result.extend(f"{kind}.{key.replace('_','.')}={value}\n".encode())
        result.extend(f"Add{kind}\n\n".encode())

    record("Group", h_v="00000001", type=5000, name="#references", scale=1, visible=0)
    for n in range(1, 4):
        record("Request", h_v=f"{n:08x}", type=100, group_v="00000001")
    for i, (name, path, xyz, offset) in enumerate(PARTS, start=2):
        record("Group", h_v=f"{i:08x}", order=i-1, type=5300, name=name,
               meshCombine=2, scale=1, visible=0, impFileRel=path)
        y_angle = radians(pan if i > 2 else 0)
        x_angle = radians(-tilt if i >= 5 else 0)
        x, y, z = xyz
        if exploded:
            x, y, z = [a+b for a, b in zip(xyz, offset)]
        # Tilt about the physical pivot first. Then rotate the upper assembly about the feet.
        if i >= 5:
            dy = y - PIVOT
            y, z = PIVOT + dy*cos(x_angle) - z*sin(x_angle), dy*sin(x_angle) + z*cos(x_angle)
        x, z = x*cos(y_angle) + z*sin(y_angle), z*cos(y_angle) - x*sin(y_angle)
        a = (x_angle - (radians(90) if path.endswith(".stl") else 0))/2
        b = y_angle/2
        q = (cos(b)*cos(a), cos(b)*sin(a), sin(b)*cos(a), -sin(b)*sin(a))
        for j, v in enumerate((x,y,z,*q)):
            record("Param", h_v_=f"{0x80000000+(i<<16)+j:08x}", val=f"{v:.16f}")
    return bytes(result)

if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--pan", type=float, default=0)
    p.add_argument("--tilt", type=float, default=0)
    p.add_argument("--exploded", action="store_true")
    p.add_argument("--output", type=Path, help="New .slvs filename next to this script")
    args = p.parse_args()
    if not (-180 <= args.pan <= 180 and -5 <= args.tilt <= 45):
        p.error("Use a pan of -180 to 180 degrees and tilt of -5 to 45 degrees.")
    if args.exploded and (args.pan or args.tilt):
        p.error("Use the exploded view at the neutral pose.")
    label = "Exploded" if args.exploded else f"Pan{args.pan:g}_Tilt{args.tilt:g}"
    filename = args.output or Path(label + ".slvs")
    if filename.parent != Path(".") or filename.suffix.lower() != ".slvs":
        p.error("Choose a .slvs filename without a directory so the relative links resolve.")
    dest = Path(__file__).with_name(filename.name)
    try:
        with dest.open("xb") as f:
            f.write(pose(args.pan, args.tilt, args.exploded))
    except FileExistsError:
        p.error("That file already exists. Use --output to choose a new filename.")
    print(dest)
