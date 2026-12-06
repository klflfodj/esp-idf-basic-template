#include <stdio.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

#include "tb6612_drv.h"
#include "encoder_drv.h"
#include "motor_svc.h"
#include "pid_svc.h"


static const char *TAG = "pid_test";

#define TEST_CPR     1560.0f
#define FF_SLOPE     4.53f    // 输出量/rpm
#define FF_OFFSET    38.0f    // 输出量，约 3.8% 占空比
#define FF_MIN       110.0f   // 启动补偿，约 11%

// 前馈函数
static float s_feedforward(float target)
{
    if (target > 0.0f)
    {
        float ff = FF_OFFSET + target * FF_SLOPE;
        return (ff < FF_MIN) ? FF_MIN : ff;
    }

    if (target < 0.0f)
    {
        float ff = FF_OFFSET + (-target) * FF_SLOPE;
        return (ff < FF_MIN) ? -FF_MIN : -ff;
    }

    return 0.0f;
}

// 运行目标值
static void s_run_target(svc_motor_t *m, svc_pid_t *pid,
                         float target, int ms)
{
    static float s_prev_target = 0.0f;

    // 换向先停一拍、清积分
    if ((target * s_prev_target) < 0.0f)
    {
        svc_motor_set_output(m, 0);
        svc_pid_reset(pid);
        vTaskDelay(pdMS_TO_TICKS(20));
    }

    s_prev_target = target;

    int64_t last_log = 0;

    for (int i = 0; i < ms / 10; i++)
    {
        svc_motor_update(m);

        float rpm = 0.0f;
        svc_motor_get_rpm(m, &rpm);

        float out = s_feedforward(target) + svc_pid_compute(pid, target, rpm, 0.01f);

        if (out > 1000.0f)  out = 1000.0f;
        if (out < -1000.0f) out = -1000.0f;

        svc_motor_set_output(m, (int16_t)out);

        if ((i % 10) == 0)
        {
            ESP_LOGI(TAG, "target=%6.1f rpm=%7.1f out=%6.0f", target, rpm, out);
        }

        vTaskDelay(pdMS_TO_TICKS(10));
    }
}


void app_main(void)
{
    tb6612_cfg_t mot_cfg =
    {
        .stby_pin = 26,
        .pwma_pin = 27, 
        .ain1_pin = 14, 
        .ain2_pin = 12,
        .pwmb_pin = 33, 
        .bin1_pin = 32, 
        .bin2_pin = 15,
        .pwm_freq = 20000, 
        .invert_a = false, 
        .invert_b = false,
    };

    if (!tb6612_init(&mot_cfg)) { ESP_LOGE(TAG, "tb6612 fail"); return; }

    drv_encoder_cfg_t enc_cfg =
    {
        .unit = 0, 
        .pin_a = 18, 
        .pin_b = 19,
        .glitch_ns = 1000, 
        .pullup = false, 
        .invert = false,
    };

    drv_encoder_t *enc = drv_encoder_init(&enc_cfg);
    if (enc == NULL) { ESP_LOGE(TAG, "enc fail"); return; }

    svc_motor_cfg_t m_cfg = { .enc = enc, .ch = TB6612_CH_A, .cpr = TEST_CPR };
    svc_motor_t *m = svc_motor_init(&m_cfg);
    if (m == NULL) { ESP_LOGE(TAG, "svc fail"); return; }

    svc_pid_t pid;
    svc_pid_cfg_t pid_cfg =
    {
        .kp = 2.0f,
        .ki = 1.0f,
        .kd = 0.0f,
        .out_max = 1000.0f,
        .integral_max = 400.0f,
    };

    if (!svc_pid_init(&pid, &pid_cfg)) { ESP_LOGE(TAG, "pid fail"); return; }

    ESP_LOGI(TAG, "step test start");

    s_run_target(m, &pid,   0.0f, 2000);
    s_run_target(m, &pid,  50.0f, 4000);
    s_run_target(m, &pid, 100.0f, 4000);
    s_run_target(m, &pid, 150.0f, 4000);
    s_run_target(m, &pid, 100.0f, 4000);
    s_run_target(m, &pid,  50.0f, 4000);
    s_run_target(m, &pid,   0.0f, 3000);

    svc_motor_coast(m);
    ESP_LOGI(TAG, "done");

    while (1)
    {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

