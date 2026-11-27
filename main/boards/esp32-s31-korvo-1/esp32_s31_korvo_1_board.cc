#include "wifi_board.h"
#include "codecs/es8389_audio_codec.h"
#include "display/lcd_display.h"
#include "application.h"
#include "button.h"
#include "config.h"
#include "ui/i18n/lang_config.h"
#include "wifi_status_led.h"

#include <algorithm>
#include <string>

#include <esp_log.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <driver/i2c_master.h>
#include <driver/gpio.h>
#include <esp_adc/adc_oneshot.h>
#include <esp_lcd_panel_io.h>
#include <esp_lcd_panel_ops.h>
#include <esp_lcd_panel_rgb.h>
#include <esp_lcd_touch_gt1151.h>
#include <esp_lvgl_port.h>

#if CONFIG_ESP_VIDEO_ENABLE_DVP_VIDEO_DEVICE
#include "esp32_camera.h"
#include <esp_video_init.h>
#endif

#define TAG "esp32_s31_korvo_1"

// 调试开关：按键 bring-up 阶段打开，确认 ADC 分压映射与点击事件是否真的到达
#define ADC_BUTTON_DEBUG 1

// 4 个 ADC 按键的分压区间（单位 mV），来自 pet_companion
// middleware/periph/button_service.c 的实测值（ESP32-S31-Korvo-1 V1.1，IO42）：
//   set ~260mV / mode ~759mV / vol- ~1237mV / vol+ ~1647mV，各 ±100mV
// ★ 但本板实测 SET 与 VOL+ 的电平档位相反：SET 走高檔、VOL+ 走低檔，
//   所以下面创建按键时把 ADC_BTN_SET_* 与 ADC_BTN_VOLP_* 对调使用。
// 注意：官方 BSP bsp_button.c 的窗口（280/719/1240/1770 起）与这块板子对不上，勿照抄。
#define ADC_BTN_SET_MIN   180
#define ADC_BTN_SET_MAX   360
#define ADC_BTN_MODE_MIN  660
#define ADC_BTN_MODE_MAX  860
#define ADC_BTN_VOLP_MIN  1550
#define ADC_BTN_VOLP_MAX  1750
#define ADC_BTN_VOLM_MIN  1140
#define ADC_BTN_VOLM_MAX  1340

class Esp32S31Korvo1Board : public WifiBoard {
private:
    i2c_master_bus_handle_t i2c_bus_ = nullptr;
    LcdDisplay* display_ = nullptr;
    adc_oneshot_unit_handle_t adc_handle_ = nullptr;
    Button* btn_mode_ = nullptr;
    Button* btn_set_ = nullptr;
    Button* btn_vol_up_ = nullptr;
    Button* btn_vol_down_ = nullptr;
    Led* led_ = nullptr;
#if CONFIG_ESP_VIDEO_ENABLE_DVP_VIDEO_DEVICE
    Esp32Camera* camera_ = nullptr;
#endif

    void InitializeI2c() {
        i2c_master_bus_config_t bus_cfg = {};
        bus_cfg.i2c_port = I2C_NUM_0;
        bus_cfg.sda_io_num = AUDIO_CODEC_I2C_SDA_PIN;
        bus_cfg.scl_io_num = AUDIO_CODEC_I2C_SCL_PIN;
        bus_cfg.clk_source = I2C_CLK_SRC_DEFAULT;
        bus_cfg.glitch_ignore_cnt = 7;
        bus_cfg.intr_priority = 0;
        bus_cfg.trans_queue_depth = 0;
        bus_cfg.flags.enable_internal_pullup = 1;
        ESP_ERROR_CHECK(i2c_new_master_bus(&bus_cfg, &i2c_bus_));
    }

