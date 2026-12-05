#include "motor_svc.h"

#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"


static const char *TAG = "motor_svc";


// 一路电机服务的内部状态
struct svc_motor
{
    bool            used;        // 池槽位是否占用
    svc_motor_cfg_t cfg;         // 配置副本
    int64_t         last_total;  // 上次的总计数
    TickType_t      last_tick;   // 上次 update 的 tick
    float           rpm;         // 原始实测转速
};

static struct svc_motor s_pool[SVC_MOTOR_MAX]; // 静态池

// 初始化一路电机服务
svc_motor_t *svc_motor_init(const svc_motor_cfg_t *cfg)
{
    if (cfg == NULL || cfg->enc == NULL || cfg->cpr <= 0.0f)
    {
        return NULL;
    }

    struct svc_motor *m = NULL; 

    for (int i = 0; i < SVC_MOTOR_MAX; i++) // 查找空闲槽位
    {
        if (!s_pool[i].used) 
        {
            m = &s_pool[i]; 
            break;
        }
    }

    if (m == NULL) // 没有空闲槽位
    {
        ESP_LOGE(TAG, "pool full");
        return NULL;
    }

    memset(m, 0, sizeof(*m)); // 初始化空状态

    m->cfg        = *cfg;                // 复制配置
    m->last_total = 0;                   // 初始化总计数
    m->last_tick  = xTaskGetTickCount(); // 初始化上次 update 的 tick
    m->rpm        = 0.0f;                // 初始化的转速
    m->used       = true;                // 标记为已占用

    ESP_LOGI(TAG, "ready: ch=%d cpr=%.0f", cfg->ch, cfg->cpr);

    return m;
}

// 周期调用：更新编码器、计算原始转速
bool svc_motor_update(svc_motor_t *m)
{
    if (m == NULL || !m->used)
    {
        return false;
    }

    if (!drv_encoder_update(m->cfg.enc)) // 更新编码器
    {
        return false;
    }

    int64_t total = 0;

    if (!drv_encoder_get_count(m->cfg.enc, &total)) // 获取当前总计数
    {
        return false;
    }

    TickType_t now_tick = xTaskGetTickCount(); // 获取当前 tick
    uint32_t   dt_ms    = (uint32_t)((now_tick - m->last_tick) * portTICK_PERIOD_MS); // 计算时间间隔

    if (dt_ms == 0) // 时间间隔为 0，直接返回
    {
        return true;
    }

    int64_t delta = total - m->last_total; // 计算总计数变化

    m->rpm = (float)delta * 1000.0f / (float)dt_ms * 60.0f / m->cfg.cpr; // 计算原始转速

    m->last_total = total; // 更新上次总计数
    m->last_tick  = now_tick; // 更新上次 update 的 tick

    return true;
}

// 开环输出
bool svc_motor_set_output(svc_motor_t *m, int16_t out)
{
    if (m == NULL || !m->used)
    {
        return false;
    }

    if (out > 1000) // 限制输出范围
    {
        out = 1000;
    }
    else if (out < -1000) // 限制输出范围
    {
        out = -1000;
    }

    return tb6612_set(m->cfg.ch, out); // 设置输出
}

// 刹车
bool svc_motor_brake(svc_motor_t *m)
{
    if (m == NULL || !m->used) // 检查是否已初始化
    {
        return false;
    }

    return tb6612_brake(m->cfg.ch); // 刹车
}

// 滑行
bool svc_motor_coast(svc_motor_t *m)
{
    if (m == NULL || !m->used)
    {
        return false;
    }

    return tb6612_coast(m->cfg.ch); // 滑行
}

// 停止：输出 0 + 刹车
bool svc_motor_stop(svc_motor_t *m)
{
    if (m == NULL || !m->used)
    {
        return false;
    }

    tb6612_set(m->cfg.ch, 0);

    return tb6612_brake(m->cfg.ch);
}

// 原始实测转速
bool svc_motor_get_rpm(const svc_motor_t *m, float *out_rpm)
{
    if (m == NULL || !m->used || out_rpm == NULL)
    {
        return false;
    }

    *out_rpm = m->rpm; // 返回原始转速

    return true;
}

// 累计位置
bool svc_motor_get_counts(const svc_motor_t *m, int64_t *out_counts)
{
    if (m == NULL || !m->used || out_counts == NULL)
    {
        return false;
    }

    return drv_encoder_get_count(m->cfg.enc, out_counts); // 获取当前总计数
}

// 位置清零
bool svc_motor_reset(svc_motor_t *m)
{
    if (m == NULL || !m->used)
    {
        return false;
    }

    if (!drv_encoder_reset(m->cfg.enc)) // 重置编码器
    {
        return false;
    }

    m->last_total = 0;  // 重置上次总计数
    m->last_tick  = xTaskGetTickCount(); // 重置上次 update 的 tick
    m->rpm        = 0.0f; // 重置转速

    return true;
}

// 反初始化
bool svc_motor_deinit(svc_motor_t *m)
{
    if (m == NULL || !m->used)
    {
        return false;
    }

    tb6612_coast(m->cfg.ch); // 通道先滑行
    memset(m, 0, sizeof(*m)); // 清空状态

    return true;
}

