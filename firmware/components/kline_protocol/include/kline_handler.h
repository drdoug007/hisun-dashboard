#ifndef KLINE_HANDLER_H
#define KLINE_HANDLER_H

#include <stdint.h>
#include "esp_err.h"

/**
 * K-Line Protocol Handler for Delphi MT-05 ECU
 *
 * Implements ISO 14230 (K-Line) communication protocol
 * with proper initialization sequence and packet framing.
 */

/* Protocol timing constants (from ISO 14230) */
#define KLINE_INIT_LOW_MS       25   /* Fast Init: Low period */
#define KLINE_INIT_HIGH_MS      25   /* Fast Init: High period */
#define KLINE_TIMEOUT_MS        100  /* Response timeout */
#define KLINE_KEEPALIVE_MS      3000 /* Keep-alive interval */

/* Maximum packet size for K-Line */
#define KLINE_MAX_PACKET_SIZE   4096

/**
 * Initialize K-Line interface on specified UART
 *
 * @param uart_num UART peripheral number (UART_NUM_0 or UART_NUM_1)
 * @param tx_pin GPIO pin for transmit
 * @param rx_pin GPIO pin for receive
 * @return ESP_OK on success
 */
esp_err_t kline_init(int uart_num, int tx_pin, int rx_pin);

/**
 * Send raw data on K-Line bus
 *
 * @param uart_num UART peripheral number
 * @param data Data to send
 * @param length Data length in bytes
 * @return ESP_OK on success
 */
esp_err_t kline_send(int uart_num, const uint8_t *data, size_t length);

/**
 * Receive data from K-Line bus
 *
 * @param uart_num UART peripheral number
 * @param buffer Output buffer for received data
 * @param max_len Maximum bytes to read
 * @param timeout_ms Read timeout in milliseconds
 * @return Number of bytes read, or ESP_ERR_TIMEOUT on timeout
 */
esp_err_t kline_receive(int uart_num, uint8_t *buffer, size_t max_len, uint32_t timeout_ms);

/**
 * Perform K-Line initialization sequence (Fast Init)
 *
 * Executes the exact timing sequence for ISO 14230 initialization:
 * - Low period (25ms) to send 5-baud header
 * - High period (25ms) to receive sync byte
 * - Then starts standard communication at 10400 baud
 */
esp_err_t kline_fast_init(int uart_num);

/**
 * Calculate K-Line checksum (8-bit sum of data bytes)
 *
 * @param data Data to calculate checksum from
 * @param length Data length
 * @return 8-bit checksum
 */
uint8_t kline_checksum(const uint8_t *data, size_t length);

/**
 * Send command to ECU and wait for response
 *
 * @param uart_num UART peripheral number
 * @param cmd_id Command ID (e.g., 0x21 for ReadData)
 * @param sub_func Sub-function byte (e.g., 0x01 for RPM)
 * @param response Response buffer
 * @param response_len Maximum response length
 * @param timeout_ms Timeout in milliseconds
 * @return ESP_OK on success
 */
esp_err_t kline_send_command(int uart_num, uint8_t cmd_id, uint8_t sub_func,
                             uint8_t *response, size_t response_len, uint32_t timeout_ms);

#endif /* KLINE_HANDLER_H */