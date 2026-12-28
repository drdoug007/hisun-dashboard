#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/uart.h"
#include "esp_system.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "kline_handler.h"
#include "kline_config.h"
#include "obdii_bridge.h"
#include "ble_server.h"

static const char *TAG = "HISUN_MAIN";

/* K-Line protocol constants (port/pins from kline_config.h) */
#define KLINE_BAUD_RATE 10400

/* MT-05 addressing */
#define ECU_PHYSICAL_ADDR 0x11
#define TESTER_ADDRESS    0xF1

void app_main(void) {
    ESP_LOGI(TAG, "Starting HiSun Dashboard Firmware");

    /* Initialize NVS flash */
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    /* Configure UART for K-Line communication via the protocol component
     * (pin mapping comes from kline_config.h — placeholders until the
     * board schematic is final) */
    ESP_ERROR_CHECK(kline_init(KLINE_UART_NUM, KLINE_TX_PIN, KLINE_RX_PIN));
    ESP_ERROR_CHECK(obdii_bridge_init());
    ESP_ERROR_CHECK(ble_server_init());

    ESP_LOGI(TAG, "K-Line initialized on UART%d at %d baud", (int)KLINE_UART_NUM, KLINE_BAUD_RATE);

    /* Mock engine telemetry for bench testing; replaced by the K-Line
     * poller once the ECU side is working (BLE plan Phase 3) */
    ESP_ERROR_CHECK(ble_server_start_mock());

    /* Main communication loop */
    while (1) {
        /* Send test command to ECU - Read RPM example */
        uint8_t request[] = {0x81, 0x11, 0xF1, 0x21, 0x01};
        uint8_t response[32];

        ESP_LOGI(TAG, "Sending: 81 11 F1 21 01");

        /* Write request to ECU */
        uart_write_bytes(KLINE_UART_NUM, (const char *)request, sizeof(request));

        /* Read response (timeout 100ms) */
        int len = uart_read_bytes(KLINE_UART_NUM, response, sizeof(response), pdMS_TO_TICKS(100));

        if (len > 0) {
            ESP_LOGI(TAG, "Received response (%d bytes)", len);

            /* Print raw response */
            printf("Raw: ");
            for (int i = 0; i < len; i++) {
                printf("%02X ", response[i]);
            }
            printf("\n");

            /* Parse RPM from response (example - adjust based on actual PID layout) */
            if (len >= 4 && response[1] == 0x61) {  /* Service 0x21 with response 0x61 */
                uint16_t rpm_raw = (response[2] << 8) | response[3];
                float rpm = (rpm_raw / 4.0);  /* Typical PID scaling */
                ESP_LOGI(TAG, "RPM: %.1f", rpm);
            }
        } else {
            ESP_LOGW(TAG, "No response from ECU");
        }

        /* Wait before next poll (typical OBD2 polling rate) */
        vTaskDelay(pdMS_TO_TICKS(500));
    }
}