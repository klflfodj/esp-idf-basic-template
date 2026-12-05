#include "pcnt_hal.h"

#include <string.h>

#include "driver/gpio.h"
#include "driver/pulse_cnt.h"
#include "esp_log.h"

#define HAL_PCNT_MAX   8 // PCNT 单元数

static pcnt_unit_handle_t    s_unit[HAL_PCNT_MAX];   // PCNT 单元句柄
static pcnt_channel_handle_t s_chan_a[HAL_PCNT_MAX]; // A 相通道句柄
static pcnt_channel_handle_t s_chan_b[HAL_PCNT_MAX]; // B 相通道句柄
static bool                  s_ready[HAL_PCNT_MAX];  // 是否初始化完成


static const char *TAG = "pcnt_hal";


// 初始化 PCNT 单元
bool hal_pcnt_init(const hal_pcnt_cfg_t *cfg)
{
    if (cfg == NULL || cfg -> unit < 0 || cfg -> unit >= HAL_PCNT_MAX)
    {
        return false;
    }

    int unit = cfg -> unit;

    if (s_ready[unit]) 
    {
        return true;
    }

    pcnt_unit_config_t unit_cfg =
    {
        .low_limit = -32768,
        .high_limit = 32767,
        .flags      = { .accum_count = 1 }, 
    };

    if (pcnt_new_unit(&unit_cfg, &s_unit[unit]) != ESP_OK) // 创建 PCNT 单元
    {
        ESP_LOGE(TAG, "unit %d: new_unit failed", unit);
        return false;
    }

    if (cfg -> glitch_ns > 0)
    {
        pcnt_glitch_filter_config_t filter_cfg =  // 毛刺滤波配置
        {
            .max_glitch_ns = cfg->glitch_ns,  // 设置毛刺滤波阈值，单位为纳秒
        };

        if (pcnt_unit_set_glitch_filter(s_unit[unit], &filter_cfg) != ESP_OK) // 设置毛刺滤波
        {
            ESP_LOGW(TAG, "unit %d: glitch filter failed", unit);  
        }
    }

    // 配置 A 相通道
    pcnt_chan_config_t chan_a_cfg =
    {
        .edge_gpio_num  = cfg->pin_a,  // A 相边沿输入引脚
        .level_gpio_num = cfg->pin_b,  // B 相电平输入引脚
        .flags          = { .invert_edge_input = cfg->invert }, // A 相边沿输入是否反向
    };

    // 配置 B 相通道
    pcnt_chan_config_t chan_b_cfg =
    {
        .edge_gpio_num  = cfg->pin_b,  // B 相边沿输入引脚
        .level_gpio_num = cfg->pin_a,  // A 相电平输入引脚
        .flags          = { .invert_edge_input = cfg->invert }, // B 相边沿输入是否反向
    };

     if ((pcnt_new_channel(s_unit[unit], &chan_a_cfg, &s_chan_a[unit]) != ESP_OK) ||
        (pcnt_new_channel(s_unit[unit], &chan_b_cfg, &s_chan_b[unit]) != ESP_OK))  // 创建 A 相通道和 B 相通道
    {
        ESP_LOGE(TAG, "unit %d: new_channel failed", unit);
        return false;
    }

    //  四倍频解码
    pcnt_channel_set_edge_action(s_chan_a[unit],
                                 PCNT_CHANNEL_EDGE_ACTION_DECREASE,
                                 PCNT_CHANNEL_EDGE_ACTION_INCREASE);  // A 相上升沿计数减，下降沿计数加
    pcnt_channel_set_level_action(s_chan_a[unit],
                                  PCNT_CHANNEL_LEVEL_ACTION_KEEP,
                                  PCNT_CHANNEL_LEVEL_ACTION_INVERSE); // A 相高电平保持计数模式，低电平反转计数模式

    pcnt_channel_set_edge_action(s_chan_b[unit],
                                 PCNT_CHANNEL_EDGE_ACTION_INCREASE,
                                 PCNT_CHANNEL_EDGE_ACTION_DECREASE);  // B 相上升沿计数加，下降沿计数减
    pcnt_channel_set_level_action(s_chan_b[unit],
                                  PCNT_CHANNEL_LEVEL_ACTION_KEEP,
                                  PCNT_CHANNEL_LEVEL_ACTION_INVERSE);  // B 相高电平保持计数模式，低电平反转计数模式

    // 上拉配置
    if (cfg->pullup)
    {
        gpio_set_pull_mode(cfg->pin_a, GPIO_PULLUP_ONLY);  // 内部上拉
        gpio_set_pull_mode(cfg->pin_b, GPIO_PULLUP_ONLY);  // 内部上拉
    }          
    
    // 使能并启动
    if (pcnt_unit_enable(s_unit[unit]) != ESP_OK) // 启动 PCNT 单元
    {
        ESP_LOGE(TAG, "unit %d: enable failed", unit);
        return false;
    }

    // 清零计数并启动计数
    pcnt_unit_clear_count(s_unit[unit]);
    // 启动计数 
    pcnt_unit_start(s_unit[unit]);

    s_ready[unit] = true;
    ESP_LOGI(TAG, "unit %d ready: A=%d B=%d", unit, cfg->pin_a, cfg->pin_b);

    return true;
}

// 获取 PCNT 单元计数值
bool hal_pcnt_get_count(int unit, int32_t *out_count)
{
    if (unit < 0 || unit >= HAL_PCNT_MAX || !s_ready[unit] || out_count == NULL)
    {
        return false;
    }

    int value = 0; // 计数器值

    if (pcnt_unit_get_count(s_unit[unit], &value) != ESP_OK) // 获取计数器值
    {
        return false;
    }

    *out_count = value;
    return true;
}

// 重置 PCNT 单元计数值
bool hal_pcnt_reset(int unit)
{
    if ((unit < 0) || (unit >= HAL_PCNT_MAX) || (!s_ready[unit]))
    {
        return false;
    }

    return (pcnt_unit_clear_count(s_unit[unit]) == ESP_OK); // 清零计数器
}

// 反初始化 PCNT 单元
bool hal_pcnt_deinit(int unit)
{
    if (unit < 0 || unit >= HAL_PCNT_MAX || !s_ready[unit])
    {
        return false;
    }

    pcnt_unit_stop(s_unit[unit]);    // 停止计数
    pcnt_unit_disable(s_unit[unit]); // 禁用 PCNT 单元

    if (s_chan_a[unit] != NULL) // 如果 A 相通道句柄不为空，则删除 A 相通道
    { 
        pcnt_del_channel(s_chan_a[unit]); s_chan_a[unit] = NULL; 
    }  
    if (s_chan_b[unit] != NULL) // 如果 B 相通道句柄不为空，则删除 B 相通道
    { 
        pcnt_del_channel(s_chan_b[unit]); s_chan_b[unit] = NULL; 
    }

    pcnt_del_unit(s_unit[unit]);// 删除 PCNT 单元
    s_unit[unit] = NULL;
    s_ready[unit] = false;

    return true;
}