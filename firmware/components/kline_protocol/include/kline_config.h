#ifndef KLINE_CONFIG_H
#define KLINE_CONFIG_H

#include <driver/uart.h>
#include "sdkconfig.h"

/* K-Line bus port and pin mapping.
 *
 * Production hardware (ESP32-C5): K-Line on UART0.
 *
 * Stand-in test hardware (ESP32-C6): K-Line on UART1, leaving UART0
 * free for the 115200-baud debug console so log output stays readable
 * while verifying the firmware on a dev board.
 */
#if CONFIG_IDF_TARGET_ESP32C6
#define KLINE_UART_NUM UART_NUM_1
#else
#define KLINE_UART_NUM UART_NUM_0
#endif

/* Placeholder pin assignments — update when board schematic is available */
#define KLINE_TX_PIN  2   /* GPIO2 - placeholder; verify against strapping/USB pins */
#define KLINE_RX_PIN  3   /* GPIO3 - placeholder; verify against strapping/USB pins */
#define KLINE_RTS_PIN UART_PIN_NO_CHANGE
#define KLINE_CTS_PIN UART_PIN_NO_CHANGE

#endif /* KLINE_CONFIG_H */