    // RGB565 并口屏：时序与官方 BSP bsp_display.c 完全一致（18MHz PCLK）
    void InitializeRgbDisplay() {
        esp_lcd_rgb_panel_config_t cfg = {};
        cfg.clk_src = LCD_CLK_SRC_PLL160M;
        cfg.data_width = 16;
        cfg.in_color_format = LCD_COLOR_FMT_RGB565;
        cfg.out_color_format = LCD_COLOR_FMT_RGB565;
        cfg.num_fbs = 2;
        cfg.bounce_buffer_size_px = DISPLAY_WIDTH * 20;
        cfg.dma_burst_size = 64;

        cfg.timings.pclk_hz = 18 * 1000 * 1000;
        cfg.timings.h_res = DISPLAY_WIDTH;
        cfg.timings.v_res = DISPLAY_HEIGHT;
        cfg.timings.hsync_pulse_width = 40;
        cfg.timings.hsync_back_porch = 40;
        cfg.timings.hsync_front_porch = 48;
        cfg.timings.vsync_pulse_width = 23;
        cfg.timings.vsync_back_porch = 32;
        cfg.timings.vsync_front_porch = 13;
        cfg.timings.flags.pclk_active_neg = true;

        cfg.hsync_gpio_num = LCD_RGB_HSYNC;
        cfg.vsync_gpio_num = LCD_RGB_VSYNC;
        cfg.de_gpio_num = LCD_RGB_DE;
        cfg.pclk_gpio_num = LCD_RGB_PCLK;
        cfg.disp_gpio_num = LCD_RGB_DISP;
        cfg.data_gpio_nums[0] = LCD_RGB_DATA0;
        cfg.data_gpio_nums[1] = LCD_RGB_DATA1;
        cfg.data_gpio_nums[2] = LCD_RGB_DATA2;
        cfg.data_gpio_nums[3] = LCD_RGB_DATA3;
        cfg.data_gpio_nums[4] = LCD_RGB_DATA4;
        cfg.data_gpio_nums[5] = LCD_RGB_DATA5;
        cfg.data_gpio_nums[6] = LCD_RGB_DATA6;
        cfg.data_gpio_nums[7] = LCD_RGB_DATA7;
        cfg.data_gpio_nums[8] = LCD_RGB_DATA8;
        cfg.data_gpio_nums[9] = LCD_RGB_DATA9;
        cfg.data_gpio_nums[10] = LCD_RGB_DATA10;
        cfg.data_gpio_nums[11] = LCD_RGB_DATA11;
        cfg.data_gpio_nums[12] = LCD_RGB_DATA12;
        cfg.data_gpio_nums[13] = LCD_RGB_DATA13;
        cfg.data_gpio_nums[14] = LCD_RGB_DATA14;
        cfg.data_gpio_nums[15] = LCD_RGB_DATA15;
        cfg.flags.fb_in_psram = 1;

        esp_lcd_panel_handle_t panel = nullptr;
        ESP_ERROR_CHECK(esp_lcd_new_rgb_panel(&cfg, &panel));
        ESP_ERROR_CHECK(esp_lcd_panel_reset(panel));
        ESP_ERROR_CHECK(esp_lcd_panel_init(panel));

        display_ = new RgbLcdDisplay(nullptr, panel,
                                     DISPLAY_WIDTH, DISPLAY_HEIGHT,
                                     DISPLAY_OFFSET_X, DISPLAY_OFFSET_Y,
                                     DISPLAY_MIRROR_X, DISPLAY_MIRROR_Y, DISPLAY_SWAP_XY);
    }

    void InitializeTouch() {
        esp_lcd_touch_handle_t tp = nullptr;
        esp_lcd_panel_io_handle_t tp_io = nullptr;

        esp_lcd_panel_io_i2c_config_t tp_io_cfg = {};
        tp_io_cfg.dev_addr = ESP_LCD_TOUCH_IO_I2C_GT1151_ADDRESS;
        tp_io_cfg.control_phase_bytes = 1;
        tp_io_cfg.dc_bit_offset = 0;
        tp_io_cfg.lcd_cmd_bits = 16;
        tp_io_cfg.flags.disable_control_phase = 1;
        tp_io_cfg.scl_speed_hz = 400 * 1000;
        ESP_ERROR_CHECK(esp_lcd_new_panel_io_i2c(i2c_bus_, &tp_io_cfg, &tp_io));

        esp_lcd_touch_config_t tp_cfg = {
            .x_max = DISPLAY_WIDTH,
            .y_max = DISPLAY_HEIGHT,
            .rst_gpio_num = GPIO_NUM_NC,
            .int_gpio_num = GPIO_NUM_NC,
            .levels = {
                .reset = 0,
                .interrupt = 0,
            },
            .flags = {
                .swap_xy = 0,
                .mirror_x = 0,
                .mirror_y = 0,
            },
        };
        ESP_ERROR_CHECK(esp_lcd_touch_new_i2c_gt1151(tp_io, &tp_cfg, &tp));

        const lvgl_port_touch_cfg_t touch_cfg = {
            .disp = lv_display_get_default(),
            .handle = tp,
        };
        lvgl_port_add_touch(&touch_cfg);
    }

