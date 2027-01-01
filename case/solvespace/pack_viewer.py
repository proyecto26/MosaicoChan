"""Refresh or check the SolveSpace download embedded in docs/index.html."""

import argparse
import base64
from io import BytesIO
from pathlib import Path
import re
from zipfile import ZIP_DEFLATED, ZipFile, ZipInfo

from pose import pose

ROOT = Path(__file__).resolve().parents[2]
CAD = ROOT / "case" / "solvespace"
HTML = ROOT / "docs" / "index.html"
MARKER = '<script id="archive" type="application/octet-stream">'
POSES = {  # pan, tilt, exploded
    "MosaicoChan.slvs": (0, 0, False),
    "Exploded.slvs": (0, 0, True),
    "Pan40_Tilt30.slvs": (40, 30, False),
}
PROJECTS = (
    *POSES,
    "Edit-shell.slvs", "Edit-feet.slvs", "Edit-front-bracket.slvs", "Edit-back-bracket.slvs",
)


def sources():
    for name, view in POSES.items():
        if (CAD / name).read_bytes() != pose(*view):
            raise SystemExit(f"{name} is not what pose.py writes now. Delete it and write it again.")
    # Follow the actual CAD links and never include local experiments or autosaves.
    files = {}
    pending = [CAD / name for name in (*PROJECTS, "README.md", "pose.py")]
    pending += [ROOT / "LICENSE", ROOT / "case/third_party/stack-chan/LICENSE"]
    # Exact print mesh for the dock button. The viewer mesh is quantized.
    pending.append(ROOT / "case/fdm/mosaico_dock_fdm.stl")
    while pending:
        path = pending.pop().resolve()
        key = path.relative_to(ROOT).as_posix()
        if key in files:
            continue
        data = path.read_bytes()
        if path.suffix == ".slvs":
            for link in re.findall(rb"^Group\.impFileRel=([^\r\n]+)", data, re.MULTILINE):
                target = (path.parent / link.decode().replace("\\", "/")).resolve()
                if not target.is_relative_to(ROOT / "case") or target.suffix not in {".slvs", ".stl"}:
                    raise ValueError(f"Unexpected CAD link in {key}: {link!r}")
                pending.append(target)
        elif path.suffix != ".stl":
            data = data.replace(b"\r\n", b"\n")
        files[key] = data
    return files


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="Fail if any bundled file differs")
    args = parser.parse_args()
    html = HTML.read_text(encoding="utf-8")
    start = html.index(MARKER) + len(MARKER)
    end = html.index("</script>", start)
    files = sources()
    if args.check:
        with ZipFile(BytesIO(base64.b64decode(html[start:end]))) as archive:
            if len(archive.namelist()) != len(files) or {k: archive.read(k) for k in archive.namelist()} != files:
                raise SystemExit("Outdated SolveSpace download. Run pack_viewer.py without --check.")
        print(f"Verified {len(files)} files in the offline CAD download.")
        return
    buf = BytesIO()
    with ZipFile(buf, "w") as archive:
        for name, data in sorted(files.items()):
            entry = ZipInfo(name)
            entry.create_system = 3
            entry.external_attr = 0o100644 << 16
            archive.writestr(entry, data, compress_type=ZIP_DEFLATED, compresslevel=9)
    bundle = base64.b64encode(buf.getvalue()).decode("ascii")
    HTML.write_bytes((html[:start] + bundle + html[end:]).encode("utf-8"))


if __name__ == "__main__":
    main()
