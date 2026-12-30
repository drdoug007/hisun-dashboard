#pragma once

#include "ble_client.h"
#include "esp_err.h"

esp_err_t display_init(void);
void      display_update(const engine_metrics_t *m, bool stale, bool connected);