    // 按键驱动按 pet_companion/main/middleware/periph/button_service.c 移植：
    //   1) bsp_adc_initialize() 等价：adc_oneshot_new_unit(ADC_UNIT_1)
    //   2) iot_button_new_adc_device(unit=ADC_UNIT_1, channel=ADC_CHANNEL_0)
    //      —— S31 上 ADC1_CH0 = GPIO42，四档分压共用这一路
    //   3) 阈值用 V1.1 实测窗口（见文件顶部宏）
    void InitializeButtons() {
        const adc_oneshot_unit_init_cfg_t unit_cfg = {
            .unit_id = ADC_UNIT_1,
        };
        ESP_ERROR_CHECK(adc_oneshot_new_unit(&unit_cfg, &adc_handle_));

        // 量程不要自己配：S31 上显式传 ADC_ATTEN_DB_12 会被
        // adc_oneshot_config_channel 判成非法量程（invalid attenuation）并 abort。
        // pet_companion 的做法是交给 iot_button_new_adc_device 内部按芯片能力配。

        button_adc_config_t adc_cfg = {};
        adc_cfg.adc_handle = &adc_handle_;
        adc_cfg.unit_id = ADC_UNIT_1;
        adc_cfg.adc_channel = ADC_BUTTON_CHANNEL;

        adc_cfg.button_index = 0;
        adc_cfg.min = ADC_BTN_MODE_MIN;
        adc_cfg.max = ADC_BTN_MODE_MAX;
        btn_mode_ = new AdcButton(adc_cfg);

        // 实测修正：这块板子上 SET 落在高档（1550-1750mV），
        // VOL+ 落在低档（180-360mV），与 pet_companion 原始标定相反，故对调
        adc_cfg.button_index = 1;
        adc_cfg.min = ADC_BTN_VOLP_MIN;
        adc_cfg.max = ADC_BTN_VOLP_MAX;
        btn_set_ = new AdcButton(adc_cfg);

        adc_cfg.button_index = 2;
        adc_cfg.min = ADC_BTN_SET_MIN;
        adc_cfg.max = ADC_BTN_SET_MAX;
        btn_vol_up_ = new AdcButton(adc_cfg);

        adc_cfg.button_index = 3;
        adc_cfg.min = ADC_BTN_VOLM_MIN;
        adc_cfg.max = ADC_BTN_VOLM_MAX;
        btn_vol_down_ = new AdcButton(adc_cfg);

        // 模式键：单击进入/退出对话
        btn_mode_->OnClick([this]() {
            ESP_LOGI(TAG, "btn MODE click, state=%d", (int)Application::GetInstance().GetDeviceState());
            auto& app = Application::GetInstance();
            if (app.GetDeviceState() == kDeviceStateStarting) {
                EnterWifiConfigMode();
                return;
            }
            app.ToggleChatState();
        });
        // 模式键长按：重新配网
        btn_mode_->OnLongPress([this]() {
            ESP_LOGI(TAG, "btn MODE long press");
            EnterWifiConfigMode();
        });

        btn_mode_->OnPressDown([]() { ESP_LOGI(TAG, "btn MODE down"); });
        btn_set_->OnPressDown([]() { ESP_LOGI(TAG, "btn SET down"); });
        btn_vol_up_->OnPressDown([]() { ESP_LOGI(TAG, "btn VOL+ down"); });
        btn_vol_down_->OnPressDown([]() { ESP_LOGI(TAG, "btn VOL- down"); });

#if ADC_BUTTON_DEBUG
        // 每 200ms 打一次分压原始值（量程由 iot_button 按芯片能力决定，这里只读 raw）
        xTaskCreate([](void* arg) {
            auto* unit = static_cast<adc_oneshot_unit_handle_t*>(arg);
            for (int i = 0; i < 300; ++i) {
                int raw = 0;
                esp_err_t err = adc_oneshot_read(*unit, ADC_BUTTON_CHANNEL, &raw);
                ESP_LOGI("ADCBTN", "raw=%d err=%s", raw, esp_err_to_name(err));
                vTaskDelay(pdMS_TO_TICKS(200));
            }
            vTaskDelete(nullptr);
        }, "adc_btn_dbg", 3072, &adc_handle_, 2, nullptr);
#endif

        // SET 键：短按音量+，长按音量拉满
        btn_set_->OnClick([this]() { ChangeVolume(10); });
        btn_set_->OnLongPress([this]() {
            GetAudioCodec()->SetOutputVolume(100);
            GetDisplay()->ShowNotification(Lang::Strings::MAX_VOLUME);
        });

        btn_vol_up_->OnClick([this]() {
            auto* codec = GetAudioCodec();
            codec->SetOutputVolume(std::min(codec->output_volume() + 10, 100));
        });
        btn_vol_down_->OnClick([this]() { ChangeVolume(-10); });
    }

