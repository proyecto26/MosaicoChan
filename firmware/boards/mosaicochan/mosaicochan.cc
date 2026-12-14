// MosaicoChan board for xiaozhi-esp32.
//
// Starts as a copy of main/boards/espressif/esp-mosaico/esp_mosaico.cc from
// xiaozhi-esp32 at the commit pinned in firmware/scripts/fetch_xiaozhi.sh
// (MIT, see LICENSE-xiaozhi.txt). Only the class name and log tag differ, so
// a diff against that file shows exactly what MosaicoChan adds.
#include "application.h"
#include "backlight.h"
#include "bq27220.h"
#include "button.h"
#include "codecs/es8311_audio_codec.h"
#include "config.h"
#include "display/lcd_display.h"
#include "esp_lcd_co5300.h"
#include "esp_lcd_touch_cst9220.h"
#include "esp_video.h"
#include "head_sensors.h"
#include "i2c_bus.h"
#include "led/gpio_led.h"
#include "lvgl_theme.h"
#include "mcp_server.h"
#include "neck_reflexes.h"
#include "ota.h"
#include "servo_neck.h"
#include "settings.h"
#include "wifi_board.h"

#include <driver/gpio.h>
#include <driver/i2c_master.h>
#include <driver/spi_master.h>
#include <esp_check.h>
#include <esp_efuse.h>
#include <esp_efuse_table.h>
#include <esp_log.h>
#include <esp_lvgl_port.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <hal/usb_serial_jtag_ll.h>

#include <cJSON.h>

#include <algorithm>
#include <cstdlib>
#include <cstring>

#define TAG "MosaicoChan"
#define LCD_OPCODE_WRITE_CMD (0x02ULL)

namespace {

enum class BoardVariant {
    kV1_0,
    kV1_2,
};

constexpr uint16_t HardwareVersion(uint8_t major, uint8_t minor) {
    return (static_cast<uint16_t>(major) << 8) | minor;
}

constexpr size_t kModuleEepromSize = 0x86;
constexpr int kModuleEepromTimeoutMs = 100;
constexpr size_t kModuleEepromDescCrcOffset = 0x34;
constexpr size_t kModuleEepromMfgCrcOffset = 0x3E;
constexpr size_t kModuleEepromParamCrcOffset = 0x84;
constexpr uint8_t kModuleTypeCamera = 0x07;

// Mosaico BSP's interim fixed-EDV profile, characterized for its 80 mAh cell.
static const parameter_cedv_t kBatteryCedv = {
    .full_charge_cap = 80,
    .design_cap = 80,
    .reserve_cap = 0,
    .near_full = 5,
    .self_discharge_rate = 20,
    .EDV0 = 3000,
    .EDV1 = 3410,
    .EDV2 = 3530,
    .EMF = 3670,
    .C0 = 115,
    .R0 = 968,
    .T0 = 4547,
    .R1 = 4764,
    .TC = 11,
    .C1 = 0,
    .DOD0 = 4147,
    .DOD10 = 4002,
    .DOD20 = 3969,
    .DOD30 = 3938,
    .DOD40 = 3880,
    .DOD50 = 3824,
    .DOD60 = 3794,
    .DOD70 = 3753,
    .DOD80 = 3677,
    .DOD90 = 3574,
    .DOD100 = 3490,
};

static const gauging_config_t kBatteryGauging = {
    .CCT = true,
    .SC = true,
    .FCC_LIM = true,
    .FC_FOR_VDQ = true,
    .IGNORE_SD = true,
};

uint16_t Crc16(const uint8_t* data, size_t length) {
    uint16_t crc = 0xFFFF;
    for (size_t i = 0; i < length; ++i) {
        crc ^= data[i];
        for (int bit = 0; bit < 8; ++bit) {
            crc = (crc & 1U) ? static_cast<uint16_t>((crc >> 1) ^ 0xA001U)
                             : static_cast<uint16_t>(crc >> 1);
        }
    }
    return crc;
}

uint16_t ReadLe16(const uint8_t* data) {
    return static_cast<uint16_t>(data[0]) | (static_cast<uint16_t>(data[1]) << 8);
}

bool IsCameraModuleDescriptor(const uint8_t* descriptor) {
    return std::memcmp(descriptor, "ESP", 3) == 0 && descriptor[3] == kModuleTypeCamera &&
           ReadLe16(descriptor + kModuleEepromDescCrcOffset) ==
               Crc16(descriptor, kModuleEepromDescCrcOffset) &&
           ReadLe16(descriptor + kModuleEepromMfgCrcOffset) ==
               Crc16(descriptor + 0x36, kModuleEepromMfgCrcOffset - 0x36) &&
           ReadLe16(descriptor + kModuleEepromParamCrcOffset) ==
               Crc16(descriptor + 0x40, kModuleEepromParamCrcOffset - 0x40);
}

static const co5300_lcd_init_cmd_t kCo5300InitCommands[] = {
    {0x11, nullptr, 0, 600},
    {0xFE, (uint8_t[]){0x20}, 1, 0},
    {0x19, (uint8_t[]){0x10}, 1, 0},
    {0x1C, (uint8_t[]){0xA0}, 1, 0},
    {0xFE, (uint8_t[]){0x00}, 1, 0},
    {0xC4, (uint8_t[]){0x80}, 1, 0},
    {0x3A, (uint8_t[]){0x55}, 1, 0},
    {0x35, (uint8_t[]){0x00}, 1, 0},
    {0x53, (uint8_t[]){0x20}, 1, 0},
    {0x51, (uint8_t[]){0xFF}, 1, 0},
    {0x63, (uint8_t[]){0xFF}, 1, 0},
    {0x2A, (uint8_t[]){0x00, 0x00, 0x01, 0xDF}, 4, 0},
    {0x2B, (uint8_t[]){0x00, 0x00, 0x01, 0xDF}, 4, 0},
    {0x29, nullptr, 0, 600},
};

}  // namespace

