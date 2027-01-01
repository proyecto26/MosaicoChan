#ifndef MOSAICOCHAN_CONFIG_H
#define MOSAICOCHAN_CONFIG_H

#include <driver/gpio.h>
#include <driver/spi_master.h>
#include <driver/uart.h>

// ESP-Mosaico has an ES8311 codec at 7-bit I2C address 0x19. esp_codec_dev
// uses the 8-bit address form for this device.
#define AUDIO_INPUT_SAMPLE_RATE 24000
#define AUDIO_OUTPUT_SAMPLE_RATE 24000
#define AUDIO_CODEC_ES8311_ADDR (0x19U << 1)

#define AUDIO_I2S_GPIO_MCLK GPIO_NUM_54
#define AUDIO_I2S_GPIO_BCLK GPIO_NUM_37
#define AUDIO_I2S_GPIO_WS GPIO_NUM_49
#define AUDIO_I2S_GPIO_DOUT GPIO_NUM_52
#define AUDIO_I2S_GPIO_DIN GPIO_NUM_40
#define AUDIO_CODEC_PA_PIN GPIO_NUM_45

// The primary I2C bus is revision-dependent; the board class selects these
// after reading eFuse USER_DATA.
#define I2C_SDA_V1_0 GPIO_NUM_0
#define I2C_SCL_V1_0 GPIO_NUM_1
#define I2C_SDA_V1_2 GPIO_NUM_56
#define I2C_SCL_V1_2 GPIO_NUM_3

// BQ27220 fuel gauge on the primary, revision-dependent I2C bus.
#define BATTERY_BQ27220_I2C_ADDR 0x55
#define BATTERY_I2C_SPEED_HZ (400 * 1000)

// CO5300 480x480 QSPI display. v1.2 swaps SCLK and RESET.
#define DISPLAY_QSPI_HOST SPI2_HOST
#define DISPLAY_QSPI_CS GPIO_NUM_50
#define DISPLAY_QSPI_SCLK_V1_0 GPIO_NUM_44
#define DISPLAY_QSPI_RST_V1_0 GPIO_NUM_42
#define DISPLAY_QSPI_SCLK_V1_2 GPIO_NUM_42
#define DISPLAY_QSPI_RST_V1_2 GPIO_NUM_44
#define DISPLAY_QSPI_D0 GPIO_NUM_36
#define DISPLAY_QSPI_D1 GPIO_NUM_51
#define DISPLAY_QSPI_D2 GPIO_NUM_35
#define DISPLAY_QSPI_D3 GPIO_NUM_9

#define DISPLAY_WIDTH 480
#define DISPLAY_HEIGHT 480
#define DISPLAY_OFFSET_X 0
#define DISPLAY_OFFSET_Y 0
#define DISPLAY_MIRROR_X false
#define DISPLAY_MIRROR_Y false
#define DISPLAY_SWAP_XY false

// Keep top status icons clear of the display's rounded corners.
#define DISPLAY_TOP_BAR_HORIZONTAL_INSET (DISPLAY_WIDTH / 10)

#define TOUCH_INT_PIN GPIO_NUM_6

// Application AI button; the ROM BOOT button is GPIO61.
#define AI_BUTTON_GPIO GPIO_NUM_7

// Board power rails. VCC_PW is active low. CODEC_PW only exists on v1.0.
#define POWER_VCC_3V3_GPIO GPIO_NUM_60
#define POWER_CODEC_3V3_V1_0_GPIO GPIO_NUM_56
#define POWER_SHUTDOWN_GPIO GPIO_NUM_57

// The status LED is active low and only present on v1.0.
#define STATUS_LED_V1_0_GPIO GPIO_NUM_3

