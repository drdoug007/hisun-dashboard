#include "kline_handler.h"
#include "driver/uart.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "KLINE_PROTO";

esp_err_t kline_init(int uart_num, int tx_pin, int rx_pin)
{
    /* Configure UART Parameters */
    const uart_config_t uart_config = {
        .baud_rate = 10400,  /* K-Line ISO 14230 standard baud rate */
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };

    /* Install UART Driver (rx ring buffer 1024, no tx buffer, no queue,
     * polled mode — ESP-IDF v6 signature: rx, tx, queue_size, queue, intr) */
    ESP_ERROR_CHECK(uart_driver_install(uart_num, 1024, 0, 0, NULL, 0));
    ESP_ERROR_CHECK(uart_param_config(uart_num, &uart_config));
    ESP_ERROR_CHECK(uart_set_pin(uart_num, tx_pin, rx_pin, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE));

    ESP_LOGI(TAG, "K-Line initialized on UART%d", uart_num);
    return ESP_OK;
}

esp_err_t kline_send(int uart_num, const uint8_t *data, size_t length)
{
    int written = uart_write_bytes(uart_num, (const char *)data, length);
    if (written != (int)length) {
        ESP_LOGE(TAG, "Failed to send all data");
        return ESP_FAIL;
    }
    return ESP_OK;
}

esp_err_t kline_receive(int uart_num, uint8_t *buffer, size_t max_len, uint32_t timeout_ms)
{
    int len = uart_read_bytes(uart_num, buffer, max_len, pdMS_TO_TICKS(timeout_ms));
    if (len < 0) {
        return ESP_ERR_TIMEOUT;
    }
    return (esp_err_t)len;  /* Return actual length */
}

esp_err_t kline_fast_init(int uart_num)
{
    ESP_LOGI(TAG, "Performing Fast Init Sequence");

    /* Simplified fast init: drive the UART line directly at 10400 baud
     * and send the start-communication header. A proper ISO 14230 fast
     * init (5-baud sync byte + S1/S2 timing) is left for the hardware
     * bench-testing phase. */

    /* Send test command to ECU - Read RPM example */
    uint8_t request[] = {0x81, 0x11, 0xF1, 0x21, 0x01};
    uint8_t response[32];

    ESP_LOGI(TAG, "Sending: 81 11 F1 21 01");

    /* Write request to ECU */
    uart_write_bytes(uart_num, (const char *)request, sizeof(request));

    /* Read response (timeout 100ms) */
    int len = uart_read_bytes(uart_num, response, sizeof(response), pdMS_TO_TICKS(100));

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

    return ESP_OK;
}

uint8_t kline_checksum(const uint8_t *data, size_t length)
{
    uint8_t sum = 0;
    for (size_t i = 0; i < length; i++) {
        sum += data[i];
    }
    return sum;
}

esp_err_t kline_send_command(int uart_num, uint8_t cmd_id, uint8_t sub_func,
                             uint8_t *response, size_t response_len, uint32_t timeout_ms)
{
    /* Format command message: [81 11 F1 <cmd_id> <sub_func>] */
    uint8_t cmd[6] = {0x81, 0x11, 0xF1, cmd_id, sub_func};

    /* Add checksum */
    cmd[5] = kline_checksum(cmd, 5);

    ESP_LOGI(TAG, "Sending command: %02X %02X", cmd_id, sub_func);

    /* Send command */
    uart_write_bytes(uart_num, (const char *)cmd, sizeof(cmd));

    /* Read response */
    int len = uart_read_bytes(uart_num, response, response_len - 1, pdMS_TO_TICKS(timeout_ms));
    if (len > 0) {
        ((uint8_t *)response)[len] = '\0';  /* Null terminate */
        ESP_LOGI(TAG, "Response: %s", (char *)response);

        return ESP_OK;
    }

    return ESP_ERR_TIMEOUT;
}