class MosaicoBacklight : public Backlight {
public:
    MosaicoBacklight(esp_lcd_panel_io_handle_t panel_io, Display* display)
        : panel_io_(panel_io), display_(display) {}

protected:
    void SetBrightnessImpl(uint8_t brightness) override {
        DisplayLockGuard lock(display_);
        const uint8_t data[] = {static_cast<uint8_t>((255 * brightness) / 100)};
        const int command = (0x51 << 8) | (LCD_OPCODE_WRITE_CMD << 24);
        ESP_ERROR_CHECK_WITHOUT_ABORT(
            esp_lcd_panel_io_tx_param(panel_io_, command, data, sizeof(data)));
    }

private:
    esp_lcd_panel_io_handle_t panel_io_;
    Display* display_;
};

class MosaicoDisplay : public SpiLcdDisplay {
public:
    using SpiLcdDisplay::SpiLcdDisplay;

    void ShowMissingServos() {
        // Wi-Fi notifications and the final status share the top bar. Keep the
        // boot warning below it so both remain readable while the board connects.
        DisplayLockGuard lock(this);
        if (!lock || top_bar_ == nullptr) return;
        auto* warning = lv_label_create(lv_obj_get_screen(top_bar_));
        lv_label_set_text(warning, "Head servos not found");
        lv_obj_align(warning, LV_ALIGN_TOP_MID, 0, DISPLAY_HEIGHT / 6);
        lv_obj_delete_delayed(warning, 10000);
    }

    void SetupUI() override {
        SpiLcdDisplay::SetupUI();

        // Use dark on a fresh device, while preserving a user-selected theme.
        Settings settings("display", false);
        if (settings.GetString("theme").empty()) {
            auto* dark_theme = LvglThemeManager::GetInstance().GetTheme("dark");
            if (dark_theme != nullptr) {
                SetTheme(dark_theme);
            }
        }

        DisplayLockGuard lock(this);
        // Keep Wi-Fi, mute, and battery icons within the rounded-screen safe area.
        lv_obj_set_style_pad_left(top_bar_, DISPLAY_TOP_BAR_HORIZONTAL_INSET, 0);
        lv_obj_set_style_pad_right(top_bar_, DISPLAY_TOP_BAR_HORIZONTAL_INSET, 0);
    }
};

class MosaicoChanBoard : public WifiBoard {
private:
    BoardVariant variant_ = BoardVariant::kV1_0;
    i2c_bus_handle_t shared_i2c_bus_ = nullptr;
    i2c_master_bus_handle_t i2c_bus_ = nullptr;
    i2c_master_bus_handle_t camera_i2c_bus_ = nullptr;
    Button ai_button_;
    MosaicoDisplay* display_ = nullptr;
    MosaicoBacklight* backlight_ = nullptr;
    esp_lcd_touch_handle_t touch_ = nullptr;
    esp_lcd_panel_io_handle_t touch_io_ = nullptr;
    lv_indev_t* touch_indev_ = nullptr;
    lv_timer_t* touch_retry_timer_ = nullptr;
    lv_point_t touch_point_{};
    lv_indev_state_t touch_state_ = LV_INDEV_STATE_RELEASED;
    bool touch_recovery_logged_ = false;
    EspVideo* camera_ = nullptr;
    bq27220_handle_t battery_ = nullptr;
    // The neck. Null when the bus did not come up at all.
    ServoNeck* neck_ = nullptr;
    NeckReflexes* reflexes_ = nullptr;
    TaskHandle_t neck_task_ = nullptr;
    HeadSensors head_sensors_;
    bool head_sensors_ready_ = false;

    bool IsV1_0() const { return variant_ == BoardVariant::kV1_0; }

    esp_err_t DetectBoardVariant() {
        uint16_t version = 0;
        ESP_RETURN_ON_ERROR(
            esp_efuse_read_field_blob(ESP_EFUSE_USER_DATA, &version, sizeof(version) * 8), TAG,
            "read hardware version from eFuse failed");
        switch (version) {
            case HardwareVersion(1, 0):
                variant_ = BoardVariant::kV1_0;
                break;
            case HardwareVersion(1, 1):
            case HardwareVersion(1, 2):
                variant_ = BoardVariant::kV1_2;
                break;
            default:
                ESP_LOGE(TAG, "unsupported ESP-Mosaico hardware version 0x%04X", version);
                return ESP_ERR_NOT_SUPPORTED;
        }
        ESP_LOGI(TAG, "ESP-Mosaico v%u.%u detected", version >> 8, version & 0xFF);
        return ESP_OK;
    }

    void ConfigureOutput(gpio_num_t pin, int level, gpio_mode_t mode = GPIO_MODE_OUTPUT) {
        ESP_ERROR_CHECK(gpio_set_level(pin, level));
        const gpio_config_t config = {
            .pin_bit_mask = BIT64(pin),
            .mode = mode,
            .pull_up_en = GPIO_PULLUP_DISABLE,
            .pull_down_en = GPIO_PULLDOWN_DISABLE,
            .intr_type = GPIO_INTR_DISABLE,
        };
        ESP_ERROR_CHECK(gpio_config(&config));
    }

    void InitializeCameraFlash() {
        const gpio_config_t config = {
            .pin_bit_mask = BIT64(CAMERA_FLASH_GPIO),
            .mode = GPIO_MODE_OUTPUT,
            .pull_up_en = GPIO_PULLUP_ENABLE,
            .pull_down_en = GPIO_PULLDOWN_DISABLE,
            .intr_type = GPIO_INTR_DISABLE,
        };
        ESP_ERROR_CHECK(gpio_set_level(CAMERA_FLASH_GPIO, 1));
        ESP_ERROR_CHECK(gpio_config(&config));
    }

    void InitializePower() {
        ESP_ERROR_CHECK(DetectBoardVariant());
        ConfigureOutput(POWER_VCC_3V3_GPIO, 0);  // VCC_PW is active low.
        if (IsV1_0()) {
            ConfigureOutput(POWER_CODEC_3V3_V1_0_GPIO, 1);
        }
        ConfigureOutput(POWER_SHUTDOWN_GPIO, 1, GPIO_MODE_OUTPUT_OD);
        vTaskDelay(pdMS_TO_TICKS(10));
    }

