#ifndef _WIFI_STATUS_LED_H_
#define _WIFI_STATUS_LED_H_

#include <atomic>
#include <cstdint>

#include "led/led.h"
#include "led_strip.h"
#include <driver/gpio.h>
#include <esp_event.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

/**
 * 板载 WS2812 指示灯（ESP32-S31-Korvo-1：GPIO37，单颗，RMT 后端）。
 *
 * 驱动移植自 pet_companion/main/middleware/periph/led_service.c：
 *   - 断线（还没连上 AP / STA_DISCONNECTED）→ 红色呼吸
 *   - 连接中（STA_START / STA_CONNECTED 但还没拿到 IP）→ 蓝色呼吸
 *   - 已连接（拿到 IP）→ 绿色呼吸
 *   - 配网热点（AP_START）→ 蓝色慢呼吸
 * 颜色取自 led_service.c 的 show_status()（红 / 0,80,255 / 0,255,0）。
 *
 * 除此之外还保留设备状态覆盖：正在听/说时按 SingleLed 的老习惯给红/绿常亮，
 * 其余状态回到 WiFi 状态色。这样"灯跟着网络走"这一点在任何时候都成立。
 */
class WifiStatusLed : public Led {
public:
    explicit WifiStatusLed(gpio_num_t gpio, uint8_t max_brightness = 24);
    ~WifiStatusLed() override;

    void OnStateChanged() override;

private:
    enum class NetState : int {
        kDisconnected = 0,
        kConnecting,
        kConnected,
        kProvisioning,
    };

    static void WifiEventHandler(void* arg, esp_event_base_t base, int32_t id, void* data);
    static void BlinkTimerCb(void* arg);

    void Paint();

    gpio_num_t gpio_;
    uint8_t max_brightness_;
    led_strip_handle_t strip_ = nullptr;
    esp_timer_handle_t timer_ = nullptr;
    SemaphoreHandle_t mutex_ = nullptr;

    std::atomic<int> net_state_{static_cast<int>(NetState::kDisconnected)};
    std::atomic<int> app_state_{-1};      // -1 = 未知，其余为 DeviceState 枚举值
    std::atomic<bool> handler_registered_{false};

    int phase_ms_ = 0;                    // 呼吸相位（只在 timer 任务里改）
    uint32_t last_painted_ = 0xFFFFFFFF;  // 上次写进灯的颜色，避免重复刷新
};

#endif // _WIFI_STATUS_LED_H_
