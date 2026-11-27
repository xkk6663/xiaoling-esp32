#include "wifi_status_led.h"

#include "application.h"

#include <cmath>
#include <cstring>

#include <esp_event.h>
#include <esp_log.h>
#include <esp_netif.h>
#include <esp_wifi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#define TAG "WifiLed"

// 呼吸周期 4s、帧率 25fps，与 pet_companion led_service.c 保持一致
#define FRAME_PERIOD_MS 40
#define BREATH_PERIOD_MS 4000

WifiStatusLed::WifiStatusLed(gpio_num_t gpio, uint8_t max_brightness)
    : gpio_(gpio), max_brightness_(max_brightness) {
    mutex_ = xSemaphoreCreateMutex();

    led_strip_config_t strip_cfg = {};
    strip_cfg.strip_gpio_num = gpio;
    strip_cfg.max_leds = 1;
    strip_cfg.led_model = LED_MODEL_WS2812;
    // WS2812 物理顺序是 G-R-B，显式写死，避免驱动默认值变化导致红蓝互换
    strip_cfg.color_component_format = LED_STRIP_COLOR_COMPONENT_FMT_GRB;

    led_strip_rmt_config_t rmt_cfg = {};
    rmt_cfg.clk_src = RMT_CLK_SRC_DEFAULT;
    rmt_cfg.resolution_hz = 10 * 1000 * 1000;
    rmt_cfg.flags.with_dma = false;

    esp_err_t err = led_strip_new_rmt_device(&strip_cfg, &rmt_cfg, &strip_);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "led strip create failed: %s", esp_err_to_name(err));
        strip_ = nullptr;
        return;
    }
    led_strip_clear(strip_);

    // 监听 WiFi/IP 事件：断线红、连接中蓝、拿到 IP 绿
    esp_err_t reg = esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID,
                                               &WifiStatusLed::WifiEventHandler, this);
    if (reg == ESP_OK) {
        reg = esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP,
                                         &WifiStatusLed::WifiEventHandler, this);
    }
    if (reg != ESP_OK) {
        ESP_LOGW(TAG, "wifi event handler register failed: %s", esp_err_to_name(reg));
    } else {
        handler_registered_ = true;
    }

    esp_timer_create_args_t timer_args = {};
    timer_args.callback = &WifiStatusLed::BlinkTimerCb;
    timer_args.arg = this;
    timer_args.dispatch_method = ESP_TIMER_TASK;
    timer_args.name = "wifi_led";
    timer_args.skip_unhandled_events = false;
    ESP_ERROR_CHECK(esp_timer_create(&timer_args, &timer_));
    ESP_ERROR_CHECK(esp_timer_start_periodic(timer_, FRAME_PERIOD_MS * 1000));
}

WifiStatusLed::~WifiStatusLed() {
    if (timer_) {
        esp_timer_stop(timer_);
        esp_timer_delete(timer_);
        timer_ = nullptr;
    }
    if (handler_registered_) {
        esp_event_handler_unregister(WIFI_EVENT, ESP_EVENT_ANY_ID,
                                     &WifiStatusLed::WifiEventHandler);
        esp_event_handler_unregister(IP_EVENT, IP_EVENT_STA_GOT_IP,
                                     &WifiStatusLed::WifiEventHandler);
    }
    if (strip_) {
        led_strip_clear(strip_);
        led_strip_del(strip_);
        strip_ = nullptr;
    }
    if (mutex_) {
        vSemaphoreDelete(mutex_);
        mutex_ = nullptr;
    }
}

void WifiStatusLed::WifiEventHandler(void* arg, esp_event_base_t base, int32_t id, void* data) {
    auto* self = static_cast<WifiStatusLed*>(arg);

    if (base == WIFI_EVENT) {
        switch (id) {
        case WIFI_EVENT_STA_START:
            self->net_state_ = static_cast<int>(NetState::kConnecting);
            break;
        case WIFI_EVENT_STA_CONNECTED:
            // 关联上 AP 但还没拿到 IP，仍算"连接中"
            self->net_state_ = static_cast<int>(NetState::kConnecting);
            break;
        case WIFI_EVENT_STA_DISCONNECTED:
            self->net_state_ = static_cast<int>(NetState::kDisconnected);
            break;
        case WIFI_EVENT_AP_START:
            self->net_state_ = static_cast<int>(NetState::kProvisioning);
            break;
        case WIFI_EVENT_AP_STOP:
            if (self->net_state_ == static_cast<int>(NetState::kProvisioning)) {
                self->net_state_ = static_cast<int>(NetState::kDisconnected);
            }
            break;
        default:
            return;  // 其它事件不改灯
        }
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        self->net_state_ = static_cast<int>(NetState::kConnected);
    } else {
        return;
    }

    ESP_LOGI(TAG, "net state -> %d", self->net_state_.load());
    // 事件任务里只置状态，画面交给 40ms 的定时帧
}

void WifiStatusLed::OnStateChanged() {
    // Application 状态变化时喂给灯：正在听/说时临时盖住 WiFi 色
    app_state_ = static_cast<int>(Application::GetInstance().GetDeviceState());
}

void WifiStatusLed::BlinkTimerCb(void* arg) {
    static_cast<WifiStatusLed*>(arg)->Paint();
}

void WifiStatusLed::Paint() {
    if (strip_ == nullptr) {
        return;
    }

    // 呼吸包络：cos 曲线，最暗保持 10%，避免完全熄灭看不出在"呼吸"
    float t = static_cast<float>(phase_ms_ % BREATH_PERIOD_MS) / BREATH_PERIOD_MS;
    float wave = 0.5f - 0.5f * std::cos(2.0f * 3.1415926f * t);
    uint8_t level = static_cast<uint8_t>((0.1f + 0.9f * wave) * max_brightness_);
    if (level == 0) {
        level = 1;
    }
    phase_ms_ += FRAME_PERIOD_MS;
    if (phase_ms_ >= BREATH_PERIOD_MS * 2) {
        phase_ms_ = 0;
    }

    uint8_t r = 0, g = 0, b = 0;
    int app = app_state_.load();
    int net = net_state_.load();

    if (app == static_cast<int>(kDeviceStateListening) ||
        app == static_cast<int>(kDeviceStateAudioTesting)) {
        // 正在听：红色常亮（VAD 触发时更亮，交给上层状态变化即可）
        r = max_brightness_;
    } else if (app == static_cast<int>(kDeviceStateSpeaking)) {
        // 正在说：绿色常亮
        g = max_brightness_;
    } else if (net == static_cast<int>(NetState::kConnected)) {
        // 已连上（拿到 IP）：绿色呼吸
        g = level;
    } else if (net == static_cast<int>(NetState::kConnecting)) {
        // 连接中：蓝色呼吸
        b = level;
        g = static_cast<uint8_t>(level / 3);
    } else if (net == static_cast<int>(NetState::kProvisioning)) {
        // 配网热点：蓝色慢呼吸（相位走一半速度）
        b = static_cast<uint8_t>(level / 2);
    } else {
        // 未连接：红色呼吸
        r = level;
    }

    uint32_t key = (static_cast<uint32_t>(r) << 16) |
                   (static_cast<uint32_t>(g) << 8) |
                   static_cast<uint32_t>(b);
    if (key == last_painted_) {
        return;
    }
    last_painted_ = key;

    if (xSemaphoreTake(mutex_, pdMS_TO_TICKS(10)) != pdTRUE) {
        return;
    }
    if (led_strip_set_pixel(strip_, 0, r, g, b) == ESP_OK) {
        led_strip_refresh(strip_);
    }
    xSemaphoreGive(mutex_);
}
