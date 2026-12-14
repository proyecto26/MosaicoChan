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
python3 scripts/build.py proyecto26/mosaicochan --name mosaicochan
```

The firmware image ends up in `firmware/xiaozhi/build/`. Flash it over the Type-C port from the same folder. The Type-C port is the ESP32-S31's USB 2.0 OTG, and this firmware does not run a USB console on it, so the board only shows up on the computer in ROM download mode. Hold BOOT while you power the board on, then:

```bash
idf.py -p <port> flash
```

On macOS the port looks like `/dev/cu.usbmodem*`. After flashing, power cycle the board (or press reset) to run the new firmware. The board then leaves the USB list on the computer. That is expected.

### Logs

The console is on UART0 only (TX GPIO58, RX GPIO59, 115200 baud). USB Serial/JTAG and its secondary console are off, because camera D2 is GPIO33, which USB Serial/JTAG also uses, and on ESP-Mosaico USB Serial/JTAG only reaches the left module header, not the Type-C port.

Read the logs with a 3.3 V USB to UART adapter on the GND, TX and RX test points on the back of the BaseBoard (or the right module header: pin 13 RX0, pin 15 TX0 and pin 20 GND in the ESP-Mosaico v1.0 user guide). Cross the lines: adapter TX to board RX, adapter RX to board TX. Then:

```bash
idf.py -p <adapter port> monitor
```

### Server

The board ships with no server. `config.json` sets `CONFIG_OTA_URL=""`, so a build never contacts xiaozhi's public server, a developer's PC or any other host by default.

With no server set, the robot stays offline: it joins Wi-Fi, skips the update and activation check, starts no voice protocol (even if an earlier firmware left MQTT or WebSocket settings in NVS), and shows "Offline" and "No server set" on screen. Blinking, breathing and turning to touch keep working. The log line is `No server set: staying offline. Set one in the setup portal.` This start is added to xiaozhi's `main/application.cc` by `scripts/add_board.py` and applies to this board only.

To use your own server, open the setup portal and enter its address in the custom OTA URL field. The robot offers the portal on first boot, and while it is offline a press of the button opens it again. The address is saved on the robot (NVS) and used from the next start. For a local build, a `CONFIG_OTA_URL` line in an `sdkconfig` you do not commit works too.

Once a server is set, the robot sends it the update check (MAC address, a random client id, firmware version and chip details) and talks only to the voice server it returns. The web search tools stay off unless someone saves an API key for them.

After editing anything in `boards/mosaicochan/`, run `firmware/scripts/add_board.py firmware/xiaozhi` (or the fetch script again) before rebuilding.

CI runs this same build on every pull request that touches `firmware/` (`.github/workflows/firmware.yml`) and keeps the image as a workflow artifact for 7 days, so a bench flash can use the exact image CI built. The CI image is not signed and is not a release.

CI also reports the free space in the smallest app partition (`scripts/check_image_size.py`) in the job summary, warns below 10% free, and fails if the image does not fit.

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
| `self.robot.get_head_angles` | Last acknowledged yaw and pitch, the move's target, whether a move stalled, and torque per axis (`on`, `off` or `unknown`). With `measure: true` it also reads the servos and returns `measured_yaw` and `measured_pitch` |
| `self.robot.set_head_angles` | Turn to `yaw` and `pitch` (leave one out to keep it) at `speed` 100 to 1000 |
| `self.robot.set_head_torque` | Hold the head, or let it go to pose it by hand. Both servos are always tried, and an error names the one that did not answer |
| `self.robot.set_reflexes` | Pause or resume the idle glances, breathing and speaking nods |

Reflexes run on the device and need no network: small glances when idle, a slow breath, facing the person while listening, and nods while speaking. A tool call takes the head over for 5 seconds. When the PC's session ends or its link drops (5 seconds without connecting, listening or speaking), the head eases back to the boot pose over 1.2 s and the reflexes resume, even if the PC turned them off, so the robot never stays frozen in a pose while offline. Torque is left as it is: a head the PC released stays released, and the robot never turns torque on by itself. If either servo's torque state is off or unknown, nothing moves: boot centring is skipped, the reflexes and the pat nod pause, and `set_head_angles` refuses, until `set_head_torque` succeeds on both. A move whose servo stops acknowledging gives up after 200 ms and reports `stalled` instead of claiming it arrived.

## Head sensors (#8)

The MPR121 touch pads, the APDS-9960 (proximity only) and the PN532 share the right slot's I2C pins, SDA GPIO0 and SCL GPIO1, at 400 kHz. On a v1.1 or v1.2 board that is the bus the camera code already opens as `I2C_NUM_1`. On v1.0 it is the mainboard bus: the touch screen holds 0x5A there, so the MPR121 has to be strapped to 0x5B, and the PN532's clock stretching can slow the touch screen and the codec. So on v1.0 NFC is off by default: the PN532 is never addressed, and the boot log says "NFC PN532 off on this board". Build with `HEAD_NFC_ON_V1_0=1` to try it on the bench once it has been measured alongside touch and audio (#8). Use a v1.2 board for the demo.

| Event | When | Face |
| --- | --- | --- |
| `pat` | A touch on the head pads shorter than 1.5 s. Pats less than 0.5 s apart become one event with a `count`. | Happy, and a small nod |
| `wave` | A hand passes over the proximity sensor in 40 ms to 1 s. A hand or product held there longer is ignored. | Surprised |
| `nfc_tap` | A tag reaches the reader. The same tag again within 2 s is ignored. The event carries the tag `uid`. | Thinking |

Two tasks share the bus. The gesture task reads touch and proximity every 20 ms; the NFC task polls the PN532 on its own every 50 ms and gives up on a read after 40 ms, aborting the command so its late answer is not mixed up with the next one. PN532 transactions are capped at 10 ms, so a slow or failing reader never holds back a pat or a wave. The face reacts as soon as a touch ends, a wave passes or a tag is read. `head_sensors.cc` checks the worst case against the 100 ms budget of #8 at compile time.

Each event goes two ways:

- **Live:** pushed the moment it happens as an MCP notification, `notifications/robot/event`, with `boot_id`, `seq`, `type`, `t_ms` (when it was recognised), `started_ms` (when the person began it: the first touch of the first merged pat, the hand arriving, the tag read) and `live: true`. Both times are milliseconds on the robot's clock since boot. Dropped if the link is down.
- **History:** kept in a log of the 32 most recent events that the PC reads with `self.robot.get_events`.

Reconnecting and de-duplicating (#9, #10):

1. The PC keeps a cursor, `boot_id` and the last `seq` it saw, and starts with `0, 0`.
2. `get_events` returns the events after the cursor plus `boot_id`, `last_seq`, `oldest_seq`, `now_ms` and each event's `age_ms`.
3. `reset: true` means the robot restarted (its `boot_id` changed) or the cursor is ahead of the log. Sequence numbers start over at 1, so the PC replaces its cursor.
4. `missed` counts events dropped from the log before the PC asked, for example after more than 32 events offline. The session log records the gap instead of hiding it.
5. The PC de-duplicates on `(boot_id, seq)`, since an event can arrive both live and from history.

Approval gates (#15). A live flag and an arrival time are not enough: a pat released before the prompt can still be merged and sent after it. An event answers a gate only when all of these hold:

1. The PC presents the exact prompt with `self.robot.show_prompt` (`text`, `gate_id`) and opens a gate for one action: its own `gate_id`, the action it asks about, and the `boot_id` and `prompt_ms` the tool returns. `prompt_ms` is the robot's clock right after the text was handed to the display, so it and the events' `started_ms` come from the same clock.
2. The event arrived live, not from `get_events`.
3. The event's `boot_id` is the gate's. A reboot closes every open gate.
4. The event's `started_ms` is after `prompt_ms`. A pat or a touch that began before the prompt, even one released or merged after it, answers nothing.
5. The gate is still open, and it closes on the first event that answers it, so one gesture approves one action.

`AnswersGate` in `head_events.h` is the robot-side half of this check (2 to 4), with host tests for the case from the PR #25 review: pat released at 100 ms, sent at 620 ms with `t_ms` 100, prompt at 300 ms, not an approval. Events recovered from history, after a reset or a gap, go into the session log and never approve or decline anything.

`get_events` also returns `timing` since boot: `touch_gap_max_ms` (longest gap between two touch reads, the worst case from a pat to the face before the reaction itself), `nfc_poll_max_ms` and `nfc_timeouts`.

To measure the reaction on the bench, film the head and the screen with a phone at 240 fps and count frames from the hand leaving the pads, passing the sensor or the tag touching the reader to the face changing. Do it for a pat right after an NFC poll, a pat while a tag is held at the edge of the reader's range (slow reads and timeouts), a wave, and a tap. Each should be under 100 ms, and `timing.touch_gap_max_ms` should stay under about 40.

Thresholds and timings are in `boards/mosaicochan/config.h` (`HEAD_*`). The proximity levels need tuning on the bench with the printed head.

## Spike checklist (#6)

What a bench run on the Mosaico has to show before the servo and sensor layers build on it:

- [ ] The build finishes for `esp32s31` with the pinned ESP-IDF and xiaozhi commits.
- [ ] Boot log prints `ESP-Mosaico v1.x detected` and the board revision matches the sticker.
- [ ] With no server set, the log shows `No server set: staying offline`, the screen shows Offline, no outside host is contacted, and a button press opens the setup portal.
- [ ] The 480x480 face draws, touch responds, and the speaker and microphone work in a voice turn (with your own server set in the portal).
- [ ] Wake word fires (ESP-SR on the S31).
- [ ] Peak free internal RAM and PSRAM noted from the log, as the budget for the servo and sensor tasks.
