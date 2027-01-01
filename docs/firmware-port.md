# Firmware port: StackChan on the ESP-Mosaico

Last updated: 2027-01-01. Tracking issues: #6, #7, #8.

## Decision

MosaicoChan is a board folder for upstream [xiaozhi-esp32](https://github.com/78/xiaozhi-esp32), not a fork of M5Stack's StackChan firmware.

xiaozhi already ships two boards that together cover most of what MosaicoChan needs:

- `espressif/esp-mosaico`: the ESP-Mosaico on the ESP32-S31, with the 480x480 CO5300 display, CST9220 touch, ES8311 audio, BQ27220 battery gauge, camera in the left slot and ESP-SR wake word. It is marked as a preview board.
- `m5stack/stackchan` (since v2.6.0): two Feetech SCS0009 servos on one serial bus, with a clean-room MIT driver (`feetech_scs`, by necobit) and neck tools.

M5Stack's own StackChan firmware (`m5stack/StackChan`, v1.6.2) targets the ESP32-S3 and ESP-IDF 6.1, applies a 658-line patch to xiaozhi v2.5.2 and hardcodes 320x240 in about 35 files. Porting it would mean carrying that patch. Its reflex code (`firmware/main/stackchan/modifiers/`) is header-only and MIT, so we take it piece by piece instead.

## Versions

| Piece | Version | Why |
| --- | --- | --- |
| ESP-IDF | `master` at `7b9cc1ac`, then v6.2 | The Mosaico BSP needs 6.2. ESP-IDF 6.1 has the S31 only as a preview target. |
| xiaozhi-esp32 | `458be77` (main, 2026-12-13) | Has both boards above. Pinned in `firmware/scripts/fetch_xiaozhi.sh`. |
| ESP-SR | 2.4.7 (from xiaozhi) | S31 support since 2.4.4. One microphone, so no beamforming. |
| Toolchain | `riscv32-esp-elf` esp-15.2.0 | Installed by `install.sh esp32s31`. |

## Pins

The board revision is read from eFuse `USER_DATA` at boot. Production boards are v1.2. The early-maker v1.0 board differs in three places:

| Signal | v1.0 | v1.1 / v1.2 |
| --- | --- | --- |
| Internal I2C (touch 0x5A, codec 0x19, gauge 0x55) | GPIO0 / GPIO1 | GPIO56 / GPIO3 |
| External I2C on H1 pins 16 and 14 | Same bus as internal | `I2C_NUM_1` on GPIO0 / GPIO1, shared with the slot EEPROMs (0x50, 0x51) and the camera SCCB |
| Display SCLK / RST | GPIO44 / GPIO42 | GPIO42 / GPIO44 |

MosaicoChan uses:

| Function | Pins | Notes |
| --- | --- | --- |
| Servo bus | UART1, TX GPIO47, RX GPIO46, 1 Mbaud | H1 pins 4 and 2. UART0 (GPIO58/59) stays the console. |
| Head sensors | External I2C, SDA GPIO0, SCL GPIO1, 400 kHz | MPR121 0x5A (0x5B on v1.0, where touch already uses 0x5A), APDS-9960 0x39, PN532 0x24. On v1.2, attach to the camera's `I2C_NUM_1` bus instead of opening a second master on the same pins. |
| Sensor power | 3.3 V output of the slot, enabled by driving GPIO60 low | Already done by the base board code. The servos have [their own 5 V supply](wiring.md#power) at the neck. |

The camera works only in the left slot (H2) and the dock takes the right slot (H1), so the Interaction Module and its WS2812 LEDs have no slot. LEDs, if wanted, go on a free H1 GPIO.

## SCS0009 bus

- Packet: `FF FF ID LEN INSTR PARAMS CHK`, with `LEN = params + 2` and `CHK = ~(ID + LEN + INSTR + params) & 0xFF`. 16-bit registers are big-endian.
- Registers: ID 0x05, torque enable 0x28 (off at power-up), goal position 0x2A (0 to 1023), goal time 0x2C (ms), goal speed 0x2E, EEPROM lock 0x30, present position 0x38, moving 0x42.
- Both servos ship as ID 1. Connect one at a time and move one to ID 2: write 0 to 0x30, the new ID to 0x05, then 1 to 0x30.
- The bus also reaches the [base connector](wiring.md#base-connector). Keep the servos in a list by ID (1 pan, 2 tilt, 3 and up for add-ons) and ping them at boot, so a new base does not need a new driver.
- The dock joins TX to the data line through 1 kOhm and wires RX straight to it, so RX hears every byte we send before the servo answers. M5's board does not, which is why xiaozhi's driver has no echo handling. Our driver reads back and drops the echo.
- The SCS0009 remembers its last set-point across an ESP32 reset but not across its own power cycle, so at boot the neck reads where each servo is and holds it there before moving.

## Open hardware questions

These need one bench session with the BaseBoard v1.2 schematic, a multimeter and a logic analyser:

1. The voltage the SCS0009 drives on its data line. Its [datasheet](https://files.seeedstudio.com/products/Feetech/SCS0009-Specifications.pdf) reads 2 to 5 V as high, so the 3.3 V of GPIO47 is enough, but it does not give the level of the answer. The [test of each servo](../firmware/README.md#first-each-servo-alone) measures it. Above 3.3 V, or while nobody knows, GPIO46 needs [a buffer](wiring.md#servo-bus).
2. How much current the 5 V output of the slot can give. Nothing uses it: two servos can draw about 1.6 A at stall, so they have their own supply.
3. Whether GPIO0 or GPIO46 is a strapping pin on the S31, and what pull-ups the base board has on GPIO0/GPIO1.
4. Degrees per servo step. Sources say 0.293, 0.3125 or 0.195. The neck code uses M5's 0.3125 until the [calibration](../firmware/README.md#calibration-with-the-head) has measured it.
5. Whether the 3.3 V pin can supply the PN532 while it transmits.

## Sources

- xiaozhi-esp32 at `458be77`: `main/boards/espressif/esp-mosaico/` and `main/boards/m5stack/stackchan/`
- M5Stack StackChan at `8d3675f`: `firmware/main/stackchan/` and `firmware/main/hal/`
- ESP-Mosaico BSP v0.2.0 and the ESP-Mosaico user guides in `espressif/esp-dev-kits`
- SCS0009 register map from the Feetech SCSCL documentation and Waveshare's SC servo memory map
- MPR121, APDS-9960 and PN532 datasheets
