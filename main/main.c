#include <stdio.h>

#include "app.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"


#include "encoder_drv.h"


static const char *TAG = "main";


#define TEST_CPR   1560.0f   // 输出轴一圈的计数，换算用

void app_main(void)
{
    /*if (!app_init())
    {
        ESP_LOGE(TAG, "app_init failed");
        return;
    }
    ESP_LOGI(TAG, "app_init success");*/

     drv_encoder_cfg_t cfg =
    {
        .unit      = 0,
        .pin_a     = 18,
        .pin_b     = 19,
        .glitch_ns = 1000,
        .pullup    = false,
        .invert    = false,
    };

    drv_encoder_t *enc = drv_encoder_init(&cfg);

    if (enc == NULL)
    {
        ESP_LOGE(TAG, "encoder init failed");
        return;
    }

    int64_t now_us   = (int64_t)xTaskGetTickCount() * portTICK_PERIOD_MS * 1000;
    int64_t last_us  = now_us;
    int64_t last_log = now_us;

    while (1)
    {
        drv_encoder_update(enc);

        now_us = (int64_t)xTaskGetTickCount() * portTICK_PERIOD_MS * 1000;

        if ((now_us - last_log) >= 500000) // 每 500ms 打一次
        {
            int64_t total = 0;
            int32_t delta = 0;

            drv_encoder_get_count(enc, &total);
            drv_encoder_get_delta(enc, &delta);

            float dt_s  = (float)(now_us - last_us) / 1000000.0f;
            float cps   = (float)delta / dt_s;              // counts/s
            float rpm   = cps * 60.0f / TEST_CPR;           // 输出轴 RPM

            ESP_LOGI(TAG, "total=%lld delta=%ld cps=%.0f rpm=%.1f",
                     (long long)total, (long)delta, cps, rpm);// 打印累计计数、增量、速度、RPM

            last_log = now_us;
        }

        last_us = now_us;

        vTaskDelay(pdMS_TO_TICKS(10));
    }
}
