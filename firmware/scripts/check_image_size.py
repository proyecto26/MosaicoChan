#!/usr/bin/env python3
"""Report how much room the app image leaves in the smallest app partition.

Usage: check_image_size.py <build dir> [--warn-below PERCENT]

Reads the app image named in flasher_args.json and the partition table that
the build produced (decoded with ESP-IDF's gen_esp32part.py, so IDF_PATH must
be set). Prints the free bytes and percentage, appends them to the GitHub job
summary when it runs in CI, and prints a GitHub warning below the threshold.
It fails only when the image does not fit; the build already fails on that,
so this is a second check.
"""
import argparse
import json
import os
import subprocess
import sys
from pathlib import Path


def parse_size(text: str) -> int:
    text = text.strip()
    if text.lower().startswith("0x"):
        return int(text, 16)
    units = {"K": 1024, "M": 1024 * 1024}
    if text and text[-1].upper() in units:
        return int(text[:-1]) * units[text[-1].upper()]
    return int(text)


def app_partitions(table_bin: Path) -> list[tuple[str, int]]:
    tool = Path(os.environ["IDF_PATH"]) / "components/partition_table/gen_esp32part.py"
    csv = subprocess.run([sys.executable, str(tool), str(table_bin)], check=True,
                         capture_output=True, text=True).stdout
    apps = []
    for line in csv.splitlines():
        line = line.strip()
        if not line or line.startswith("#"):
            continue
        fields = [f.strip() for f in line.split(",")]
        if len(fields) >= 5 and fields[1] == "app":
            apps.append((fields[0], parse_size(fields[4])))
    return apps


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("build_dir", type=Path)
    parser.add_argument("--warn-below", type=float, default=10.0)
    args = parser.parse_args()

    flasher = json.loads((args.build_dir / "flasher_args.json").read_text())
    image = args.build_dir / flasher["app"]["file"]
    image_size = image.stat().st_size

    apps = app_partitions(args.build_dir / "partition_table/partition-table.bin")
    if not apps:
        print("no app partition found in the partition table", file=sys.stderr)
        return 1
    name, part_size = min(apps, key=lambda a: a[1])
    free = part_size - image_size
    percent = 100.0 * free / part_size

    line = (f"App image {image.name}: {image_size:,} bytes. Smallest app partition "
            f"`{name}`: {part_size:,} bytes. Free: {free:,} bytes ({percent:.1f}%).")
    print(line)
    summary = os.environ.get("GITHUB_STEP_SUMMARY")
    if summary:
        with open(summary, "a", encoding="utf-8") as f:
            f.write(f"### Image size\n\n{line}\n")

    if free < 0:
        print(f"::error::{image.name} does not fit in {name}")
        return 1
    if percent < args.warn_below:
        print(f"::warning::only {percent:.1f}% free in {name} (warning below {args.warn_below:g}%)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