    void ChangeVolume(int delta) {
        auto* codec = GetAudioCodec();
        int volume = codec->output_volume() + delta;
        if (volume > 100) volume = 100;
        if (volume < 0) volume = 0;
        codec->SetOutputVolume(volume);
        GetDisplay()->ShowNotification(Lang::Strings::VOLUME + std::to_string(volume));
    }

#if CONFIG_ESP_VIDEO_ENABLE_DVP_VIDEO_DEVICE
    void InitializeCamera() {
        static esp_cam_ctlr_dvp_pin_config_t dvp_pins = {
            .data_width = CAM_CTLR_DATA_WIDTH_8,
            .data_io = {
                [0] = CAMERA_PIN_D0,
                [1] = CAMERA_PIN_D1,
                [2] = CAMERA_PIN_D2,
                [3] = CAMERA_PIN_D3,
                [4] = CAMERA_PIN_D4,
                [5] = CAMERA_PIN_D5,
                [6] = CAMERA_PIN_D6,
                [7] = CAMERA_PIN_D7,
            },
            .vsync_io = CAMERA_PIN_VSYNC,
            .de_io = CAMERA_PIN_HREF,
            .pclk_io = CAMERA_PIN_PCLK,
            .xclk_io = CAMERA_PIN_XCLK,
        };

        esp_video_init_sccb_config_t sccb_cfg = {
            .init_sccb = false,
            .i2c_handle = i2c_bus_,
            .freq = 100000,
        };

        esp_video_init_dvp_config_t dvp_cfg = {
            .sccb_config = sccb_cfg,
            .reset_pin = CAMERA_PIN_RESET,
            .pwdn_pin = CAMERA_PIN_PWDN,
            .dvp_pin = dvp_pins,
            .xclk_freq = XCLK_FREQ_HZ,
        };

        esp_video_init_config_t video_cfg = {
            .dvp = &dvp_cfg,
        };
        camera_ = new Esp32Camera(video_cfg);
    }
#endif

public:
    Esp32S31Korvo1Board() {
        ESP_LOGI(TAG, "Initializing ESP32-S31-Korvo-1 board");
        InitializeI2c();
        InitializeRgbDisplay();
        InitializeTouch();
        InitializeButtons();
        led_ = new WifiStatusLed(LED_RGB_GPIO);
#if CONFIG_ESP_VIDEO_ENABLE_DVP_VIDEO_DEVICE
        InitializeCamera();
#endif
    }

    virtual AudioCodec* GetAudioCodec() override {
        static Es8389AudioCodec audio_codec(
            i2c_bus_,
            I2C_NUM_0,
            AUDIO_INPUT_SAMPLE_RATE,
            AUDIO_OUTPUT_SAMPLE_RATE,
            AUDIO_I2S_GPIO_MCLK,
            AUDIO_I2S_GPIO_BCLK,
            AUDIO_I2S_GPIO_WS,
            AUDIO_I2S_GPIO_DOUT,
            AUDIO_I2S_GPIO_DIN,
            AUDIO_CODEC_PA_PIN,
            AUDIO_CODEC_ES8389_ADDR,
            false);  // 无 MCLK，codec 主从时钟由 BCLK 提供
        return &audio_codec;
    }

    virtual Display* GetDisplay() override {
        return display_;
    }

    virtual Camera* GetCamera() override {
#if CONFIG_ESP_VIDEO_ENABLE_DVP_VIDEO_DEVICE
        return camera_;
#else
        return nullptr;
#endif
    }

    // 板载 WS2812（GPIO37）：断线红呼吸 / 连接中蓝呼吸 / 已连绿呼吸
    virtual Led* GetLed() override {
        return led_;
    }
};

DECLARE_BOARD(Esp32S31Korvo1Board);