// The optional CameraBoard is supported in the left expansion slot only. Its
// EEPROM is at 0x50 when GPIO14 is held low; the right slot must remain at
// 0x51 while the left descriptor is read.
#define CAMERA_EEPROM_I2C_ADDR 0x50
#define CAMERA_EEPROM_ADDR_SELECT_LEFT_GPIO GPIO_NUM_14
#define CAMERA_EEPROM_ADDR_SELECT_RIGHT_GPIO GPIO_NUM_39

// CameraBoard OV3640 DVP interface. GPIO33 is shared with USB Serial/JTAG,
// so camera builds use the UART console.
#define CAMERA_PIN_D0 GPIO_NUM_16
#define CAMERA_PIN_D1 GPIO_NUM_15
#define CAMERA_PIN_D2 GPIO_NUM_33
#define CAMERA_PIN_D3 GPIO_NUM_4
#define CAMERA_PIN_D4 GPIO_NUM_14
#define CAMERA_PIN_D5 GPIO_NUM_12
#define CAMERA_PIN_D6 GPIO_NUM_18
#define CAMERA_PIN_D7 GPIO_NUM_13
#define CAMERA_PIN_VSYNC GPIO_NUM_55
#define CAMERA_PIN_HREF GPIO_NUM_19
#define CAMERA_PIN_PCLK GPIO_NUM_17
#define CAMERA_PIN_XCLK GPIO_NUM_NC
#define CAMERA_PIN_RESET GPIO_NUM_53
#define CAMERA_PIN_PWDN GPIO_NUM_48
#define CAMERA_FLASH_GPIO GPIO_NUM_34
#define CAMERA_SCCB_FREQ_HZ (100 * 1000)

// On v1.0 this is shared with the mainboard I2C0 bus. v1.1/v1.2 require a
// dedicated bus because their mainboard I2C is routed to GPIO56/GPIO3.
#define CAMERA_I2C_PORT_V1_2 I2C_NUM_1
#define CAMERA_I2C_SDA GPIO_NUM_0
#define CAMERA_I2C_SCL GPIO_NUM_1

// ---------------------------------------------------------------- MosaicoChan neck

// Two Feetech SCS0009 servos on one half-duplex bus through the right slot (H1).
// UART0 (GPIO58/59) stays the console.
#define SERVO_UART_NUM UART_NUM_1
#define SERVO_BAUDRATE 1000000
#define SERVO_TX_PIN GPIO_NUM_47
#define SERVO_RX_PIN GPIO_NUM_46
// The dock joins TX to the data line through 1 kOhm and wires RX straight to
// it, so RX hears our own frames. Set to 0 if the wiring changes.
#define SERVO_BUS_ECHO 1
#define SERVO_YAW_ID 1    // pan
#define SERVO_PITCH_ID 2  // tilt

// Calibration. Measure these on your robot, as "Neck" in firmware/README.md
// explains: the centre is the raw position (0..1023) where the head looks
// straight ahead and level, and the direction is -1 when the number shrinks
// while the head turns to its right (yaw) or looks up (pitch). Steps per degree
// use M5's 0.3125 deg/step (16 steps per 5 degrees) until it is measured.
#define SERVO_YAW_CENTER_POS 512
#define SERVO_PITCH_CENTER_POS 512
#define SERVO_YAW_DIRECTION 1
#define SERVO_PITCH_DIRECTION 1
#define SERVO_STEPS_PER_5_DEG 16
// How much the neck may do. Go up one stage at a time, as "Neck" in
// firmware/README.md explains. Its part "Before stage 1" says what is still open:
// until that is solved, leave this at 0. With the wrong numbers above, the first
// movement can push the head against the case.
//   0  The head stays limp. The screen shows the position of both servos, to
//      measure the numbers above.
//   1  After a long press of the button the neck holds the head, and moves it
//      only when a tool asks for it.
//   2  It also moves by itself: it glances around, breathes and nods.
#ifndef SERVO_NECK_STAGE
#define SERVO_NECK_STAGE 0
#endif

