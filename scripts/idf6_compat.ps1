# IDF 6.x moved cJSON ("json") and esp-mqtt ("mqtt") out of the core components,
# and the legacy "driver" component no longer re-exports the split-out driver
# headers (driver/i2c_master.h now lives in esp_driver_i2c).
# Managed components pulled from the registry still use the old names/implies,
# so rewrite their CMakeLists in place. Idempotent: safe to re-run.
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$pairs = @(
    @{ File = '78__esp-ml307'; Name = '"mqtt"'; New = '"espressif__mqtt"' },
    @{ File = '78__esp-wifi-connect'; Name = '"json"'; New = '"espressif__cjson"' },
    @{ File = 'wvirgil123__sscma_client'; Name = '"json"'; New = '"espressif__cjson"' },
    @{ File = 'espressif__esp_io_expander_tca9554'; Name = 'REQUIRES "driver")'; New = 'REQUIRES "driver" "esp_driver_i2c")' }
)
foreach ($p in $pairs) {
    $path = Join-Path $root "managed_components\$($p.File)\CMakeLists.txt"
    if (-not (Test-Path -LiteralPath $path)) { continue }
    $text = [IO.File]::ReadAllText($path)
    if ($text.Contains($p.Name)) {
        $text = $text.Replace($p.Name, $p.New)
        [IO.File]::WriteAllText($path, $text, (New-Object Text.UTF8Encoding $false))
        Write-Output "patched $($p.File)"
    }
}

# esp_lvgl_port 的 RGB 面板路径（avoid_tearing 取面板帧缓冲、vsync/bounce 回调注册）
# 只对 ESP32-S3 放行。ESP32-S31 有同样的 RGB LCD 外设，这里把它一起打开，
# 否则 RGB 屏会走 "RGB is supported only on ESP32S3" 分支直接失败。
$lvglPortFiles = @(
    'managed_components\espressif__esp_lvgl_port\src\lvgl9\esp_lvgl_port_disp.c',
    'managed_components\espressif__esp_lvgl_port\src\lvgl8\esp_lvgl_port_disp.c'
)
foreach ($rel in $lvglPortFiles) {
    $path = Join-Path $root $rel
    if (-not (Test-Path -LiteralPath $path)) { continue }
    $text = [IO.File]::ReadAllText($path)
    if ($text.Contains('CONFIG_IDF_TARGET_ESP32S31')) { continue }
    $text = $text.Replace('CONFIG_IDF_TARGET_ESP32S3', '(CONFIG_IDF_TARGET_ESP32S3 || CONFIG_IDF_TARGET_ESP32S31)')
    [IO.File]::WriteAllText($path, $text, (New-Object Text.UTF8Encoding $false))
    Write-Output "patched $rel"
}
