#ifndef _BOARD_CONFIG_H_
#define _BOARD_CONFIG_H_

#include <driver/gpio.h>

// ============================================================================
// ESP32-S31-Korvo-1 V1.1 板级配置
// 引脚来源：managed_components/espressif__esp32_s31_korvo_1/include/bsp/
//           esp32_s31_korvo_1.h（与官方 BSP 保持一致，勿手改）
// ============================================================================

// ---------------- 音频 ----------------
#define AUDIO_INPUT_SAMPLE_RATE  16000
#define AUDIO_OUTPUT_SAMPLE_RATE 16000

// 板上 codec 为 ES8389（单芯片 DAC + 双通道 ADC，双麦），无独立 MCLK 引脚
#define AUDIO_I2S_GPIO_MCLK GPIO_NUM_NC
#define AUDIO_I2S_GPIO_BCLK GPIO_NUM_3
#define AUDIO_I2S_GPIO_WS   GPIO_NUM_4
#define AUDIO_I2S_GPIO_DOUT GPIO_NUM_5
#define AUDIO_I2S_GPIO_DIN  GPIO_NUM_6

#define AUDIO_CODEC_PA_PIN       GPIO_NUM_7
#define AUDIO_CODEC_I2C_SDA_PIN  GPIO_NUM_0
#define AUDIO_CODEC_I2C_SCL_PIN  GPIO_NUM_1
#define AUDIO_CODEC_ES8389_ADDR  ES8389_CODEC_DEFAULT_ADDR

// ---------------- 按键 ----------------
// 4 个按键走 ADC 分压，统一在 ADC1_CH0 上；板上没有独立 BOOT 键
#define BOOT_BUTTON_GPIO        GPIO_NUM_NC
#define ADC_BUTTON_CHANNEL      ADC_CHANNEL_0

// ---------------- 指示灯 ----------------
// 板载单颗 WS2812，数据线 GPIO37（官方 BSP: BSP_LED_RGB_IO）
#define LED_RGB_GPIO            GPIO_NUM_37

// ---------------- 显示屏（RGB565 并口 800x480） ----------------
#define DISPLAY_WIDTH   800
#define DISPLAY_HEIGHT  480
#define DISPLAY_MIRROR_X false
#define DISPLAY_MIRROR_Y false
#define DISPLAY_SWAP_XY  false
#define DISPLAY_OFFSET_X 0
#define DISPLAY_OFFSET_Y 0

// 背光为硬件常亮，没有可控引脚
#define DISPLAY_BACKLIGHT_PIN GPIO_NUM_NC

#define LCD_RGB_VSYNC    GPIO_NUM_45
#define LCD_RGB_HSYNC    GPIO_NUM_44
#define LCD_RGB_DE       GPIO_NUM_43
#define LCD_RGB_PCLK     GPIO_NUM_40
#define LCD_RGB_DISP     GPIO_NUM_38

#define LCD_RGB_DATA0    GPIO_NUM_8
#define LCD_RGB_DATA1    GPIO_NUM_9
#define LCD_RGB_DATA2    GPIO_NUM_10
#define LCD_RGB_DATA3    GPIO_NUM_11
#define LCD_RGB_DATA4    GPIO_NUM_12
#define LCD_RGB_DATA5    GPIO_NUM_13
#define LCD_RGB_DATA6    GPIO_NUM_14
#define LCD_RGB_DATA7    GPIO_NUM_15
#define LCD_RGB_DATA8    GPIO_NUM_16
#define LCD_RGB_DATA9    GPIO_NUM_17
#define LCD_RGB_DATA10   GPIO_NUM_18
#define LCD_RGB_DATA11   GPIO_NUM_19
#define LCD_RGB_DATA12   GPIO_NUM_33
#define LCD_RGB_DATA13   GPIO_NUM_34
#define LCD_RGB_DATA14   GPIO_NUM_35
#define LCD_RGB_DATA15   GPIO_NUM_36

// ---------------- 摄像头（OV3660，DVP 8bit，走 esp_video） ----------------
#define CAMERA_PIN_PWDN   GPIO_NUM_NC
#define CAMERA_PIN_RESET  GPIO_NUM_NC
#define CAMERA_PIN_XCLK   GPIO_NUM_55
#define CAMERA_PIN_PCLK   GPIO_NUM_54
#define CAMERA_PIN_VSYNC  GPIO_NUM_56
#define CAMERA_PIN_HREF   GPIO_NUM_57

#define CAMERA_PIN_D0     GPIO_NUM_46
#define CAMERA_PIN_D1     GPIO_NUM_47
#define CAMERA_PIN_D2     GPIO_NUM_48
#define CAMERA_PIN_D3     GPIO_NUM_49
#define CAMERA_PIN_D4     GPIO_NUM_50
#define CAMERA_PIN_D5     GPIO_NUM_51
#define CAMERA_PIN_D6     GPIO_NUM_52
#define CAMERA_PIN_D7     GPIO_NUM_53

#define XCLK_FREQ_HZ 20000000

#endif // _BOARD_CONFIG_H_
