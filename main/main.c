#include <stdio.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

#include "tb6612_drv.h"
#include "encoder_drv.h"
#include "motor_svc.h"


static const char *TAG = "svc_sweep";

#define TEST_CPR        1560.0f   // 输出轴一圈计数
#define STEP_MS         3000      // 每档 3s
#define SAMPLE_MS       2000      // 后 2s 取平均


// 跑一档占空比，返回平均 RPM
static float s_run_step(svc_motor_t *m, int pct)
{
    svc_motor_set_output(m, (int16_t)(pct * 10));

    // 先稳定 1s
    for (int i = 0; i < ((STEP_MS - SAMPLE_MS) / 10); i++)
    {
        svc_motor_update(m);
        vTaskDelay(pdMS_TO_TICKS(10));
    }

    int64_t t1 = 0;
    svc_motor_get_counts(m, &t1);

    // 采样 2s
    for (int i = 0; i < (SAMPLE_MS / 10); i++)
    {
        svc_motor_update(m);
        vTaskDelay(pdMS_TO_TICKS(10));
    }

    int64_t t2 = 0;
    svc_motor_get_counts(m, &t2);

    float cps = (float)(t2 - t1) / (SAMPLE_MS / 1000.0f);
    float rpm = cps * 60.0f / TEST_CPR;

    ESP_LOGI(TAG, "duty=%3d%%  rpm=%7.1f", pct, rpm);

    return rpm;
}


void app_main(void)
{
    // ---------- TB6612 ----------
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

    if (!tb6612_init(&mot_cfg))
    {
        ESP_LOGE(TAG, "tb6612 init failed");
        return;
    }

    // ---------- 编码器 ----------
    drv_encoder_cfg_t enc_cfg =
    {
        .unit      = 0,
        .pin_a     = 18,
        .pin_b     = 19,
        .glitch_ns = 1000,
        .pullup    = false,
        .invert    = false,
    };

    drv_encoder_t *enc = drv_encoder_init(&enc_cfg);

    if (enc == NULL)
    {
        ESP_LOGE(TAG, "encoder init failed");
        return;
    }

    // ---------- 电机服务 ----------
    svc_motor_cfg_t m_cfg =
    {
        .enc = enc,
        .ch  = TB6612_CH_A,
        .cpr = TEST_CPR,
    };

    svc_motor_t *m = svc_motor_init(&m_cfg);

    if (m == NULL)
    {
        ESP_LOGE(TAG, "motor svc init failed");
        return;
    }

    ESP_LOGI(TAG, "start: 0~10%% then 90~100%%");

    // 0~10%
    for (int pct = 0; pct <= 10; pct++)
    {
        s_run_step(m, pct);
    }

    // 90~100%
    for (int pct = 90; pct <= 100; pct++)
    {
        s_run_step(m, pct);
    }

    svc_motor_coast(m);
    ESP_LOGI(TAG, "done, coasting");

    while (1)
    {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