    void InitializeI2c() {
        const i2c_config_t config = {
            .mode = I2C_MODE_MASTER,
            .sda_io_num = IsV1_0() ? I2C_SDA_V1_0 : I2C_SDA_V1_2,
            .scl_io_num = IsV1_0() ? I2C_SCL_V1_0 : I2C_SCL_V1_2,
            .sda_pullup_en = true,
            .scl_pullup_en = true,
            .master = {.clk_speed = BATTERY_I2C_SPEED_HZ},
            .clk_flags = 0,
        };
        shared_i2c_bus_ = i2c_bus_create(I2C_NUM_0, &config);
        if (shared_i2c_bus_ == nullptr) {
            ESP_LOGE(TAG, "create shared I2C bus failed");
            ESP_ERROR_CHECK(ESP_FAIL);
        }
        i2c_bus_ = i2c_bus_get_internal_bus_handle(shared_i2c_bus_);

        if (i2c_bus_ == nullptr) {
            ESP_LOGE(TAG, "get shared I2C master handle failed");
            ESP_ERROR_CHECK(ESP_FAIL);
        }
    }

    void InitializeBattery() {
        const bq27220_config_t config = {
            .i2c_bus = shared_i2c_bus_,
            .cfg = &kBatteryGauging,
            .cedv = &kBatteryCedv,
        };
        battery_ = bq27220_create(&config);
        if (battery_ == nullptr) {
            ESP_LOGW(TAG, "BQ27220 at 0x%02X not detected; battery reporting disabled",
                     BATTERY_BQ27220_I2C_ADDR);
            return;
        }
        const esp_err_t err = bq27220_seal(battery_);
        if (err != ESP_OK) {
            ESP_LOGW(TAG, "seal BQ27220 failed: %s; battery reporting disabled",
                     esp_err_to_name(err));
            ESP_ERROR_CHECK_WITHOUT_ABORT(bq27220_delete(battery_));
            battery_ = nullptr;
            return;
        }
        ESP_LOGI(TAG, "BQ27220 ready: %u mV", bq27220_get_voltage(battery_));
    }

    void InitializeButtons() {
        ai_button_.OnClick([this]() {
            auto& app = Application::GetInstance();
            const auto state = app.GetDeviceState();
            // With no server set the robot stays offline, so the button opens the
            // setup portal, where the server address is entered.
            if (state == kDeviceStateStarting ||
                (state == kDeviceStateIdle && Ota().GetCheckVersionUrl().empty())) {
                EnterWifiConfigMode();
                return;
            }
            app.ToggleChatState();
        });
    }

    void InitializeDisplay() {
        const gpio_num_t sclk = IsV1_0() ? DISPLAY_QSPI_SCLK_V1_0 : DISPLAY_QSPI_SCLK_V1_2;
        const gpio_num_t reset = IsV1_0() ? DISPLAY_QSPI_RST_V1_0 : DISPLAY_QSPI_RST_V1_2;
        const spi_bus_config_t bus_config = {
            .data0_io_num = DISPLAY_QSPI_D0,
            .data1_io_num = DISPLAY_QSPI_D1,
            .sclk_io_num = sclk,
            .data2_io_num = DISPLAY_QSPI_D2,
            .data3_io_num = DISPLAY_QSPI_D3,
            .data4_io_num = GPIO_NUM_NC,
            .data5_io_num = GPIO_NUM_NC,
            .data6_io_num = GPIO_NUM_NC,
            .data7_io_num = GPIO_NUM_NC,
            .max_transfer_sz = DISPLAY_WIDTH * DISPLAY_HEIGHT * sizeof(uint16_t),
            .flags = SPICOMMON_BUSFLAG_QUAD,
        };
        ESP_ERROR_CHECK(spi_bus_initialize(DISPLAY_QSPI_HOST, &bus_config, SPI_DMA_CH_AUTO));

        esp_lcd_panel_io_handle_t panel_io = nullptr;
        const esp_lcd_panel_io_spi_config_t io_config = {
            .cs_gpio_num = DISPLAY_QSPI_CS,
            .dc_gpio_num = GPIO_NUM_NC,
            .spi_mode = 0,
            .pclk_hz = 40 * 1000 * 1000,
            .trans_queue_depth = 10,
            .lcd_cmd_bits = 32,
            .lcd_param_bits = 8,
            .flags = {.quad_mode = true, .psram_dma_direct = true},
        };
        ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi(DISPLAY_QSPI_HOST, &io_config, &panel_io));

