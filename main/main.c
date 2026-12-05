#include <stdio.h>

#include "app.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

#include "pcnt_hal.h"


static const char *TAG = "main";


void app_main(void)
{
    /*if (!app_init())
    {
        ESP_LOGE(TAG, "app_init failed");
        return;
    }
    ESP_LOGI(TAG, "app_init success");*/

     hal_pcnt_cfg_t cfg =
    {
        .unit      = 0,
        .pin_a     = 18,      // 按你实际接线改
        .pin_b     = 19,
        .glitch_ns = 1000,
        .pullup    = false,
        .invert    = false,
    };

    if (!hal_pcnt_init(&cfg))
    {
        ESP_LOGE(TAG, "pcnt init failed");
        return;
    }

    int16_t last = 0;

    while (1)
    {
        int16_t now = 0;

        if (hal_pcnt_get_count(0, &now) && (now != last))
        {
            ESP_LOGI(TAG, "count = %d", now);
            last = now;
        }

        vTaskDelay(pdMS_TO_TICKS(100));
    }
}
