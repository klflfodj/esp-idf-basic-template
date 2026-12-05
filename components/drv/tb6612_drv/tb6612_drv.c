#include "tb6612_drv.h"

#include <string.h>

#include "gpio_hal.h"
#include "pwm_hal.h"
#include "esp_log.h"


static const char *TAG = "tb6612_drv";


#define TB6612_OUT_MAX   1000              // 输出范围
#define TB6612_PWM_MAX   HAL_PWM_DUTY_MAX  // PWM 满占空比


// 单路通道的引脚与状态
typedef struct
{
    int     pwm_pin;  // PWM 引脚
    int     in1_pin;  // 方向 1 引脚
    int     in2_pin;  // 方向 2 引脚
    bool    invert;   // 方向取反
    int16_t last_out; // 上次输出值
} tb6612_ch_ctx_t; // TB6612 单路通道上下文结构体

static tb6612_cfg_t     s_cfg;       // 配置副本
static tb6612_ch_ctx_t  s_ch[2];     // A / B 两路
static bool             s_ready;     // 是否初始化完成

// 把 -1000~1000 映射成 PWM 占空比
static uint32_t s_out_to_duty(int16_t output)
{
    uint32_t mag = (uint32_t)((output < 0) ? -output : output); // 取绝对值

    return mag * TB6612_PWM_MAX / TB6612_OUT_MAX; // 映射成占空比
}

// 设置一路的方向脚和 PWM
static void s_ch_apply(tb6612_ch_t ch, int16_t output)
{
    tb6612_ch_ctx_t *ctx = &s_ch[ch]; // 获取通道上下文

    if (output == 0) // 输出为 0，滑行
    {
        hal_gpio_set_level(ctx->in1_pin, false); // 方向脚拉低
        hal_gpio_set_level(ctx->in2_pin, false); // 方向脚拉低
        hal_pwm_set_duty(ctx->pwm_pin, 0); // PWM 占空比设为 0
        return;
    }

    bool forward = (output > 0); // 正数为正转，负数为反转转

    if (ctx->invert) // 方向取反
    {
        forward = !forward; // 取反
    }

    if (forward) // 正转
    {
        hal_gpio_set_level(ctx->in1_pin, true);  // 方向脚拉高
        hal_gpio_set_level(ctx->in2_pin, false); // 方向脚拉低
    }
    else
    {
        hal_gpio_set_level(ctx->in1_pin, false); // 方向脚拉低
        hal_gpio_set_level(ctx->in2_pin, true);  // 方向脚拉高
    }

    hal_pwm_set_duty(ctx->pwm_pin, s_out_to_duty(output)); // 设置 PWM 占空比
}

// 初始化 TB6612
bool tb6612_init(const tb6612_cfg_t *cfg)
{
    if (cfg == NULL) 
    {
        return false;
    }

    if (s_ready) // 已初始化
    {
        return true;
    }

    memset(&s_cfg, 0, sizeof(s_cfg)); // 初始化配置副本
    memset(s_ch, 0, sizeof(s_ch));     // 初始化通道上下文

    s_cfg = *cfg; // 复制配置到副本副本

    s_ch[TB6612_CH_A].pwm_pin  = cfg->pwma_pin;  // A 通道 PWM 引脚
    s_ch[TB6612_CH_A].in1_pin  = cfg->ain1_pin;  // A 通道方向 1 引脚
    s_ch[TB6612_CH_A].in2_pin  = cfg->ain2_pin;  // A 通道方向 2 引脚
    s_ch[TB6612_CH_A].invert   = cfg->invert_a;  // A 通道方向取反

    s_ch[TB6612_CH_B].pwm_pin  = cfg->pwmb_pin;  // B 通道 PWM 引脚
    s_ch[TB6612_CH_B].in1_pin  = cfg->bin1_pin;  // B 通道方向 1 引脚
    s_ch[TB6612_CH_B].in2_pin  = cfg->bin2_pin;  // B 通道方向 2 引脚
    s_ch[TB6612_CH_B].invert   = cfg->invert_b;  // B 通道方向取反

    // STBY 先拉低，避免初始化过程中电机抖动
    if (!hal_gpio_init(cfg->stby_pin, HAL_GPIO_MODE_OUTPUT, HAL_GPIO_PULL_NONE, HAL_GPIO_INTR_DISABLE))
    {
        ESP_LOGE(TAG, "stby gpio init failed");
        return false;
    }
    hal_gpio_set_level(cfg->stby_pin, false);

    // 两路的方向脚初始化成低
    for (int i = 0; i < 2; i++)
    {
        if (!hal_gpio_init(s_ch[i].in1_pin, HAL_GPIO_MODE_OUTPUT, HAL_GPIO_PULL_NONE, HAL_GPIO_INTR_DISABLE) ||
            !hal_gpio_init(s_ch[i].in2_pin, HAL_GPIO_MODE_OUTPUT, HAL_GPIO_PULL_NONE, HAL_GPIO_INTR_DISABLE)) // 初始化方向脚
        {
            ESP_LOGE(TAG, "dir gpio init failed");
            return false;
        }

        hal_gpio_set_level(s_ch[i].in1_pin, false); // 方向脚拉低
        hal_gpio_set_level(s_ch[i].in2_pin, false); // 方向脚拉低
    }

    // 两路 PWM，初始占空比 0
    hal_pwm_timer_cfg_t pwm_a =
    {
        .pin     = s_ch[TB6612_CH_A].pwm_pin, // A 通道 PWM 引脚
        .freq_hz = cfg->pwm_freq,             // PWM 频率
        .duty    = 0,                         // PWM 占空比设为 0
    };

    hal_pwm_timer_cfg_t pwm_b =
    {
        .pin     = s_ch[TB6612_CH_B].pwm_pin, // B 通道 PWM 引脚
        .freq_hz = cfg->pwm_freq,             // PWM 频率
        .duty    = 0,                         // PWM 占空比设为 0
    };

    if (!hal_pwm_init(&pwm_a) || !hal_pwm_init(&pwm_b)) // 初始化 PWM 通道
    {
        ESP_LOGE(TAG, "pwm init failed");
        return false;
    }

    // 最后拉高 STBY
    hal_gpio_set_level(cfg->stby_pin, true);

    s_ch[TB6612_CH_A].last_out = 0; // A 通道上次输出值设为 0
    s_ch[TB6612_CH_B].last_out = 0; // B 通道上次输出值设为 0
    s_ready = true;

    ESP_LOGI(TAG, "ready: A=%d/%d/%d B=%d/%d/%d stby=%d",
             cfg->pwma_pin, cfg->ain1_pin, cfg->ain2_pin,
             cfg->pwmb_pin, cfg->bin1_pin, cfg->bin2_pin,
             cfg->stby_pin);

    return true;
}

