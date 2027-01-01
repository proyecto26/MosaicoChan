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

Before you flash a robot with a neck, switch off the 5 V of its servos, wait until there is less than 0.5 V at their plug, and then take its head off. Both stay that way until [Neck](#neck-7) says otherwise. If the robot has run another firmware before, [save and erase that one](#settings-from-another-firmware) first.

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

To use your own server, open the setup portal and enter its address in the custom OTA URL field. The robot offers the portal on first boot, and while it is offline a press of the button opens it again. The address is saved on the robot (NVS). The robot uses it as soon as the portal is closed, without a restart. For a local build, a `CONFIG_OTA_URL` line in an `sdkconfig` you do not commit works too. Erasing the settings of the robot does not remove that one.

Once a server is set, the robot sends it the update check: MAC address, a random client id that stays the same, firmware version, chip details, and the name, channel, signal and IP address of your Wi-Fi network. Then it talks to the voice server in the answer. The web search tools stay off unless someone saves an API key for them.

After editing anything in `boards/mosaicochan/`, run `firmware/scripts/add_board.py firmware/xiaozhi` (or the fetch script again) before rebuilding.

CI runs this same build on every pull request that touches `firmware/` (`.github/workflows/firmware.yml`) and keeps the image as a workflow artifact for 7 days, so a bench flash can use the exact image CI built. The CI image is not signed and is not a release.

CI also reports the free space in the smallest app partition (`scripts/check_image_size.py`) in the job summary, warns below 10% free, and fails if the image does not fit.

#### Settings from another firmware

Flashing keeps the saved settings (the `nvs` partition): the Wi-Fi, the server address, and the addresses and logins of earlier voice servers. So a robot that has run another xiaozhi firmware calls the server of that one at its first start. Your own server does not end that. When it does not answer ten times in a row, or its answer names no voice server, the robot connects to the last MQTT server it has saved.

So erase the whole flash before you put this firmware on a robot that has run another one. Each firmware has its settings in another place, and some keep more than settings. Espressif's own, for example, keeps the calibration of the magnetic sensors in a part that this firmware writes over. Nothing brings that back without a copy. Make one first, in ROM download mode and in the same shell:

```bash
esptool --chip esp32s31 -p <port> --after no-reset flash-id
esptool --chip esp32s31 -p <port> --after no-reset read-flash 0 0x1000000 before.bin
esptool --chip esp32s31 -p <port> --after no-reset verify-flash 0 before.bin
```

The first one has to find 16MB of flash, which is what the second one saves. The file has to have 16777216 bytes, and the last one has to say `Verification successful`. If anything is different, stop and leave the old firmware on the robot.

`before.bin` has your Wi-Fi password in it. Keep it in a private place, and out of every repository. To go back to the old firmware, write it again with `esptool --chip esp32s31 -p <port> write-flash 0 before.bin`.

Erase the flash only when all three were right:

```bash
esptool --chip esp32s31 -p <port> --after no-reset erase-flash
```

When this firmware is already on the robot and you change from one server to another, erase only its settings. Ask the robot first where they are:

```bash
parttool.py --esptool-args after=no-reset --port <port> get_partition_info --partition-name nvs
```

It has to say `0x9000 0x4000`, their place in this firmware (`partitions/v2/16m.csv` in xiaozhi). If it says anything else, another firmware is on the robot: stop there. Only after the right answer, erase them. That removes the server, the Wi-Fi, the volume and everything else that has been set on the robot:

```bash
parttool.py --esptool-args after=no-reset --port <port> erase_partition --partition-name nvs
```

After both ways the robot knows no Wi-Fi, and opens the setup portal at its next start. It knows no server either, unless your build has one. Before you give it a Wi-Fi, look at the build: `grep CONFIG_OTA_URL sdkconfig` in `firmware/xiaozhi` has to show `CONFIG_OTA_URL=""`, or the address of your own server. An image from CI has what `config.json` says at its commit.

#### When somebody else may have changed the robot

The setup portal is an open Wi-Fi. While it is on, anybody near the robot can give it another Wi-Fi and another server. The portal closes right after that. The robot then calls that server, installs the firmware that it offers and starts it, all by itself. To erase the settings is not enough then, because that firmware stays. The log does not help either, because another firmware can write there whatever it wants.

So do not wait for its next start. Switch off the 5 V of the servos first, and then the robot itself with its POWER button. To pull the USB-C cable is not enough, because it has a battery. Then hold BOOT while you switch it on again. That brings it to [ROM download mode](#build), where none of its firmware runs. Write all of your own build again from `firmware/xiaozhi/build`. The first command erases everything on the robot:

```bash
esptool --chip esp32s31 -p <port> --after no-reset erase-flash
esptool --chip esp32s31 -p <port> --after no-reset write-flash @flash_args
esptool --chip esp32s31 -p <port> --after no-reset verify-flash @flash_args
```

`flash_args` names the five files of the build and their places. The last command reads them back from the robot, and has to say `Verification successful` for all five. Do it before the robot starts for the first time: the start writes into the place of `ota_data_initial.bin`, and after that it is different also on a good robot.

Nobody has tried the commands of these two sections on this board yet. All that is known is that the tools of the ESP-IDF above take them. If one of them does not find the board any more, bring it back to ROM download mode.

## Host tests

The board logic that does not need the chip (servo state, sensor events) has tests that run on a laptop with any C++23 compiler:

```sh
make -C firmware/tests
```

CI runs them too, in the Host tests job.

## Neck (#7)

Two SCS0009 servos on UART1 (TX GPIO47, RX GPIO46, 1 Mbaud): ID 1 turns the head (yaw), ID 2 tilts it (pitch). They have a 5 V supply of their own, not the one of the Mosaico.

A new build never holds or moves the head. Go through the next five sections in this order, and stop at [Before stage 1](#before-stage-1) as long as something is open there. All the code for the neck has run against simulated servos only, so these are the first tests on real ones. If a step does not go as described, switch the 5 V of the servos off and stop there, also when it works the next time.

Servos are strong and quick for their size. In these tests, keep your hands away from them while they have power. Before you turn a horn, fit something or change a wire, switch their 5 V off and wait until there is less than 0.5 V at the plug of the servo. The capacitor in the supply keeps them going for a moment.

### First each servo alone

Do this before the Mosaico sends anything to a servo. You need:

- a USB adapter for serial bus servos,
- a 5 V supply with a switch and a current limit, set to 1 A,
- a clamp for the servo, a paper pointer on its horn and a printed protractor behind it,
- a phone that films in slow motion, a pencil to push the horn with, and a rubber band that is just strong enough to turn a limp horn,
- an oscilloscope, with one probe on the 5 V at the plug of the servo.

Connect one servo at a time, with only the horn and the pointer on its shaft. Film every step: the video shows how far the horn went, also if it came back. The numbers of the registers are from [Waveshare's map for the SC series](https://docs.waveshare.com/Memory_Map_Explanation/SC_Servo_Memory_Map_Explanation), which does not name the SCS0009. Nobody has written down what an SCS0009 does here, so that is what you find out.

1. Both ship as ID 1. Move the tilt servo to ID 2 (see [docs/firmware-port.md](../docs/firmware-port.md)). Read registers 0 to 4 of both, the versions of their firmware and hardware, and write them down. What you see below counts for servos with these numbers.
2. **Start.** Switch the 5 V on. The horn must not move. Read registers 40 to 45 and 56 to 57: the torque (40) and the move time (44 to 45) have to be 0. Write down what 41 has, which has no name.
3. **Prepare.** Read the position (56 to 57) right now. Then write 6 bytes in one frame, from register 42 on: the two bytes of that position, then 0, 30, 0, 0. That is a goal where the horn is, with a move time of 30. The horn must not move. Read 40 to 45 and 56 to 57 again. The goal has to be what you wrote and the move time 30, and 41 and the position have to be as before. Write down whether the torque is 0 or 1 now.
4. **Hold.** Only when all of that is right, write 4 bytes in one frame, from register 40 on: 1, what 41 has, and the two bytes of the same position. This is how the neck takes hold of the head. The horn must not move, and the pencil must not turn it. Read 40 to 45: the torque has to be 1, the goal the same, and the move time 30 still.
5. **Move.** Write only a goal 32 steps away from there, about 10 degrees (registers 42 to 43). The position has to end within 3 steps of the goal, and the move time has to be 30 still.
6. **Let go.** Write 0 to register 40. The torque has to be 0, the move time 30 still, and the pencil turns the horn.
7. **A goal without torque.** Read the position, and write only a goal 10 steps away from it. Write down whether the torque is 0 or 1 now. Both are fine. With 1, the horn turns those 3 degrees. Then let go as in step 6.
8. **A goal in the frame with the torque.** Prepare as in step 3, with all its checks. Write 0 to register 40 and read 40 to 45: the torque has to be 0, with the prepared goal and the move time of 30 still there. Then write the 4 bytes of step 4 with a goal 10 steps further. The horn has to turn those 3 degrees, and now 40 to 45 have to show a torque of 1, the new goal and the move time of 30. If one of them is the old one, the servo takes only a part of this frame. Then let go as in step 6.
9. **A long cut, and an old goal.** Prepare and hold as in steps 3 and 4, with a position that you have just read and with all their checks. Write a goal of 300 and wait until the horn is there. Switch the 5 V off, wait for less than 0.5 V, turn the horn to about 700, take your hands away, and switch the 5 V on. The horn must stay there. The torque and the move time have to be 0. Do this 10 times.
10. **Short cuts, with nobody near the horn.** Switch the 5 V off and hook the rubber band to the horn, so that a limp horn goes back to one place. Every cut starts in the same way, with the horn limp in that place: prepare and hold it there, write a goal 60 steps away against the band, and read 40 to 45 and the position. The torque has to be 1, the move time 30, and the horn within 5 steps of that goal. Now switch the 5 V off and on as quickly as your switch can, and keep a picture from the oscilloscope: how far the 5 V fell, and for how long. Read 40 to 45 and the position before you write anything. Do this 10 times, and 10 times each with about 0.1, 0.5 and 2 seconds. Only two results are right:
    - The servo has not noticed: the torque is 1, the goal and the move time of 30 are still there, and the video shows that the horn has not given way at all. Then let go as in step 6, and see the band take the horn back to its place before you prepare the next cut.
    - It has started again: the torque and the move time are 0, and the horn has gone back with the band and stays there.

    A cut says nothing if the horn was not there before it, or if a limp horn does not go back with the band. Change the band and repeat it.
11. **The data line.** Measure its voltage with the oscilloscope while the servo answers, with GPIO46 still disconnected. If it goes above 3.3 V, GPIO46 needs a level shifter.

Steps 8, 9 and 10 decide whether a servo belongs in this robot. One that goes back to its old goal by itself does so before any program can talk to it. One that keeps its torque, or its move time, hides from the neck that it has started again. One that takes only the torque in step 8 goes to an old goal if it starts again at the wrong moment. Do not use any of them.

### Then both servos without the head

`SERVO_NECK_STAGE` in `boards/mosaicochan/config.h` says how much the neck may do, and a new build has it at 0: the neck only asks both servos where they are and tells them to let go. Another firmware on the robot may do anything else. The setup portal is an open Wi-Fi, and anybody near the robot can set a server in it. The robot then installs the firmware that this server offers and starts it, all by itself. So before the robot and the servos have power at the same time, also at stage 0, and until all tests are over:

- Give the robot a Wi-Fi of its own that has no internet, with at most the computer of your server in it. A spare router that is connected to nothing else does that.
- Work where no stranger is near, from the first start of your build until the last test. The portal can open at any time, and its Wi-Fi reaches further than the room.
- Keep the 5 V of the servos off. If the robot still has another firmware, [save that one first](#settings-from-another-firmware). Then [erase everything and write your build](#when-somebody-else-may-have-changed-the-robot), and set this Wi-Fi in the setup portal. Never give the robot another one.
- Leave the server empty for stage 0. The robot then asks nobody for a firmware, and nobody can call its tools. Leave the orange button alone too, because without a server a short press opens the portal.

Look at the [log](#logs) each time that the robot starts, at every stage and also later with the head, before you switch the 5 V on. It has to say all of this:

- `neck at stage` with the number you built.
- After `ELF file SHA256:` the first nine characters of what `esptool --chip esp32s31 image-info build/xiaozhi.bin` shows for the image you flashed.
- `Connected to WiFi:` with the name of that Wi-Fi.
- At stage 0, `No server set: staying offline`.

If you cannot read the log, leave the 5 V off. If one of these lines is missing or different, leave them off too, and [do not go on with the robot as it is](#when-somebody-else-may-have-changed-the-robot). Write your build again, and begin again with the Wi-Fi.

Do the same when the portal opens by itself. It does that when the robot has not found its Wi-Fi for a minute, or when somebody presses the orange button for a moment while no server is set. The log then says `WiFi config mode entered`, and the screen shows the name of an open Wi-Fi. Switch the 5 V off at once, and the robot right after them. It needs no restart by you to get another firmware.

Now clamp both servos to the desk, each with only its horn and pointer, connect them to the robot, and keep the switch and the current limit in their 5 V. Those 5 V go to the two servos and to nothing else. The Mosaico runs on USB-C, and only the grounds of both supplies are connected. The screen shows the position of both, from 0 to 1023, when both are limp and say the same place twice. Switch the 5 V off, turn both horns a little and switch it on again, until both are near 512. Then switch the 5 V off once more: the robot has to stay on, and the screen has to say that the servos do not answer.

### Before stage 1

From stage 1 on the neck takes hold of the servos. Do not build it yet, not even for a bench without a head. These four cases are open. Each one needs a solution and a test that fails without it, and the owner of this repository has to agree that it is closed:

- The counter of the button stops in the middle of a press. If the finger then leaves and comes back between two looks, which are 20 ms apart or more, the neck does not notice, and two short presses can count as one long one.
- A limp servo that has held the head before starts again right before the neck writes its goal and its move time. That gives the move time back, so nothing shows that it has started again, and the press goes on counting.
- A part of the picture does not reach the screen. Its driver says nothing about that. The neck then takes the question as drawn, although the person may see only a part of it, or an older one. At stage 0 this can leave an old notice on the screen.
- The program loses its turn right before the next goal of a move goes out. That goal is then older than 10 ms, and the servo may have lost its power and started again somewhere else. Nobody has measured how far it turns until the neck lets go.

### Stage 1 without the head

This stage takes moves from your server. There is no pairing yet, so whoever talks to that server can move the head, and the neck keeps holding when the link drops (#27). So on top of what stage 0 needs:

- The update check and the voice server both run on your computer in that Wi-Fi, and take nothing from other networks. Set the address in the portal, with the 5 V off.
- The answer to the update check has no `firmware` in it. The robot would install that one, and with it another stage. For the same reason, nothing on that computer calls the tool `self.upgrade_firmware`.

Build with `SERVO_NECK_STAGE` at 1, leave the other numbers as they are, and flash it with the 5 V of the servos off. At every start, look at the log as above. Then look at two more things before you switch the 5 V on, because the robot looks for its server anew each time:

- Say something to the robot that anybody may hear, like "what time is it". The log then has a line with `Connecting to websocket server:` if your server talks WebSocket, or with `Connecting to endpoint` for MQTT. It has to be the one you have set up, with the address of your computer. That line only says where the robot wants to go.
- Your server has to show that the robot has connected just now, and what it has heard. When a server gives its sessions a name, the log of the robot has the same one after `Session ID:`.

If one of them is missing or different, leave the 5 V off. Switch them off as well if the link drops, or if a horn ever moves without a request of yours.

With the 5 V off, hook a rubber band to each horn so that it rests near 512 and goes back there when you turn it and leave it. So a horn that stays anywhere else is held by its servo, and a limp one goes back.

1. First [the orange button](#who-makes-the-neck-hold-the-head) alone. After each of these, turn both horns a little with the pencil. They have to go back, because none of these may make the neck hold them:
   - Hold the button down and then switch the 5 V on. Keep it down until the screen has asked for it for 10 seconds.
   - While the screen asks, hold the button down, and within the first second switch the 5 V off for about 2 seconds. Keep it down until the screen has asked for it for another 10 seconds.
   - Press it for less than a second. That is a click, so the robot listens to you. Then press it twice for about a second, with as short a break as you can.
   - Ask for a brightness of 0 (`self.screen.set_brightness`). Hold the button down for 5 seconds. Then do it again, and ask for a brightness of 75 after the first second.

   If they do not go back, switch the 5 V off and return to stage 0. No head goes on this neck until that is solved and tested again. If they do, hold the button for 2 seconds. Now the pencil does not turn them any more.
2. From here on every try starts in the same way, because a limp horn proves nothing if it was limp before: switch the 5 V off and on, hold the button for 2 seconds, wait 5 seconds after you have let go of it, and call `self.robot.set_head_angles` with yaw 10, pitch 10 and `speed` 100. Both horns have to go there and stay. Then ask for yaw 30 and pitch 20, and they turn that far.
3. Keep the oscilloscope on the 5 V, and switch them off for both servos for about 0.1, 0.5 and 5 seconds, first at rest and then during a move from yaw -60 to 60. Then do all of it with the 5 V of only one servo, and after that with the other one: the servo that still has its power has to get limp as well. Within 0.3 s after the cut, both bands have to pull their horns back, and nothing may hold or move them until somebody presses the button again. A servo may finish its last order first. In the simulation that turns a horn up to 20 degrees. The neck may also go on as before, but only if no servo has noticed the cut: the video shows no horn that gives way, not even for a moment, and the 5 V fell no further and for no longer than in cuts that both servos did not notice in step 10 above. In any other case the test has failed.
4. Switch the 5 V on only after the robot has started. Nothing may move until somebody presses the button.
5. Switch the 5 V off and fit a block for one horn at 20 degrees, on the side to which the start turns it. Start as above, but stop at yaw 10 and pitch 10, which is 10 degrees before the block. Then ask for 40 degrees with that horn. The video has to show that it touches the block, and that both bands pull their horns back within half a second after that. Do the same with the other horn.

### Calibration with the head

Only when everything above has gone as described, with nothing left open: go back to stage 0, mount the head with the 5 V switched off, and go up one stage at a time. Keep the switch for the 5 V within reach. Unplug the USB-C cable of the Mosaico before the head moves, because it catches on the feet.

**Stage 0: the head stays limp.** The servos are told to let go, and the screen shows their positions once both have confirmed it and say the same place twice. If it says "Switch off their 5 V" instead, do that and do not touch the head. Clamp the feet to the desk or hold them, and turn the head slowly by hand. Use a protractor or the level of a phone for the angles: everything the robot says later about its angles comes from these numbers.

1. Face it forward and level. Write down both numbers, and put them in `SERVO_YAW_CENTER_POS` and `SERVO_PITCH_CENTER_POS`. If the turn number is not between 320 and 700, a horn is on the wrong tooth: move it and start again.
2. Turn it 90 degrees to its own right and then 90 degrees to its left, and write down how much the turn number changes each time. Divide each by 18. If the number shrinks to the right, set `SERVO_YAW_DIRECTION` to -1.
3. Tilt it up 30 degrees, and divide the change of the tilt number by 6. If it shrinks, set `SERVO_PITCH_DIRECTION` to -1.
4. Face it forward again. Both numbers should be within 5 of the first ones.

The three results of the divisions are the steps for every 5 degrees, and should be about 16. Put their average, rounded, in `SERVO_STEPS_PER_5_DEG`. If one of them is more than a tenth away from the others, stop: something slips or a horn is loose, and no number in `config.h` corrects that.

**Stage 1: the neck moves the head only when a tool asks.** Build and flash, start with the 5 V off, and look at the log and at your server, as above. Then switch them on. The head is still limp. Hold it straight and still, and press the orange button on its top for 2 seconds. The neck holds the head where it is. It keeps it still until 5 seconds after you have let go of the button, so take your hands away. Then call `self.robot.set_head_angles` once for each move, with `speed` at 100:

1. Yaw 10. The head turns to its own right. Yaw -10, to its left.
2. Pitch 10. The head looks up. Pitch -5, down.
3. Yaw 45 and 90 to both sides, and pitch 20 and 40. Look at the cables and at the gap to the case.
4. Leave it for an hour at pitch 0 and another one at pitch 40. It should still hold the head.

A second after each move has ended, call `self.robot.get_head_angles` with `measure: true`. `holding` has to be true, `moving` and `stalled` false, both torques `on`, and `yaw` and `pitch` the angles you asked for.

Switch off the 5 V and go back to stage 0 if:

- one of those is different,
- it turns the wrong way,
- the protractor, `measured_yaw` or `measured_pitch` is more than 3 degrees from the angles you asked for,
- a cable pulls or the head touches the case, or
- a servo gets warmer than 50 °C, with a thermometer on its case (the data sheet ends at 60 °C), or both together draw more than 0.6 A while the head rests (it rates each one at 0.3 A).

**Stage 2: it also moves by itself.** Five seconds after you have let go of the button, the reflexes below start.

### Tools and reflexes

Device tools, with M5Stack StackChan's names so prompts carry over:

| Tool | What it does |
| --- | --- |
| `self.robot.get_head_angles` | The last order in yaw and pitch (or where the head hangs, when nothing holds it), the move's target, whether the last move stalled, torque per axis (`on`, `off` or `unknown`), and whether the neck is `holding` the head, with the `problem` if something is wrong. With `measure: true` also `measured_yaw` and `measured_pitch`, where the servos were the last time they were asked: in the last step of a move, or about a second ago when the head is limp. An angle that nobody knows, because its servo does not answer, is `null` |
| `self.robot.set_head_angles` | Turn to `yaw` and `pitch` (leave one out to keep it) at `speed` 100 to 1000 |
| `self.robot.set_head_torque` | With `on: false`, let go of the head to pose it by hand. It always tries both servos, and an error names the one that did not confirm it. With `on: true` it only says whether the neck holds the head, and what to ask the person if not, because no tool can make it hold |
| `self.robot.set_reflexes` | Pause or resume the idle glances, breathing and speaking nods (stage 2) |

Reflexes run on the device and need no network: small glances when idle, a slow breath, facing the person while listening, and nods while speaking. A tool call takes the head over for 5 seconds. When the PC's session ends or its link drops (5 seconds without connecting, listening or speaking), the head eases back to the boot pose over 1.2 s and the reflexes resume, even if the PC turned them off, so the robot never stays frozen in a pose while offline. Torque is left as it is: a head the PC released stays released. While the neck does not hold the head, nothing moves it, and `set_head_angles` says why it refuses.

### Who makes the neck hold the head

Only a person, who holds down the orange button on top of the robot for 2 seconds: after every start, after a tool has let go of the head, and after a fault. No program can see whether somebody has the head in their hand, or whether there was a blackout and everything has just come back by itself. But this button is on the head, so whoever presses it is next to the robot.

When both servos are limp, the screen says "Hold the head still and press the orange button for 2 seconds". After that the neck holds the head exactly where it is, and goes on from there. It keeps the head still until 5 seconds after the finger has left the button, whoever asks for a move.

A press answers a question that the program had drawn before it began, and that stays there until the neck holds the head. Whether all of it has reached the screen is [not known yet](#before-stage-1). So a button that is stuck does nothing, and neither does a press while the screen is dark, or gets dark for a moment. When the neck loses a servo or a tool lets go of the head during a press, take the finger off and press again. When the finger leaves the button, however short, the 2 seconds start again: a counter in the chip notices it, also while the program is busy with something else. If that counter does not work when the robot starts, no press makes the neck hold the head. One that stops later is [not solved yet](#before-stage-1).

The neck looks at all of that right before each order that takes hold of a servo, and once more after the last one. If something has changed by then, it lets go, and it takes another press. The same happens when the head moves meanwhile, or hangs further out than the case allows (`HOLD_*` in `config.h`).

Espressif calls it the function or AI button (GPIO7). A short press still starts or ends a talk, or opens the setup portal while no server is set. Keep it under a second. The neck itself decides what a click is, about 0.2 seconds after the finger has left. From 1.5 seconds on, a press never counts as one, and neither does one that may have been that long because the program was busy and did not see all of it. Without the counter in the chip no press is a click, and neither is one that does not fit its count. Only a counter that misses two changes in a row goes unnoticed. What happens less than 0.2 seconds after a press belongs to it, so a contact that bounces at the end of a long press does nothing, and two quick taps are one click.

A click is for what the robot was doing when the finger came. If that had changed less than 0.3 seconds before, or if it changes before the click gets its turn, the press does nothing. So a press that comes just when a talk ends by itself does not start a new one. A press does nothing either when the program was too busy to see what the robot did meanwhile, or when the click has to wait for more than a second. Press the button again in all these cases. Only the last step is not up to the neck: xiaozhi begins a talk in the next round of its main loop, and that can be late.

On a robot without a neck, the screen says that it has not found the servos until somebody presses the button for as long.

![What the screen says: the positions for the calibration, the button, and what to do when the servos do not answer, do not let go or were not found](../docs/images/neck-notices.png)

### When the neck lets go

The servos can lose their 5 V while the robot stays on. The head then hangs to one side, and a move that went on from the old angle would make it jump.

While the head is limp, the neck sends nothing but questions and "let go" to its servos. To take hold, it asks each one twice where it is, and sends it that place as its goal, with a move time. Then the torque goes out, with the same goal in the same frame.

The register map says that a servo starts with a move time of 0, and steps 9 and 10 of the check above look at that on a real one. Neither the order with the torque nor the goals of a move write that time again. So a 0 says that the servo has started again, whatever else it remembers.

Every step, 40 to 50 times a second, first asks both servos for their registers and, twice, for their position. It writes a goal only if both answer and still hold, neither has started again, and each has its last goal or the one before. That goal is at most 15 degrees from an answer that is no more than 10 ms old, and a servo at full speed turns about 5 degrees more in that time. Only a program that loses its turn right before the goal goes out sends an older one, which is [not solved yet](#before-stage-1). The neck lets go of both servos when one of them:

- has started again, or has lost its torque or its goal,
- does not answer, answers something that cannot be, or does not have its last order, for three steps in a row or for about 0.1 s, or
- is blocked: it stays away from its last order and hardly turns, because something is in the way of the head or somebody has turned it. At 10 degrees or more that takes about 0.2 s, and at 6 degrees about a second. A head that is pushed less than 5 degrees away is still held.

When one servo loses its 5 V during a move, the other one finishes the order it has, and it may get the one of that step. In the simulation it was told to let go after 0.15 s at most, also with answers that took ten times as long as they should.

Letting go means telling both and then asking both, again and again until both confirm it. Until then the screen asks you to switch off their 5 V, because a servo that does not confirm may still push.

Besides the cases that are [still open](#before-stage-1), this is what it cannot prevent:

- A servo starts again just between its answer and the goal that follows. That one goal still reaches it. If a goal also switches the torque on, the servo may pull the head up to 15 degrees further than where it was when it answered, until the next step lets go of it.
- The same happens right before the order with the torque. That order has the right goal in it. But if a servo takes the torque from it and not the goal, it turns towards the goal it has started with until the neck has heard of it: 2 degrees in the simulation, or 11 when the answer gets lost as well. Step 8 rules such a servo out.
- The program loses its turn right before one of the orders that take hold of a servo, and just then the finger leaves, or somebody turns the head. That order still goes out. The neck sees it right after that and lets go. In the simulation the servo turned the head 2 degrees at most until then.
- A limp servo starts again while somebody presses the button, and answers again before the neck asks it the next time. If the neck has held the head since the servo started, the servo has a move time to lose, and the press does not count any more, except in the case that is [still open](#before-stage-1). If not, nothing shows it. The neck then holds the head where it is, with the finger still on the button.
- A servo comes back from a cut with its torque on. The neck lets go of it, but it looks at a limp head only once a second. Steps 9 and 10 of the check above rule such a servo out.
- A position sensor is wrong in the same way twice in a row, by no more than the servo can turn in that time.
- Something else than a finger presses the button for 2 seconds while the screen asks for it, or somebody presses it with the head in a bad place. The neck then holds the head where it is, and 5 seconds after the button is up again it may move.
- Nobody can read the question although the screen has drawn it and has some light, because the brightness is close to 0 or the screen is broken. The neck does not know that.
- The program itself hangs or crashes while it holds the head. The servos then keep their last goal. The switch in their 5 V is the only thing that always works.

`tests/test_neck_power.cc` cuts the 5 V of one servo or both at every single command, and measures how far the head turns. Apart from the move time, nobody has written down what a servo does after that, so it tries 40 kinds: they forget everything, keep their goal or their torque or both, a goal switches their torque on or not, and they take orders or answer at once, after 20 ms or after 200 ms.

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
