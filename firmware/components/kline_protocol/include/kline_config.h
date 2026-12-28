#ifndef KLINE_CONFIG_H
#define KLINE_CONFIG_H

#include "driver/uart.h"

/* Placeholder pin assignments — update when board schematic is available */
#define KLINE_TX_PIN  2   /* GPIO2 - placeholder; verify against ESP32-C5 strapping/USB pins */
#define KLINE_RX_PIN  3   /* GPIO3 - placeholder; verify against ESP32-C5 strapping/USB pins */
#define KLINE_RTS_PIN UART_PIN_NO_CHANGE
#define KLINE_CTS_PIN UART_PIN_NO_CHANGE

#endif /* KLINE_CONFIG_H */