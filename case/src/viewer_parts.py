"""Refresh or check the 3D parts embedded in docs/index.html.

The page shows the printed parts of case/fdm in their place on the robot, plus
the servo and the horn drawn in check_fdm.py. Screws, magnets, the header and the
Mosaico are drawn by the page itself, at the height of the neck that this script
writes beside the parts (neck.py).

Run:  python3 viewer_parts.py            write the parts into the page
      python3 viewer_parts.py --check    fail if a part or the neck changed since then
Requires: numpy, scipy, Pillow, trimesh, manifold3d (--check needs none of them)
"""
import base64
import hashlib
import json
import re
import sys
import zlib
from pathlib import Path

import neck

ROOT = Path(__file__).resolve().parents[2]
HTML = ROOT / "docs" / "index.html"
POSE = ROOT / "case" / "solvespace" / "pose.py"
MARKER = '<script id="meshes" type="application/json">'
FILES = ("mosaico_dock_fdm", "shell_mosaicochan_fdm", "feet_SCS0009_fdm",
         "bracket_SCS0009_f_fdm", "bracket_SCS0009_b_fdm")


def hashes():
    return {f: hashlib.sha256((ROOT / "case/fdm" / (f + ".stl")).read_bytes()).hexdigest()[:16] for f in FILES}


def height():
    return round(neck.SEAT, 3)


def split(html):
    start = html.index(MARKER) + len(MARKER)
    return start, html.index("</script>", start)


def solids():
    """Every part in the frame of the robot: Z up, feet on Z = 0, face towards -Y."""
    sys.argv = sys.argv[:1]
    import check_fdm as c
    head, front = (0.727, -17.5, neck.SEAT + 24.608), (0.727, 4.727, neck.SEAT)
    back = (0.727, 4.727 + float(c.SHUT[1]), neck.SEAT)   # where the closed back half really is
    turn = {"dock": head, "shell": head, "feet": (0, 0, 0), "front": front, "back": back}
    out = {k: c.load(k).translate(v) for k, v in turn.items()}
    if c.failed:
        raise SystemExit("Fix the parts first: " + ", ".join(c.failed))
    # the servo without its shaft, which the page draws in another colour
    out["servo"] = c.servo() - c.box(-3, 3, -3, 3, 3.8, 9)
    out["horn"] = c.horn()
    return out


def corners(solid):
    """How open the space around a point is, 0 to 1, from a blurred copy of the solid."""
    import numpy as np
    from PIL import Image, ImageDraw
    from scipy.ndimage import gaussian_filter, map_coordinates
    step, pad = 0.5, 12.0
    b = np.array(solid.bounding_box())
    lo = b[:3] - pad
    n = np.ceil((b[3:] - b[:3] + 2 * pad) / step).astype(int)
    grid = np.zeros((n[2], n[1], n[0]), np.float32)
    for k in range(n[2]):
        z = lo[2] + (k + .5) * step
        if not b[2] < z < b[5]:
            continue
        layer = np.zeros((n[1], n[0]), bool)
        for ring in solid.slice(z).to_polygons():
            im = Image.new("1", (int(n[0]), int(n[1])))
            ImageDraw.Draw(im).polygon([tuple(p) for p in (np.asarray(ring) - lo[:2]) / step - .5], fill=1)
            layer ^= np.asarray(im)
        grid[k] = layer
    near, far = gaussian_filter(grid, 1.4 / step), gaussian_filter(grid, 5 / step)

    def at(field, p):
        return map_coordinates(field, ((p - lo) / step - .5).T[::-1], order=1, mode="nearest")

    def shade(p, normal):
        # an open flat face reads about 0.16 in both, so only what is above that is a corner
        a = np.clip(at(near, p + normal * 1.4) - .17, 0, 1) * 1.1 + np.clip(at(far, p + normal * 5) - .17, 0, 1) * 1.5
        return np.clip(1 - a, .12, 1)
    return shade


