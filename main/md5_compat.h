/*
 * IDF 6.1 使用 Mbed TLS 4.x，已彻底移除 mbedtls/md5.h 与 md5 低层 API。
 * 这里用 ESP ROM 内置 MD5（esp_rom_md5）实现等价的最小封装，
 * 接口语义对齐旧版 Mbed TLS（init/starts 为初始化，update/finish 返回 0 表示成功）。
 */
#pragma once

#include <esp_rom_md5.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    md5_context_t ctx;
} esp_md5_context;

static inline void esp_md5_init(esp_md5_context *ctx)
{
    (void)ctx;
}

static inline void esp_md5_free(esp_md5_context *ctx)
{
    (void)ctx;
}

static inline int esp_md5_starts(esp_md5_context *ctx)
{
    esp_rom_md5_init(&ctx->ctx);
    return 0;
}

static inline int esp_md5_update(esp_md5_context *ctx, const void *input, size_t ilen)
{
    esp_rom_md5_update(&ctx->ctx, input, (uint32_t)ilen);
    return 0;
}

static inline int esp_md5_finish(esp_md5_context *ctx, unsigned char output[ESP_ROM_MD5_DIGEST_LEN])
{
    esp_rom_md5_final(output, &ctx->ctx);
    return 0;
}

static inline int esp_md5(const void *input, size_t ilen,
                          unsigned char output[ESP_ROM_MD5_DIGEST_LEN])
{
    esp_md5_context ctx;
    esp_md5_init(&ctx);
    esp_md5_starts(&ctx);
    esp_md5_update(&ctx, input, ilen);
    esp_md5_finish(&ctx, output);
    esp_md5_free(&ctx);
    return 0;
}
