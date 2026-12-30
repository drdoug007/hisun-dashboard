#ifndef BLE_SERVER_H
#define BLE_SERVER_H

#include <stdbool.h>
#include <stddef.h>
#include "esp_err.h"

/**
 * BLE GATT server for the HiSun dashboard
 * (see docs/hisun-dashboard-ble-plan.md).
 *
 * Advertises as "HiSun-MT05" and exposes engine telemetry as a
 * Notify characteristic so an iPhone/iPad (or nRF Connect, for bench
 * testing) receives live metrics at 5-10 Hz.
 *
 * Up to CONFIG_BT_NIMBLE_MAX_CONNECTIONS clients may be connected at
 * once (e.g. the phone app and the Waveshare AMOLED display); whenever
 * there is room for another the device keeps re-advertising, and every
 * notification is fanned out to all subscribed clients.
 */

/* Maximum size of one metrics payload (JSON). */
#define BLE_SERVER_MAX_PAYLOAD 128

/* Advertised device name (plan section 1). */
#define BLE_DEVICE_NAME "HiSun-MT05"

/**
 * Initialize the NimBLE host stack, register the GATT service and
 * start advertising. Call once, after nvs_flash_init().
 *
 * @return ESP_OK on success
 */
esp_err_t ble_server_init(void);

/**
 * Store the latest metrics snapshot and, for every client that is
 * connected and subscribed, push it via GATT Notify.
 *
 * Safe to call from any task.
 *
 * @param data  Payload bytes (packed engine_metrics_t,
 *              <= BLE_SERVER_MAX_PAYLOAD)
 * @param len   Payload length
 * @return ESP_OK if the snapshot was stored (and not-subscribed is
 *         not an error); ESP_FAIL if at least one client was
 *         subscribed but no notify was delivered
 */
esp_err_t ble_server_notify_metrics(const uint8_t *data, size_t len);

/**
 * True while at least one client is subscribed to the metrics
 * characteristic.
 */
bool ble_server_is_subscribed(void);

/**
 * Start the mock telemetry task (10 Hz fake engine data).
 *
 * Bench-testing stand-in until the K-Line poller (Phase 3 of the BLE
 * plan) feeds real ECU values. Do not call once that is in place.
 */
esp_err_t ble_server_start_mock(void);

#endif /* BLE_SERVER_H */
