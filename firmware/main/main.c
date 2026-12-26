#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/uart.h"
#include "esp_system.h"
#include "esp_log.h"
#include "nvs_flash.h"

static const char *TAG = "HISUN_MAIN";

/* K-Line protocol constants */
#define KLINE_BAUD_RATE 10400
#define UART_PORT_NUM UART_NUM_0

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

    /* Configure UART for K-Line communication */
    const uart_config_t uart_config = {
        .baud_rate = KLINE_BAUD_RATE,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };

    /* Install UART driver */
    ESP_ERROR_CHECK(uart_driver_install(UART_PORT_NUM, 1024, 0, NULL, UART_HW_FLOWCTRL_DISABLE, 0));
    ESP_ERROR_CHECK(uart_param_config(UART_PORT_NUM, &uart_config));
    ESP_ERROR_CHECK(uart_set_pin(UART_PORT_NUM, TX_PIN, RX_PIN, RTS_PIN, CTS_PIN));

    ESP_LOGI(TAG, "UART initialized for K-Line at %d baud", KLINE_BAUD_RATE);

    /* Main communication loop */
    while (1) {
        /* Send test command to ECU - Read RPM example */
        uint8_t request[] = {0x81, 0x11, 0xF1, 0x21, 0x01};
        uint8_t response[32];

        ESP_LOGI(TAG, "Sending: 81 11 F1 21 01");

        /* Write request to ECU */
        uart_write_bytes(UART_PORT_NUM, (const char *)request, sizeof(request));

        /* Read response (timeout 100ms) */
        int len = uart_read_bytes(UART_PORT_NUM, response, sizeof(response), pdMS_TO_TICKS(100));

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