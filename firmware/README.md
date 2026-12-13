# Firmware

ESP-IDF firmware for the ESP-Mosaico (ESP32-S31), built as a board for [xiaozhi-esp32](https://github.com/78/xiaozhi-esp32) and borrowing the neck and reflexes of [M5Stack StackChan](https://github.com/m5stack/StackChan) (both MIT).

It runs the reflexes (blink, breath, idle motion, head pet), drives the two SCS0009 servos on the right-slot UART, reads the touch, gesture and NFC sensors, and exposes the robot's body as device MCP tools. No language model runs on the device.

Why this layout, the pinout per board revision and the open hardware questions are in [docs/firmware-port.md](../docs/firmware-port.md).

## Layout

| Path | What it is |
| --- | --- |
| `boards/mosaicochan/` | The MosaicoChan board. It starts as xiaozhi's `espressif/esp-mosaico` board, renamed, and each layer of the port adds to it. |
| `scripts/fetch_xiaozhi.sh` | Fetches xiaozhi-esp32 at a pinned commit into `firmware/xiaozhi/` (ignored by git) and adds the board to it. |
| `scripts/add_board.py` | Copies the board into the checkout and registers it in `main/Kconfig.projbuild` and `main/CMakeLists.txt`. Safe to run again after editing the board. |

There is no patch against xiaozhi. The board folder is the only thing we own, so updating xiaozhi means changing one commit in the fetch script.

## Build

ESP-IDF v6.2 is not released yet, and the ESP32-S31 needs it. Until it is, use ESP-IDF `master` at commit `7b9cc1ac79f865983f59bb8ff3ff43eb74ff1dbe`, the commit xiaozhi's ESP-Mosaico board is built with.

```sh
git clone https://github.com/espressif/esp-idf.git ~/esp/esp-idf-master
cd ~/esp/esp-idf-master
git checkout 7b9cc1ac79f865983f59bb8ff3ff43eb74ff1dbe
git submodule update --init --recursive
./install.sh esp32s31
. ./export.sh

cd /path/to/MosaicoChan
firmware/scripts/fetch_xiaozhi.sh
cd firmware/xiaozhi
python3 scripts/build.py proyecto26/mosaicochan
```

The firmware image ends up in `firmware/xiaozhi/build/`. Flash it with `idf.py -p <port> flash monitor` from the same folder.

After editing anything in `boards/mosaicochan/`, run `firmware/scripts/add_board.py firmware/xiaozhi` (or the fetch script again) before rebuilding.

CI runs this same build on every pull request that touches `firmware/` (`.github/workflows/firmware.yml`) and keeps the image as a workflow artifact for 7 days, so a bench flash can use the exact image CI built. The CI image is not signed and is not a release.

CI also reports the free space in the smallest app partition (`scripts/check_image_size.py`) in the job summary, warns below 10% free, and fails if the image does not fit.

## Spike checklist (#6)

What a bench run on the Mosaico has to show before the servo and sensor layers build on it:

- [ ] The build finishes for `esp32s31` with the pinned ESP-IDF and xiaozhi commits.
- [ ] Boot log prints `ESP-Mosaico v1.x detected` and the board revision matches the sticker.
- [ ] The 480x480 face draws, touch responds, and the speaker and microphone work in a voice turn.
- [ ] Wake word fires (ESP-SR on the S31).
- [ ] Peak free internal RAM and PSRAM noted from the log, as the budget for the servo and sensor tasks.
