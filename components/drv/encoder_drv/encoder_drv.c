#include "encoder_drv.h"

#include <string.h>

#include "pcnt_hal.h"
#include "esp_log.h"


static const char *TAG = "drv_encoder";


// 一路编码器的内部状态
struct drv_encoder
{
    bool             used;       // 池槽位是否被占用
    drv_encoder_cfg_t cfg;       // 配置副本
    int32_t          last_raw;   // 上次读到的 32 位计数
    int64_t          total;      // 累计计数
    int32_t          delta;      // 上次 update 以来的增量
};

static struct drv_encoder s_pool[DRV_ENCODER_MAX]; // 静态池

// 初始化一路编码器
drv_encoder_t *drv_encoder_init(const drv_encoder_cfg_t *cfg)
{
    if (cfg == NULL)
    {
        return NULL;
    }

    // 查找空闲槽位
    struct drv_encoder *enc = NULL;

    for (int i = 0; i < DRV_ENCODER_MAX; i++)// 遍历所有编码器
    {
        if (!s_pool[i].used)// 如果该槽位未被使用
        {
            enc = &s_pool[i];// 将该槽位分配给新编码器
            break;
        }
    }

    if (enc == NULL)// 如果没有空闲槽位
    {
        ESP_LOGE(TAG, "pool full");
        return NULL;
    }

    if (!hal_pcnt_init(&(hal_pcnt_cfg_t)
    {
            .unit      = cfg->unit,      // PCNT 单元
            .pin_a     = cfg->pin_a,     // A 相
            .pin_b     = cfg->pin_b,     // B 相
            .glitch_ns = cfg->glitch_ns, // 毛刺滤波，0 = 关闭
            .pullup    = cfg->pullup,    // 内部上拉
            .invert    = cfg->invert,    // 计数方向取反
    }
    ))
    {
        ESP_LOGE(TAG, "pcnt init failed: unit %d", cfg->unit);
        return NULL;
    }

    memset(enc, 0, sizeof(*enc));  // 初始化编码器状态

    enc->cfg      = *cfg;  // 保存配置副本
    enc->last_raw = 0;     // 上次读到的 16 位计数
    enc->total    = 0;     // 累计计数
    enc->delta    = 0;     // 上次 update 以来的增量
    enc->used     = true;  // 标记为已使用

    ESP_LOGI(TAG, "ready: unit %d A=%d B=%d", cfg->unit, cfg->pin_a, cfg->pin_b);

    return enc;
}

// 周期调用，累加计数
bool drv_encoder_update(drv_encoder_t *enc)
{
    if (enc == NULL || !enc->used)
    {
        return false;
    }

    int32_t raw = 0;// 读取当前 32 位计数

    if (!hal_pcnt_get_count(enc->cfg.unit, &raw)) // 读当前 32 位计数
    {
        return false;
    }

    int32_t diff = raw - enc->last_raw; // 先算普通差值

    // PCNT 到 ±32767 会直接清 0，不是补码回绕，这里修正回来
    if (diff < -16384)
    {
        diff += 32768; // 正向越过 +32767 被清 0
    }
    else if (diff > 16384)
    {
        diff -= 32768; // 反向越过 -32768 被清 0
    }

    enc -> last_raw = raw;  // 更新上次读到的计数
    enc -> delta    = diff; // 更新上次 update 以来的增量
    enc -> total   += diff; // 累加到 64 位

    return true;
}

// 取累计计数
bool drv_encoder_get_count(const drv_encoder_t *enc, int64_t *out_count)
{
    if (enc == NULL || !enc->used || out_count == NULL)
    {
        return false;
    }

    *out_count = enc->total; // 返回累计计数
    return true;
}

// 取上次 update 以来的增量
bool drv_encoder_get_delta(const drv_encoder_t *enc, int32_t *out_delta)
{
    if (enc == NULL || !enc->used || out_delta == NULL)
    {
        return false;
    }

    *out_delta = enc->delta; // 返回上次 update 以来的增量
    return true;
}

// 清零累计值和增量
bool drv_encoder_reset(drv_encoder_t *enc)
{
    if (enc == NULL || !enc->used) // 检查编码器是否有效
    {
        return false;
    }

    if (!hal_pcnt_reset(enc->cfg.unit)) // 重置 PCNT 单元
    {
        return false;
    }

    enc->last_raw = 0; // 上次读到的 16 位计数
    enc->total    = 0; // 累计计数
    enc->delta    = 0; // 上次 update 以来的增量

    return true;
}

// 反初始化，归还池槽位
bool drv_encoder_deinit(drv_encoder_t *enc)
{
    if (enc == NULL || !enc->used)
    {
        return false;
    }

    hal_pcnt_deinit(enc->cfg.unit); // 反初始化 PCNT 单元

    memset(enc, 0, sizeof(*enc)); // 清空后 used = false

    return true;
}


