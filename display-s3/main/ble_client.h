#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"

typedef struct __attribute__((packed)) {
    uint16_t rpm;          /* offset 0: engine speed, rpm        */
    int16_t  coolant_c;    /* offset 2: coolant temperature, °C  */
    uint8_t  volt_x10;     /* offset 4: battery voltage, 0.1 V   */
    uint8_t  tps;          /* offset 5: throttle position, %     */
} engine_metrics_t;

esp_err_t ble_client_init(void);
bool      ble_client_get_metrics(engine_metrics_t *out, uint32_t *age_ms);