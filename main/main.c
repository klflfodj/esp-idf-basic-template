#include <stdio.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

#include "tb6612_drv.h"
#include "encoder_drv.h"


static const char *TAG = "motor_test";

#define TEST_CPR        1560.0f   // 输出轴一圈计数
#define RAMP_STEP_MS    50        // 每步 50ms
#define RAMP_STEP_PCT   1         // 每步 1%，100 步 = 5 秒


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

    // ---------- 三角波 0 → 100 → 0 → -100 → 0 ----------
    int16_t pct = 0;
    int8_t  dir = 1;

    int64_t last_log_us   = (int64_t)xTaskGetTickCount() * portTICK_PERIOD_MS * 1000;
    int64_t last_total    = 0;

    while (1)
    {
        tb6612_set(TB6612_CH_A, (int16_t)(pct * 10));   // -1000 ~ 1000

        drv_encoder_update(enc);

        // 每 50ms 走一步
        vTaskDelay(pdMS_TO_TICKS(RAMP_STEP_MS));

        pct = (int16_t)(pct + dir * RAMP_STEP_PCT);

        if (pct >= 100)
        {
            pct = 100;
            dir = -1;
        }
        else if (pct <= -100)
        {
            pct = -100;
            dir = 1;
        }

        // 每 500ms 打一次
        int64_t now_us = (int64_t)xTaskGetTickCount() * portTICK_PERIOD_MS * 1000;

        if ((now_us - last_log_us) >= 500000)
        {
            int64_t total = 0;
            drv_encoder_get_count(enc, &total);

            float dt_s = (float)(now_us - last_log_us) / 1000000.0f;
            float cps  = (float)(total - last_total) / dt_s;
            float rpm  = cps * 60.0f / TEST_CPR;

            ESP_LOGI(TAG, "pct=%4d total=%lld cps=%7.0f rpm=%7.1f",
                     pct, (long long)total, cps, rpm);

            last_total  = total;
            last_log_us = now_us;
        }
    }
}