        co5300_vendor_config_t vendor_config = {
            .init_cmds = kCo5300InitCommands,
            .init_cmds_size = sizeof(kCo5300InitCommands) / sizeof(kCo5300InitCommands[0]),
            .flags = {.use_qspi_interface = true},
        };
        esp_lcd_panel_handle_t panel = nullptr;
        const esp_lcd_panel_dev_config_t panel_config = {
            .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB,
            .bits_per_pixel = 16,
            .reset_gpio_num = reset,
            .vendor_config = &vendor_config,
        };
        ESP_ERROR_CHECK(esp_lcd_new_panel_co5300(panel_io, &panel_config, &panel));
        ESP_ERROR_CHECK(esp_lcd_panel_reset(panel));
        ESP_ERROR_CHECK(esp_lcd_panel_init(panel));
        ESP_ERROR_CHECK(esp_lcd_panel_mirror(panel, DISPLAY_MIRROR_X, DISPLAY_MIRROR_Y));
        ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(panel, true));

        display_ = new MosaicoDisplay(panel_io, panel, DISPLAY_WIDTH, DISPLAY_HEIGHT,
                                      DISPLAY_OFFSET_X, DISPLAY_OFFSET_Y, DISPLAY_MIRROR_X,
                                      DISPLAY_MIRROR_Y, DISPLAY_SWAP_XY);
        backlight_ = new MosaicoBacklight(panel_io, display_);
        backlight_->RestoreBrightness();
    }

    static void RetryTouchRead(lv_timer_t* timer) {
        auto* board = static_cast<MosaicoChanBoard*>(lv_timer_get_user_data(timer));
        lv_indev_read(board->touch_indev_);
    }

    static void ReadTouch(lv_indev_t* indev, lv_indev_data_t* data) {
        auto& board = *static_cast<MosaicoChanBoard*>(lv_indev_get_user_data(indev));
        esp_lcd_touch_point_data_t points[CONFIG_ESP_LCD_TOUCH_MAX_POINTS] = {};
        uint8_t count = 0;
        esp_err_t err = esp_lcd_touch_read_data(board.touch_);
        if (err == ESP_OK) {
            err = esp_lcd_touch_get_data(board.touch_, points, &count,
                                         CONFIG_ESP_LCD_TOUCH_MAX_POINTS);
        }

        auto* retry = board.touch_retry_timer_;
        const bool retry_pending = !lv_timer_get_paused(retry);
        if (err == ESP_OK) {
            lv_timer_pause(retry);
            if (retry_pending && !board.touch_recovery_logged_) {
                ESP_LOGI(TAG, "CST9220 touch sample recovered after retry");
                board.touch_recovery_logged_ = true;
            }
            board.touch_state_ = count > 0 ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
            if (count > 0) {
                board.touch_point_.x = points[0].x;
                board.touch_point_.y = points[0].y;
            }
#if CONFIG_ESP_LCD_TOUCH_MAX_POINTS > 1 && LV_USE_GESTURE_RECOGNITION
            lv_indev_touch_data_t touches[2] = {};
            for (uint8_t i = 0; i < count && i < 2; ++i) {
                touches[i].state = LV_INDEV_STATE_PRESSED;
                touches[i].point.x = points[i].x;
                touches[i].point.y = points[i].y;
                touches[i].id = points[i].track_id;
                touches[i].timestamp = esp_timer_get_time() / 1000;
            }
            lv_indev_gesture_recognizers_update(indev, touches, 2);
            lv_indev_gesture_recognizers_set_data(indev, data);
#endif
        } else if (!retry_pending) {
            if (err != ESP_ERR_NOT_FINISHED) {
                ESP_LOGW(TAG, "CST9220 touch read failed: %s", esp_err_to_name(err));
            }
            // An unusable frame may consume the last IRQ, including a finger release.
            lv_timer_set_period(retry, LV_DEF_REFR_PERIOD);
            lv_timer_reset(retry);
            lv_timer_resume(retry);
        } else {
            lv_timer_set_period(retry, 250);
        }

        data->point = board.touch_point_;
        data->state = board.touch_state_;
    }

    void InitializeTouch() {
        const esp_lcd_touch_config_t touch_config = {
            .x_max = DISPLAY_WIDTH - 1,
            .y_max = DISPLAY_HEIGHT - 1,
            .rst_gpio_num = GPIO_NUM_NC,
            .int_gpio_num = TOUCH_INT_PIN,
            .levels = {.reset = 0, .interrupt = 0},
            .flags = {.swap_xy = false, .mirror_x = false, .mirror_y = false},
        };
        const esp_lcd_panel_io_i2c_config_t io_config = {
            .dev_addr = ESP_LCD_TOUCH_IO_I2C_CST9220_ADDRESS,
            .scl_speed_hz = 400 * 1000,
            .control_phase_bytes = 1,
            .dc_bit_offset = 0,
            .lcd_cmd_bits = 8,
            .lcd_param_bits = 8,
            .flags = {.disable_control_phase = true},
            .transaction_timeout_ms = 100,
        };
        esp_err_t err = esp_lcd_new_panel_io_i2c(i2c_bus_, &io_config, &touch_io_);
        if (err != ESP_OK) {
            ESP_LOGW(TAG, "create CST9220 panel IO failed: %s; continuing without touch",
                     esp_err_to_name(err));
            return;
        }
        err = esp_lcd_touch_new_i2c_cst9220(touch_io_, &touch_config, &touch_);
        if (err != ESP_OK) {
            ESP_LOGW(TAG, "initialize CST9220 failed: %s; continuing without touch",
                     esp_err_to_name(err));
            ESP_ERROR_CHECK(esp_lcd_panel_io_del(touch_io_));
            touch_io_ = nullptr;
            return;
        }
        if (DisplayLockGuard lock(display_); lock) {
            touch_retry_timer_ = lv_timer_create(RetryTouchRead, LV_DEF_REFR_PERIOD, this);
            if (touch_retry_timer_) {
                lv_timer_pause(touch_retry_timer_);
                const lvgl_port_touch_cfg_t port_config = {
                    .disp = lv_display_get_default(),
                    .handle = touch_,
                };
                touch_indev_ = lvgl_port_add_touch(&port_config);
                if (touch_indev_) {
                    lv_indev_set_user_data(touch_indev_, this);
                    lv_indev_set_read_cb(touch_indev_, ReadTouch);
                    return;
                }
                lv_timer_delete(touch_retry_timer_);
                touch_retry_timer_ = nullptr;
            }
        }
        ESP_LOGW(TAG, "register CST9220 touch input failed; continuing without touch");
        esp_lcd_touch_del(touch_);
        touch_ = nullptr;
        esp_lcd_panel_io_del(touch_io_);
        touch_io_ = nullptr;
    }

    void InitializeCameraI2c() {
        if (IsV1_0()) {
            camera_i2c_bus_ = i2c_bus_;
            return;
        }
        const i2c_master_bus_config_t config = {
            .i2c_port = CAMERA_I2C_PORT_V1_2,
            .sda_io_num = CAMERA_I2C_SDA,
            .scl_io_num = CAMERA_I2C_SCL,
            .clk_source = I2C_CLK_SRC_DEFAULT,
            .glitch_ignore_cnt = 7,
            .intr_priority = 0,
            .trans_queue_depth = 0,
            .flags = {.enable_internal_pullup = 1},
        };
        ESP_ERROR_CHECK(i2c_new_master_bus(&config, &camera_i2c_bus_));
    }

    bool DetectCameraModule() {
        ConfigureOutput(CAMERA_EEPROM_ADDR_SELECT_LEFT_GPIO, 0);
        ConfigureOutput(CAMERA_EEPROM_ADDR_SELECT_RIGHT_GPIO, 1);

        const i2c_device_config_t device_config = {
            .dev_addr_length = I2C_ADDR_BIT_LEN_7,
            .device_address = CAMERA_EEPROM_I2C_ADDR,
            .scl_speed_hz = CAMERA_SCCB_FREQ_HZ,
        };
        i2c_master_dev_handle_t eeprom = nullptr;
        esp_err_t err = i2c_master_bus_add_device(camera_i2c_bus_, &device_config, &eeprom);
        if (err != ESP_OK) {
            ESP_LOGW(TAG, "attach left expansion EEPROM failed: %s", esp_err_to_name(err));
            return false;
        }

        uint8_t descriptor[kModuleEepromSize] = {};
        const uint8_t offset = 0;
        // The I2C master API takes milliseconds and converts to ticks internally.
        err = i2c_master_transmit_receive(eeprom, &offset, sizeof(offset), descriptor,
                                          sizeof(descriptor), kModuleEepromTimeoutMs);
        const esp_err_t remove_err = i2c_master_bus_rm_device(eeprom);
        if (remove_err != ESP_OK) {
            ESP_LOGW(TAG, "detach left expansion EEPROM failed: %s", esp_err_to_name(remove_err));
        }
        if (err != ESP_OK) {
            ESP_LOGW(TAG, "read left expansion EEPROM at 0x%02X failed: %s; camera disabled",
                     CAMERA_EEPROM_I2C_ADDR, esp_err_to_name(err));
            return false;
        }
        if (!IsCameraModuleDescriptor(descriptor)) {
            ESP_LOGW(TAG, "left expansion descriptor is not a valid CameraBoard");
            return false;
        }
        ESP_LOGI(TAG, "CameraBoard detected in left expansion slot");
        return true;
    }

    void InitializeCamera() {
        InitializeCameraI2c();
        if (!DetectCameraModule()) {
            return;
        }

        // CameraBoard flash is active low; keep it off while streaming.
        // Use dedicated initialization to keep the internal pull-up enabled.
        InitializeCameraFlash();

        // Camera D2 is GPIO33, shared with USB Serial/JTAG. This build uses
        // the UART console, and JTAG must release the pad before DVP starts.
        usb_serial_jtag_ll_disable_intr_mask(USB_SERIAL_JTAG_LL_INTR_MASK);
        usb_serial_jtag_ll_phy_enable_pad(false);
        usb_serial_jtag_ll_enable_bus_clock(false);

        const esp_cam_ctlr_dvp_pin_config_t dvp_pins = {
            .data_width = CAM_CTLR_DATA_WIDTH_8,
            .data_io = {CAMERA_PIN_D0, CAMERA_PIN_D1, CAMERA_PIN_D2, CAMERA_PIN_D3, CAMERA_PIN_D4,
                        CAMERA_PIN_D5, CAMERA_PIN_D6, CAMERA_PIN_D7},
            .vsync_io = CAMERA_PIN_VSYNC,
            .de_io = CAMERA_PIN_HREF,
            .pclk_io = CAMERA_PIN_PCLK,
            .xclk_io = CAMERA_PIN_XCLK,
        };
        const esp_video_init_sccb_config_t sccb_config = {
            .init_sccb = false,
            .i2c_handle = camera_i2c_bus_,
            .freq = CAMERA_SCCB_FREQ_HZ,
        };
        const esp_video_init_dvp_config_t dvp_config = {
            .sccb_config = sccb_config,
            .reset_pin = CAMERA_PIN_RESET,
            .pwdn_pin = CAMERA_PIN_PWDN,
            .dvp_pin = dvp_pins,
            .xclk_freq = 0,
        };
        const esp_video_init_config_t video_config = {
            .dvp = &dvp_config,
        };
        camera_ = new EspVideo(video_config);
    }

    void InitializeTools() {
        if (camera_ == nullptr) {
            return;
        }

        McpServer::GetInstance().AddTool(
            "self.camera.set_flash", "Turn the CameraBoard flash on or off.",
            PropertyList({Property("enabled", kPropertyTypeBoolean)}),
            [this](const PropertyList& properties) -> ToolResult {
                const bool enabled = properties["enabled"].value<bool>();
                const esp_err_t err = gpio_set_level(CAMERA_FLASH_GPIO, enabled ? 0 : 1);
                if (err != ESP_OK) {
                    return std::unexpected("Failed to set CameraBoard flash: " +
                                           std::string(esp_err_to_name(err)));
                }
                return true;
            });
    }

    // ---------------------------------------------------------------- MosaicoChan neck

    static constexpr int kKeepAxis = -9999;  // StackChan's "leave this axis alone"

    void InitializeServoNeck() {
        neck_ = new ServoNeck();
        if (!neck_->Begin()) {
            delete neck_;
            neck_ = nullptr;
            ESP_LOGE(TAG, "servo bus did not start; the head will not move");
            return;
        }
        if (neck_->servos_found() < 2) {
            ESP_LOGE(TAG, "only %d of 2 head servos answered on UART%d (TX %d, RX %d)",
                     neck_->servos_found(), (int)SERVO_UART_NUM, (int)SERVO_TX_PIN,
                     (int)SERVO_RX_PIN);
            Application::GetInstance().Schedule([this]() {
                if (display_ != nullptr) {
                    display_->ShowMissingServos();
                }
            });
        }

        // Tick on its own task. StartMove is non-blocking so speech, the face and
        // touch keep running while the head moves.
        xTaskCreate(
            [](void* self) {
                auto* board = static_cast<MosaicoChanBoard*>(self);
                while (true) {
                    board->neck_->Tick();
                    vTaskDelay(pdMS_TO_TICKS(ServoNeck::MOTION_TICK_MS));
                }
            },
            "servo_neck", 3072, this, 4, &neck_task_);
        if (!neck_->StartMove(BOOT_INIT_YAW_DEG, BOOT_INIT_PITCH_DEG, 1500)) {
            // A servo that did not answer may be holding or not. Leave both
            // where they are rather than moving one around an unknown one.
            ESP_LOGW(TAG, "not centring the head: torque is not confirmed on both servos");
        }

        reflexes_ = new NeckReflexes(neck_);
        reflexes_->Start();
        InitializeNeckTools();
    }

    // Tool names and arguments match M5Stack StackChan's (firmware/main/hal/hal_mcp.cpp),
    // so prompts written for StackChan work unchanged.
    void InitializeNeckTools() {
        auto& mcp_server = McpServer::GetInstance();

        mcp_server.AddTool(
            "self.robot.get_head_angles",
            "Returns the head's yaw and pitch in degrees. Neutral is {yaw: 0, pitch: 0}; "
            "negative yaw is the robot's left, positive pitch looks up. yaw and pitch are the "
            "last angles the servos acknowledged; target_* is where the current move is going. "
            "With measure: true it also reads the servos (two bus reads) and returns "
            "measured_*, or null for a servo that did not answer. stalled means a move gave up "
            "because the servo stopped acknowledging. torque is on, off or unknown per axis.",
            PropertyList({Property("measure", kPropertyTypeBoolean, false)}),
            [this](const PropertyList& properties) -> ToolResult {
                if (neck_->servos_found() == 0) {
                    return std::unexpected("no head servo answered at boot; the head cannot move");
                }
                const bool measure = properties["measure"].value<bool>();
                int measured_yaw = INT32_MIN;
                int measured_pitch = INT32_MIN;
                if (measure) {
                    neck_->ReadMeasured(measured_yaw, measured_pitch);
                }
                cJSON* root = cJSON_CreateObject();
                cJSON_AddNumberToObject(root, "yaw", neck_->yaw_deg());
                cJSON_AddNumberToObject(root, "pitch", neck_->pitch_deg());
                cJSON_AddNumberToObject(root, "target_yaw", neck_->yaw_target_deg());
                cJSON_AddNumberToObject(root, "target_pitch", neck_->pitch_target_deg());
                if (measure) {
                    if (measured_yaw != INT32_MIN) {
                        cJSON_AddNumberToObject(root, "measured_yaw", measured_yaw);
                    } else {
                        cJSON_AddNullToObject(root, "measured_yaw");
                    }
                    if (measured_pitch != INT32_MIN) {
                        cJSON_AddNumberToObject(root, "measured_pitch", measured_pitch);
                    } else {
                        cJSON_AddNullToObject(root, "measured_pitch");
                    }
                }
                cJSON_AddBoolToObject(root, "moving", neck_->moving());
                cJSON_AddBoolToObject(root, "stalled",
                                      neck_->yaw_stalled() || neck_->pitch_stalled());
                cJSON* torque = cJSON_AddObjectToObject(root, "torque");
                cJSON_AddStringToObject(torque, "yaw", ServoNeck::TorqueName(neck_->yaw_torque()));
                cJSON_AddStringToObject(torque, "pitch",
                                        ServoNeck::TorqueName(neck_->pitch_torque()));
                return root;
            });

        mcp_server.AddTool(
            "self.robot.set_head_angles",
            "Turn the head. For natural interaction stay within +/- 45 degrees of yaw. "
            "Yaw " + std::to_string(SAFE_YAW_MIN) + " to " + std::to_string(SAFE_YAW_MAX) +
                " (negative is your left), pitch " + std::to_string(SAFE_PITCH_MIN) + " to " +
                std::to_string(SAFE_PITCH_MAX) +
                " (positive is up). Leave an axis out to keep it where it is. Speed 100 to "
                "1000, 150 is natural. Returns as soon as the move starts.",
            PropertyList({Property("yaw", kPropertyTypeInteger, kKeepAxis, kKeepAxis, SAFE_YAW_MAX),
                          Property("pitch", kPropertyTypeInteger, kKeepAxis, kKeepAxis,
                                   SAFE_PITCH_MAX),
                          Property("speed", kPropertyTypeInteger, 150, 100, 1000)}),
            [this](const PropertyList& properties) -> ToolResult {
                if (neck_->servos_found() == 0) {
                    return std::unexpected("no head servo answered at boot; the head cannot move");
                }
                if (!neck_->torque_on()) {
                    return std::unexpected(
                        "torque is not on for both servos; turn it on with "
                        "self.robot.set_head_torque first");
                }
                int yaw = properties["yaw"].value<int>();
                int pitch = properties["pitch"].value<int>();
                const int speed = properties["speed"].value<int>();
                if (yaw == kKeepAxis) yaw = neck_->yaw_deg();
                if (pitch == kKeepAxis) pitch = neck_->pitch_deg();
                yaw = std::clamp(yaw, SAFE_YAW_MIN, SAFE_YAW_MAX);
                pitch = std::clamp(pitch, SAFE_PITCH_MIN, SAFE_PITCH_MAX);

                // Speed is half a degree per second per unit: 150 turns 75 degrees a second.
                const int travel = std::max(std::abs(yaw - neck_->yaw_deg()),
                                            std::abs(pitch - neck_->pitch_deg()));
                const uint32_t duration_ms =
                    std::max<uint32_t>(120, static_cast<uint32_t>(travel * 2000 / speed));
                if (!neck_->StartMove(yaw, pitch, duration_ms)) {
                    return std::unexpected(
                        "torque is not on for both servos; turn it on with "
                        "self.robot.set_head_torque first");
                }
                reflexes_->NoteCommandedMove(yaw, pitch);
                return true;
            });

        mcp_server.AddTool(
            "self.robot.set_head_torque",
            "Hold the head in place, or let go of it so it can be posed by hand. Turning it "
            "back on holds wherever the head is. Both servos are always tried; if one does not "
            "answer, the error says which, and the head stays still until a later call "
            "succeeds on both.",
            PropertyList({Property("on", kPropertyTypeBoolean)}),
            [this](const PropertyList& properties) -> ToolResult {
                const bool on = properties["on"].value<bool>();
                const auto result = neck_->SetTorque(on);
                if (!result.ok()) {
                    std::string failed = !result.yaw_ok && !result.pitch_ok ? "yaw and pitch"
                                         : !result.yaw_ok                  ? "yaw"
                                                                           : "pitch";
                    return std::unexpected(
                        "the " + failed + " servo did not acknowledge torque " +
                        (on ? "on" : "off") + "; its torque state is unknown");
                }
                return on;
            });

        mcp_server.AddTool(
            "self.robot.set_reflexes",
            "Turn the head's idle glances, breathing and speaking nods on or off, for example "
            "to keep the head still while filming a product close-up. Turning them off lasts "
            "until this session ends; then the head eases back to rest and they resume.",
            PropertyList({Property("enabled", kPropertyTypeBoolean)}),
            [this](const PropertyList& properties) -> ToolResult {
                const bool enabled = properties["enabled"].value<bool>();
                reflexes_->SetEnabled(enabled);
                return enabled;
            });
    }

    // ---------------------------------------------------------------- MosaicoChan head sensors

    void InitializeHeadSensors() {
        // The sensors sit on GPIO0/GPIO1. On v1.1/v1.2 that is the bus the camera
        // code opened as I2C_NUM_1; on v1.0 it is the mainboard bus, where the
        // touch screen already holds 0x5A.
        i2c_master_bus_handle_t bus = IsV1_0() ? i2c_bus_ : camera_i2c_bus_;
        head_sensors_ready_ = head_sensors_.Begin(
            bus, !IsV1_0(), !IsV1_0() || HEAD_NFC_ON_V1_0,
            [this](const std::string& type) { ReactToHead(type); },
            [this](const HeadEvent& event) {
                // Push the event to the PC as an MCP notification. If the link is
                // down it is dropped here, and the PC reads it later from
                // self.robot.get_events.
                Application::GetInstance().SendMcpMessage(
                    EventNotification(event, head_sensors_.boot_id()));
            });
        if (!head_sensors_ready_) {
            ESP_LOGE(TAG, "no head sensor answered on GPIO0/GPIO1");
            Application::GetInstance().Schedule([this]() {
                if (display_ != nullptr) {
                    display_->ShowNotification("Head sensors not found", 10000);
                }
            });
        } else if (!head_sensors_.has_touch() || !head_sensors_.has_proximity() ||
                   (head_sensors_.nfc_enabled() && !head_sensors_.has_nfc())) {
            const std::string summary = head_sensors_.Summary();
            ESP_LOGW(TAG, "some head sensors are missing: %s", summary.c_str());
        }
        InitializeHeadTools();
    }

    // The face answers at once; the head nods to a pat, as StackChan's HeadPetModifier does.
    void ReactToHead(const std::string& type) {
        if (display_ != nullptr) {
            if (type == "pat") {
                display_->SetEmotion("happy");
            } else if (type == "wave") {
                display_->SetEmotion("surprised");
            } else if (type == "nfc_tap") {
                display_->SetEmotion("thinking");
            }
        }
        if (type == "pat" && neck_ != nullptr && neck_->torque_on() && reflexes_ != nullptr &&
            reflexes_->enabled()) {
            const int yaw = neck_->yaw_deg();
            const int pitch = std::max(SAFE_PITCH_MIN, neck_->pitch_deg() - 6);
            neck_->StartMove(yaw, pitch, 150);
            // The breath brings the head back up from here.
            reflexes_->NoteCommandedMove(yaw, neck_->pitch_deg());
        }
    }

    static int64_t NowMs() { return esp_timer_get_time() / 1000; }

    static cJSON* EventToJson(const HeadEvent& event) {
        cJSON* item = cJSON_CreateObject();
        cJSON_AddNumberToObject(item, "seq", event.seq);
        cJSON_AddStringToObject(item, "type", event.type.c_str());
        cJSON_AddNumberToObject(item, "t_ms", static_cast<double>(event.t_ms));
        cJSON_AddNumberToObject(item, "started_ms", static_cast<double>(event.started_ms));
        if (event.type == "pat") {
            cJSON_AddNumberToObject(item, "count", event.count);
        }
        if (!event.uid.empty()) {
            cJSON_AddStringToObject(item, "uid", event.uid.c_str());
        }
        return item;
    }

    // A live event, sent the moment it happens. Only a live event whose
    // started_ms is after the prompt can answer an approval gate (#15); see
    // AnswersGate in head_events.h and firmware/README.md, "Head sensors".
    static std::string EventNotification(const HeadEvent& event, uint32_t boot_id) {
        cJSON* root = cJSON_CreateObject();
        cJSON_AddStringToObject(root, "jsonrpc", "2.0");
        cJSON_AddStringToObject(root, "method", "notifications/robot/event");
        cJSON* params = EventToJson(event);
        cJSON_AddNumberToObject(params, "boot_id", boot_id);
        cJSON_AddBoolToObject(params, "live", true);
        cJSON_AddItemToObject(root, "params", params);
        char* text = cJSON_PrintUnformatted(root);
        std::string payload = text != nullptr ? text : "";
        cJSON_free(text);
        cJSON_Delete(root);
        return payload;
    }

    void InitializeHeadTools() {
        McpServer::GetInstance().AddTool(
            "self.robot.get_events",
            "Head event history since a cursor, oldest first: pat (with count, when pats "
            "come within half a second), wave, and nfc_tap (with the tag uid). Each has a "
            "seq, t_ms (milliseconds since the robot booted) and age_ms. Pass the boot_id "
            "and last seq you saw (0 and 0 the first time). reset true means the robot "
            "restarted: replace your cursor with this boot_id. missed counts events dropped "
            "before you read them; the robot keeps the 32 most recent. History is for the "
            "session log only: it never answers an approval.",
            PropertyList({Property("boot_id", kPropertyTypeInteger, 0, 0, 2147483647),
                          Property("after_seq", kPropertyTypeInteger, 0, 0, 2147483647)}),
            [this](const PropertyList& properties) -> ToolResult {
                if (!head_sensors_ready_) {
                    return std::unexpected("no head sensor answered at boot");
                }
                const auto boot_id = static_cast<uint32_t>(properties["boot_id"].value<int>());
                const auto after = static_cast<uint32_t>(properties["after_seq"].value<int>());
                const HeadEventPage page = head_sensors_.EventsAfter(boot_id, after);
                const int64_t now = NowMs();
                cJSON* root = cJSON_CreateObject();
                cJSON_AddNumberToObject(root, "boot_id", page.boot_id);
                cJSON_AddBoolToObject(root, "reset", page.reset);
                cJSON_AddNumberToObject(root, "missed", page.missed);
                cJSON_AddNumberToObject(root, "oldest_seq", page.oldest_seq);
                cJSON_AddNumberToObject(root, "last_seq", page.last_seq);
                cJSON_AddNumberToObject(root, "now_ms", static_cast<double>(now));
                cJSON* list = cJSON_AddArrayToObject(root, "events");
                for (const auto& event : page.events) {
                    cJSON* item = EventToJson(event);
                    cJSON_AddNumberToObject(item, "age_ms", static_cast<double>(now - event.t_ms));
                    cJSON_AddItemToArray(list, item);
                }
                cJSON_AddStringToObject(root, "sensors", head_sensors_.Summary().c_str());
                const HeadTiming timing = head_sensors_.timing();
                cJSON* t = cJSON_AddObjectToObject(root, "timing");
                cJSON_AddNumberToObject(t, "touch_gap_max_ms",
                                        static_cast<double>(timing.touch_gap_max_ms));
                cJSON_AddNumberToObject(t, "nfc_poll_max_ms",
                                        static_cast<double>(timing.nfc_poll_max_ms));
                cJSON_AddNumberToObject(t, "nfc_timeouts", timing.nfc_timeouts);
                return root;
            });

        // Approval gates (#15): the PC shows the question with this tool and
        // gets the robot's own clock back in the same call, so prompt_ms and
        // the events' started_ms come from one clock. See AnswersGate in
        // head_events.h and firmware/README.md, "Head sensors".
        McpServer::GetInstance().AddTool(
            "self.robot.show_prompt",
            "Show an approval question on the robot's screen and open a gate for one action. "
            "Returns gate_id (yours, echoed back), boot_id and prompt_ms, the robot's clock "
            "when the question went on screen. Only a live pat or wave event from the same "
            "boot_id with started_ms greater than prompt_ms may answer this gate; close it on "
            "the first such event.",
            PropertyList({Property("text", kPropertyTypeString).SetMaxLength(200),
                          Property("gate_id", kPropertyTypeInteger, 1, 2147483647)}),
            [this](const PropertyList& properties) -> ToolResult {
                if (!head_sensors_ready_ ||
                    (!head_sensors_.has_touch() && !head_sensors_.has_proximity())) {
                    return std::unexpected("no touch or proximity sensor to answer a prompt");
                }
                if (display_ == nullptr) {
                    return std::unexpected("no display to show the prompt on");
                }
                const std::string text = properties["text"].value<std::string>();
                display_->SetChatMessage("system", text.c_str());
                // Read after the text is handed to the display, so a gesture
                // begun before this call returns never counts as an answer.
                const int64_t prompt_ms = NowMs();
                cJSON* root = cJSON_CreateObject();
                cJSON_AddNumberToObject(root, "gate_id", properties["gate_id"].value<int>());
                cJSON_AddNumberToObject(root, "boot_id", head_sensors_.boot_id());
                cJSON_AddNumberToObject(root, "prompt_ms", static_cast<double>(prompt_ms));
                return root;
            });
    }

