#!/usr/bin/env bash
# Fetch xiaozhi-esp32 at a pinned commit and add the MosaicoChan board to it.
#
# Usage: firmware/scripts/fetch_xiaozhi.sh [destination]
# The default destination is firmware/xiaozhi, which git ignores.
set -euo pipefail

XIAOZHI_REPO="https://github.com/78/xiaozhi-esp32.git"
# main on 2026-12-13. It already has the espressif/esp-mosaico board (ESP32-S31)
# and the m5stack/stackchan board (SCS0009 neck) that MosaicoChan builds on.
XIAOZHI_COMMIT="458be77dbd31e71f94e86bc06e620d44e6f3f7ef"

FIRMWARE_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
DEST="${1:-$FIRMWARE_DIR/xiaozhi}"

if [ ! -d "$DEST/.git" ]; then
    git init -q "$DEST"
    git -C "$DEST" remote add origin "$XIAOZHI_REPO"
fi

if [ "$(git -C "$DEST" rev-parse -q --verify HEAD 2>/dev/null || true)" != "$XIAOZHI_COMMIT" ]; then
    git -C "$DEST" fetch -q --depth 1 origin "$XIAOZHI_COMMIT"
    git -C "$DEST" checkout -q --detach FETCH_HEAD
fi

python3 "$FIRMWARE_DIR/scripts/add_board.py" "$DEST"
echo "xiaozhi-esp32 $XIAOZHI_COMMIT is ready in $DEST"
