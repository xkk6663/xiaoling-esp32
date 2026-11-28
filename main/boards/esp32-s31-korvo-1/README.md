# ESP32-S31-Korvo-1

聆思（ListenAI）ESP32-S31-Korvo-1 V1.1 开发板的小聆 AI 固件板级适配。

## 硬件

| 项目 | 规格 |
| --- | --- |
| 芯片 | ESP32-S31（RISC-V，双核 240MHz） |
| Flash | 16MB，QIO @ 80MHz |
| PSRAM | 16MB，Octal @ 80MHz |
| 屏幕 | 800×480 RGB565 并口屏，16 位数据线，背光硬件常亮 |
| 触摸 | GT1158（I2C） |
| 音频 | ES8389 单芯片 codec（DAC + 双通道 ADC 双麦，无独立 MCLK） |
| 按键 | 4 个按键经 ADC 分压复用（ADC1_CH0 / GPIO42），无独立 BOOT 键 |
| 指示灯 | 单颗 WS2812，GPIO37 |
| 摄像头 | OV3660（DVP 8bit，走 `esp_video`） |
| 存储 | TF 卡槽 |
| 配网 | 无 BLE 能力，使用小聆热点配网 |

## 引脚

| 功能 | 引脚 |
| --- | --- |
| I2S BCLK / WS / DOUT / DIN | GPIO3 / GPIO4 / GPIO5 / GPIO6 |
| Codec I2C SDA / SCL | GPIO0 / GPIO1 |
| 功放使能 PA | GPIO7 |
| 按键 ADC | ADC1_CH0（GPIO42） |
| WS2812 | GPIO37 |
| LCD VSYNC / HSYNC / DE / PCLK / DISP | GPIO45 / 44 / 43 / 40 / 38 |
| LCD DATA0-15 | GPIO8-19、GPIO33-36 |
| 摄像头 XCLK / PCLK / VSYNC / HREF | GPIO55 / 54 / 56 / 57 |
| 摄像头 D0-D7 | GPIO46-53 |

完整定义见 [config.h](config.h)。引脚以官方 BSP
（`managed_components/espressif__esp32_s31_korvo_1/include/bsp/esp32_s31_korvo_1.h`）为准。

## 按键

4 个按键共用一个 ADC 通道，按分压电压区分，阈值取本板实测值：

| 按键 | 电压窗口 | 行为 |
| --- | --- | --- |
| SET | 1550–1750 mV | 单击音量 +10，长按连续加 |
| MODE | 660–860 mV | 单击进/出对话，长按进配网 |
| VOL- | 1140–1340 mV | 单击音量 −10，长按连续减 |
| VOL+ | 180–360 mV | 单击音量 +10，长按连续加 |

注意本板 SET 落在高档、VOL+ 落在低档，与部分同系列板的标定相反。修改阈值请同步
`esp32_s31_korvo_1_board.cc` 中的 `kBt*MinMv/kBt*MaxMv`，不要只改注释。

## 指示灯

板载 WS2812 由 `wifi_status_led.cc` 驱动，按网络状态呼吸：

| 状态 | 颜色 |
| --- | --- |
| 未连接 / 断开 | 红 |
| 正在连接 | 蓝 |
| 已连接 | 绿 |
| 热点配网 | 蓝（慢速呼吸） |

对话状态会覆盖网络灯效：聆听红色常亮、播报绿色常亮。

## 分区表

使用 `partitions/v2/16m-s31.csv`，与官方 `16m.csv` 的差异是双 OTA 槽扩到 5.63MB，
资源分区按实际镜像收紧：

| 分区 | 偏移 | 大小 |
| --- | --- | --- |
| nvs | 0x9000 | 0x4000 |
| otadata | 0xD000 | 0x2000 |
| phy_init | 0xF000 | 0x1000 |
| ota_0 / ota_1 | 0x20000 / 0x5A0000 | 0x5A0000 |
| tone | 0xB60000 | 0x80000 |
| emoji | 0xBE0000 | 0x80000 |
| wake_word | 0xC60000 | 0x10000 |
| respak | 0xC70000 | 0x300000 |
| miniapp_src | 0xF70000 | 0x82000 |

**换分区表必须全量烧录一次**（`idf.py flash`），只烧 app 分区会留下旧布局。

## 构建

ESP32-S31 目前是 ESP-IDF 6.1 的 preview target，需要 `--preview` 和
`CONFIG_IDF_EXPERIMENTAL_FEATURES=y`，因此 `scripts/release.py` 不能直接用于本板
（该脚本调用 `idf.py set-target` 时不带 `--preview`）。

首次准备环境：

```bash
# 组件依赖变更后需要重跑，脚本幂等
pwsh -File scripts/idf6_compat.ps1
```

编译：

```bash
# 推荐：封装好 preview 环境
pwsh -File scripts/run_idf.ps1 reconfigure
pwsh -File scripts/build_ninja.ps1 -Jobs 4
```

或直接用 idf.py：

```bash
idf.py --preview set-target esp32s31
idf.py --preview build
```

新增板级 `.cc/.h` 文件、改 `sdkconfig` 或分区表后必须先 `reconfigure`，
否则 CMake 的 glob 结果和 sdkconfig 不会更新。

## 烧录

```bash
# 全量（首次或换分区表）
pwsh -File scripts/run_idf.ps1 -p COM9 -b 1500000 flash

# 日常只改代码：增量烧 app
pwsh -File scripts/run_idf.ps1 -p COM9 -b 1500000 app-flash
```

1.5Mbps 实测可用；串口为板载 CP210x。

## 已知限制

- **唤醒词不可用**：S31 上 ESP-SR 唤醒词模型不可用，`CONFIG_WAKE_WORD_DISABLED=y`，只能按 MODE 键进入对话。
- **摄像头默认关闭**：OV3660 在 S31 上 DVP 报 `no supported pixel format found`，`CONFIG_CAMERA_OV3660` 与
  `CONFIG_ESP_VIDEO_ENABLE_DVP_VIDEO_DEVICE` 均已关闭。
- **设备端 AEC 不支持**：`AEC: supported=0`，默认关闭。
- **BLE 配网不可用**：mbedTLS 4 移除了 BluFi 依赖的低层 DHM/AES 接口，改用热点配网。
- **mbedTLS 4 兼容**：`main/md5_compat.h` 用 `esp_rom_md5_*` 实现 `esp_md5_*`，
  供 blufi、miniapp、ota 等模块使用。
