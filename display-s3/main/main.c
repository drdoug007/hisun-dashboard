#include "ble_client.h"
#include "display.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"

void app_main(void)
{
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    ESP_ERROR_CHECK(display_init());
    ESP_ERROR_CHECK(ble_client_init());

    engine_metrics_t m;
    uint32_t age_ms;
    while (1) {
        bool valid = ble_client_get_metrics(&m, &age_ms);
        bool stale = (!valid || age_ms > 1000);
        display_update(valid ? &m : NULL, stale, valid);
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}