// 设置有符号输出
bool tb6612_set(tb6612_ch_t ch, int16_t output)
{
    if ((!s_ready) || (ch >= 2)) // 未初始化或通道错误
    {
        return false;
    }

    if (output > TB6612_OUT_MAX) // 输出超出范围
    {
        output = TB6612_OUT_MAX;
    }
    else if (output < -TB6612_OUT_MAX) // 输出超出范围
    {
        output = -TB6612_OUT_MAX;
    }

    if (output == s_ch[ch].last_out) // 输出未改变
    {
        return true;
    }

    s_ch[ch].last_out = output; // 更新上次输出值
    s_ch_apply(ch, output); // 应用输出值

    return true;
}

// 刹车：两方向脚同高，PWM 0
bool tb6612_brake(tb6612_ch_t ch)
{
    if ((!s_ready) || (ch >= 2))
    {
        return false;
    }

    hal_gpio_set_level(s_ch[ch].in1_pin, true); // 方向脚拉高
    hal_gpio_set_level(s_ch[ch].in2_pin, true); // 方向脚拉高
    hal_pwm_set_duty(s_ch[ch].pwm_pin, 0);      // PWM 占空比设为 0

    s_ch[ch].last_out = 0; // 更新上次输出值
    return true;
}


// 滑行：两方向脚同低，PWM 0
bool tb6612_coast(tb6612_ch_t ch)
{
    if ((!s_ready) || (ch >= 2))
    {
        return false;
    }

    hal_gpio_set_level(s_ch[ch].in1_pin, false); // 方向脚拉低
    hal_gpio_set_level(s_ch[ch].in2_pin, false); // 方向脚拉低
    hal_pwm_set_duty(s_ch[ch].pwm_pin, 0);      // PWM 占空比设为 0

    s_ch[ch].last_out = 0; // 更新上次输出值
    return true;
}

// 整芯片待机
bool tb6612_standby(void)
{
    if (!s_ready) // 未初始化
    {
        return false;
    }

    tb6612_coast(TB6612_CH_A); // A 通道滑行
    tb6612_coast(TB6612_CH_B); // B 通道滑行
    hal_gpio_set_level(s_cfg.stby_pin, false); // STBY 拉低

    return true;
}


// 退出待机
bool tb6612_wakeup(void)
{
    if (!s_ready)
    {
        return false;
    }

    hal_gpio_set_level(s_cfg.stby_pin, true); // STBY 拉高
    return true;
}

// 反初始化
bool tb6612_deinit(void)
{
    if (!s_ready)
    {
        return false;
    }

    tb6612_standby();

    hal_pwm_stop(s_ch[TB6612_CH_A].pwm_pin); // A 通道 PWM 停止
    hal_pwm_stop(s_ch[TB6612_CH_B].pwm_pin); // B 通道 PWM 停止

    s_ready = false; // 反初始化标志位
    return true;
}