public:
    MosaicoChanBoard() : ai_button_(AI_BUTTON_GPIO) {
        InitializePower();
        InitializeI2c();
        InitializeBattery();
        InitializeButtons();
        InitializeDisplay();
        InitializeTouch();
        InitializeCamera();
        InitializeTools();
        InitializeServoNeck();
        InitializeHeadSensors();
    }

    AudioCodec* GetAudioCodec() override {
        static Es8311AudioCodec audio_codec(
            i2c_bus_, I2C_NUM_0, AUDIO_INPUT_SAMPLE_RATE, AUDIO_OUTPUT_SAMPLE_RATE,
            AUDIO_I2S_GPIO_MCLK, AUDIO_I2S_GPIO_BCLK, AUDIO_I2S_GPIO_WS, AUDIO_I2S_GPIO_DOUT,
            AUDIO_I2S_GPIO_DIN, AUDIO_CODEC_PA_PIN, AUDIO_CODEC_ES8311_ADDR);
        return &audio_codec;
    }

    Display* GetDisplay() override { return display_; }
    Backlight* GetBacklight() override { return backlight_; }
    Camera* GetCamera() override { return camera_; }

    bool GetBatteryLevel(int& level, bool& charging, bool& discharging) override {
        if (battery_ == nullptr) {
            level = 0;
            charging = false;
            discharging = false;
            return false;
        }
        const int16_t current_ma = bq27220_get_current(battery_);
        charging = current_ma > 0;
        discharging = current_ma < 0;
        level = bq27220_get_state_of_charge(battery_);
        return true;
    }

    Led* GetLed() override {
        if (!IsV1_0()) {
            return Board::GetLed();
        }
        static GpioLed led(STATUS_LED_V1_0_GPIO, true);
        return &led;
    }
};

DECLARE_BOARD(MosaicoChanBoard);
