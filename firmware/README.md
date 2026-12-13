# Firmware

ESP-IDF firmware for the ESP-Mosaico (ESP32-S31), built as a board for [xiaozhi-esp32](https://github.com/78/xiaozhi-esp32) and borrowing the neck and reflexes of [M5Stack StackChan](https://github.com/m5stack/StackChan) (both MIT).

It runs the reflexes (blink, breath, idle motion, head pet), drives the two SCS0009 servos on the right-slot UART, reads the touch, gesture and NFC sensors, and exposes the robot's body as device MCP tools. No language model runs on the device.

Why this layout, the pinout per board revision and the open hardware questions are in [docs/firmware-port.md](../docs/firmware-port.md).

## Layout

| Path | What it is |
| --- | --- |
| `boards/mosaicochan/` | The MosaicoChan board. It starts as xiaozhi's `espressif/esp-mosaico` board, renamed, and each layer of the port adds to it. |
| `scripts/fetch_xiaozhi.sh` | Fetches xiaozhi-esp32 at a pinned commit into `firmware/xiaozhi/` (ignored by git) and adds the board to it. |
| `tests/` | Host tests for the board code, built against small ESP-IDF and FreeRTOS stubs with a fake servo bus. |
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

## Host tests

The board logic that does not need the chip (servo state, sensor events) has tests that run on a laptop with any C++23 compiler:

```sh
make -C firmware/tests
```

CI runs them too, in the Host tests job.

## Neck (#7)

Two SCS0009 servos on UART1 (TX GPIO47, RX GPIO46, 1 Mbaud): ID 1 turns the head (yaw), ID 2 tilts it (pitch). Both ship as ID 1, so connect one at a time and move the tilt servo to ID 2 first (see [docs/firmware-port.md](../docs/firmware-port.md)).

Before the first run with the head mounted:

1. Power the servos from their own 5 V supply, not the Mosaico.
2. Check the voltage on the servo data line. If it is above 3.3 V, GPIO46 needs a level shifter.
3. With torque off (`self.robot.set_head_torque` with `on: false`), pose the head straight and level and read the raw positions from the boot log (`servo N held at raw ...`). Put them in `SERVO_YAW_CENTER_POS` and `SERVO_PITCH_CENTER_POS` in `boards/mosaicochan/config.h`, and flip `SERVO_*_DIRECTION` if an axis turns the wrong way.

Device tools, with M5Stack StackChan's names so prompts carry over:

| Tool | What it does |
| --- | --- |
| `self.robot.get_head_angles` | Last acknowledged yaw and pitch, the move's target, what the servos measure now, whether a move stalled, and torque per axis (`on`, `off` or `unknown`) |
| `self.robot.set_head_angles` | Turn to `yaw` and `pitch` (leave one out to keep it) at `speed` 100 to 1000 |
| `self.robot.set_head_torque` | Hold the head, or let it go to pose it by hand. Both servos are always tried, and an error names the one that did not answer |
| `self.robot.set_reflexes` | Pause or resume the idle glances, breathing and speaking nods |

Reflexes run on the device and need no network: small glances when idle, a slow breath, facing the person while listening, and nods while speaking. A tool call takes the head over for 5 seconds. If either servo's torque state is unknown, the head stays still (no reflexes, `set_head_angles` refuses) until `set_head_torque` succeeds on both. A move whose servo stops acknowledging gives up after 200 ms and reports `stalled` instead of claiming it arrived.

## Head sensors (#8)

The MPR121 touch pads, the APDS-9960 (proximity only) and the PN532 share the right slot's I2C pins, SDA GPIO0 and SCL GPIO1, at 400 kHz. On a v1.1 or v1.2 board that is the bus the camera code already opens as `I2C_NUM_1`. On v1.0 it is the mainboard bus: the touch screen holds 0x5A there, so the MPR121 has to be strapped to 0x5B, and the PN532's clock stretching can slow the touch screen and the codec. Use a v1.2 board for the demo.

| Event | When | Face |
| --- | --- | --- |
| `pat` | A touch on the head pads shorter than 1.5 s. Pats less than 0.5 s apart become one event with a `count`. | Happy, and a small nod |
| `wave` | A hand passes over the proximity sensor in 40 ms to 1 s. A hand or product held there longer is ignored. | Surprised |
| `nfc_tap` | A tag reaches the reader. The same tag again within 2 s is ignored. The event carries the tag `uid`. | Thinking |

The face reacts on the sensor task as soon as the touch ends or the tag is read. Each event gets a sequence number and a timestamp in milliseconds since boot, and goes two ways: pushed to the PC as an MCP notification (`notifications/robot/event`) when the link is up, and kept in a queue of the 32 most recent events that the PC reads with `self.robot.get_events` and `after_seq`. That queue is what carries events across a disconnect.

Thresholds and timings are in `boards/mosaicochan/config.h` (`HEAD_*`). The proximity levels need tuning on the bench with the printed head.

## Spike checklist (#6)

What a bench run on the Mosaico has to show before the servo and sensor layers build on it:

- [ ] The build finishes for `esp32s31` with the pinned ESP-IDF and xiaozhi commits.
- [ ] Boot log prints `ESP-Mosaico v1.x detected` and the board revision matches the sticker.
- [ ] The 480x480 face draws, touch responds, and the speaker and microphone work in a voice turn.
- [ ] Wake word fires (ESP-SR on the S31).
- [ ] Peak free internal RAM and PSRAM noted from the log, as the budget for the servo and sensor tasks.