// Angle limits in degrees, clamped where a tool call arrives and again where a
// position is written to the servo. Positive pitch looks up. On the case models
// the shell touches the back bracket at 47 and has 0.3 mm left at 45, so pitch
// stops at 40, with more than 1 mm left.
#define SAFE_YAW_MIN -90
#define SAFE_YAW_MAX 90
#define SAFE_PITCH_MIN -5
#define SAFE_PITCH_MAX 40

// Where the neck may take hold of a limp head. It can hang a little past the
// limits above, until the printed parts stop it (about -15 and 47 on the case
// models), and the first move brings it back. Further out the calibration is
// wrong or a horn has slipped, so the neck refuses.
#define HOLD_YAW_MIN -100
#define HOLD_YAW_MAX 100
#define HOLD_PITCH_MIN -18
#define HOLD_PITCH_MAX 50

#define BOOT_INIT_YAW_DEG 0
#define BOOT_INIT_PITCH_DEG 0

// When the PC's session ends or its link drops (the robot has not been
// connecting, listening or speaking for this long), the head eases back to the
// boot pose over HEAD_REST_MOVE_MS and the reflexes resume, so it does not keep
// holding a pose or stay frozen with reflexes off. Torque is left as it is:
// the robot keeps breathing offline, and it never turns torque on by itself.
#define HEAD_REST_AFTER_SESSION_MS 5000
#define HEAD_REST_MOVE_MS 1200

// ---------------------------------------------------------------- MosaicoChan head sensors

// MPR121 touch pads, APDS-9960 proximity (for waves) and PN532 NFC on the
// right slot's I2C pins, SDA GPIO0 and SCL GPIO1, at 400 kHz. On v1.1/v1.2
// that is the I2C_NUM_1 bus the camera code already opens; on v1.0 it is the
// mainboard bus, where the CST9220 touch screen holds 0x5A.
#define HEAD_I2C_SPEED_HZ (400 * 1000)
#define HEAD_MPR121_ADDR_A 0x5A  // ADDR pin to GND; not usable on v1.0
#define HEAD_MPR121_ADDR_B 0x5B  // ADDR pin to 3.3 V
#define HEAD_MPR121_PADS 3       // electrodes 0..2 on the head
#define HEAD_APDS9960_ADDR 0x39
#define HEAD_PN532_ADDR 0x24

// Gesture timing. A pat is a touch shorter than HEAD_PAT_MAX_MS; pats closer
// than HEAD_PAT_MERGE_MS count as one event. A wave is the proximity reading
// rising above HEAD_WAVE_ON and falling below HEAD_WAVE_OFF within
// HEAD_WAVE_MAX_MS. Tune the proximity levels on the bench.
#define HEAD_PAT_MAX_MS 1500
#define HEAD_PAT_MERGE_MS 500
#define HEAD_WAVE_ON 60
#define HEAD_WAVE_OFF 25
#define HEAD_WAVE_MIN_MS 40
#define HEAD_WAVE_MAX_MS 1000
// The gesture task reads touch and proximity every HEAD_TOUCH_TICK_MS. The
// NFC task polls on its own every HEAD_NFC_POLL_MS and gives up on a read
// after HEAD_NFC_READ_TIMEOUT_MS. head_sensors.cc checks these against the
// 100 ms face-reaction budget of #8 at compile time.
#define HEAD_TOUCH_TICK_MS 20
#define HEAD_NFC_POLL_MS 50
#define HEAD_NFC_READ_TIMEOUT_MS 40
#define HEAD_NFC_REPEAT_MS 2000  // the same tag again within this is ignored
// On board v1.0 the sensors share the mainboard I2C bus with the touch screen
// and codec, and NFC polling there is not yet measured alongside touch and
// audio (#8). Keep NFC off on v1.0 until it is; set 1 to try it on the bench.
#ifndef HEAD_NFC_ON_V1_0
#define HEAD_NFC_ON_V1_0 0
#endif

#endif  // MOSAICOCHAN_CONFIG_H
