#include <stdio.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

#include "tb6612_drv.h"
#include "encoder_drv.h"
#include "pcnt_hal.h"


static const char *TAG = "sweep";

#define TEST_CPR        1560.0f   // 输出轴一圈计数
#define SETTLE_MS       1000      // 每档先稳定 1s
#define SAMPLE_MS       2000      // 再采样 2s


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

    if (!tb6612_init(&mot_cfg))
    {
        ESP_LOGE(TAG, "tb6612 init failed");
        return;
    }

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

    ESP_LOGI(TAG, "duty -> rpm sweep start");

    for (int pct = 0; pct <= 100; pct += 10)
    {
        tb6612_set(TB6612_CH_A, (int16_t)(pct * 10));

        // 先稳定
        for (int i = 0; i < (SETTLE_MS / 10); i++)
        {
            drv_encoder_update(enc);
            vTaskDelay(pdMS_TO_TICKS(10));
        }

        int64_t t1 = 0;
        drv_encoder_get_count(enc, &t1);

        // 采样
        for (int i = 0; i < (SAMPLE_MS / 10); i++)
        {
            drv_encoder_update(enc);

            if ((i % 10) == 0) // 每 100ms 打一次原始计数
            {
                int32_t raw = 0;
                hal_pcnt_get_count(0, &raw);
                ESP_LOGI(TAG, "duty=%3d%% raw=%ld", pct, (long)raw);
            }

            vTaskDelay(pdMS_TO_TICKS(10));
        }

        int64_t t2 = 0;
        drv_encoder_get_count(enc, &t2);

        float cps = (float)(t2 - t1) / (SAMPLE_MS / 1000.0f);
        float rpm = cps * 60.0f / TEST_CPR;

        ESP_LOGI(TAG, "duty=%3d%%  rpm=%7.1f", pct, rpm);
    }

    tb6612_coast(TB6612_CH_A);
    ESP_LOGI(TAG, "sweep done, motor coasting");

    while (1)
    {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}