def pack(solid):
    """Vertices split at the creases, in the order the triangles use them, as deltas that compress well."""
    import numpy as np
    import trimesh
    from scipy.sparse import coo_matrix
    from scipy.sparse.csgraph import connected_components
    shade = corners(solid)
    raw = solid.simplify(0.012).refine_to_length(5).to_mesh()
    m = trimesh.Trimesh(np.asarray(raw.vert_properties)[:, :3], np.asarray(raw.tri_verts), process=False)
    m.merge_vertices()
    f, count = m.faces, len(m.faces)
    smooth = m.face_adjacency_angles < np.radians(32)
    a, e = m.face_adjacency[smooth], m.face_adjacency_edges[smooth]
    corner = lambda face, v: face * 3 + np.argmax(f[face] == v[:, None], 1)
    i = np.concatenate([corner(a[:, 0], e[:, k]) for k in (0, 1)])
    j = np.concatenate([corner(a[:, 1], e[:, k]) for k in (0, 1)])
    total, label = connected_components(coo_matrix((np.ones(len(i)), (i, j)), shape=(count * 3,) * 2), directed=False)
    normal = np.zeros((total, 3))
    np.add.at(normal, label, m.face_normals.repeat(3, 0) * m.face_angles.ravel()[:, None])
    normal /= np.maximum(np.linalg.norm(normal, axis=1, keepdims=True), 1e-9)
    place = np.zeros((total, 3))
    place[label] = m.vertices[f.ravel()]
    index = label.reshape(-1, 3)[m.area_faces > 1e-7].ravel()
    used, first = np.unique(index, return_index=True)
    order = used[np.argsort(first)]
    new = np.empty(total, np.int64)
    new[order] = np.arange(len(order))
    index, place, normal = new[index], place[order], normal[order]
    if len(order) > 65535:
        raise SystemExit("Too many vertices for 16 bit indices")
    lo = place.min(0)
    scale = float((place - lo).max() / 65535)
    q = np.round((place - lo) / scale).astype(np.int64)
    light = np.round(shade(place, normal) * 255).astype(np.int64)

    def words(v):
        d = (np.diff(v, prepend=0) & 0xffff).astype(np.uint16)
        return (d >> 8).astype(np.uint8).tobytes() + (d & 255).astype(np.uint8).tobytes()

    def octets(v):
        return (np.diff(v, prepend=0) & 255).astype(np.uint8).tobytes()
    data = b"".join(words(q[:, k]) for k in range(3))
    data += b"".join(octets(np.round(normal[:, k] * 127).astype(np.int64)) for k in range(3)) + octets(light)
    data += words(index)
    return dict(v=len(order), i=len(index), lo=[round(float(x), 4) for x in lo], s=scale), data


def main():
    html = HTML.read_text(encoding="utf-8")
    start, end = split(html)
    if "--check" in sys.argv:
        page = json.loads(html[start:end])
        if page.get("source") != hashes() or page.get("seat") != height():
            raise SystemExit("The page shows other parts or another neck. Run viewer_parts.py without --check.")
        pose = float(re.search(r"^SEAT = ([\d.]+)", POSE.read_text(encoding="utf-8"), re.M)[1])
        if abs(pose - neck.SEAT) > 0.06:
            raise SystemExit("SEAT is %g in pose.py and %.2f in neck.py." % (pose, neck.SEAT))
        print("The page shows the %d parts of case/fdm, with the neck at %.2f mm." % (len(FILES), neck.SEAT))
        return
    meta, blob = {}, b""
    for name, solid in solids().items():
        meta[name], data = pack(solid)
        meta[name]["at"] = len(blob)
        blob += data
        print("%-6s %6d triangles %6d vertices" % (name, meta[name]["i"] // 3, meta[name]["v"]))
    text = json.dumps({"source": hashes(), "seat": height(), "parts": meta, "data": base64.b64encode(zlib.compress(blob, 9)).decode()},
                      separators=(",", ":"))
    print("%d KB in the page" % (len(text) // 1024))
    HTML.write_bytes((html[:start] + text + html[end:]).encode("utf-8"))


if __name__ == "__main__":
    main()
