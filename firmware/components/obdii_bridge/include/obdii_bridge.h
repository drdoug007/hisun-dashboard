#ifndef OBDII_BRIDGE_H
#define OBDII_BRIDGE_H

#include <stdint.h>
#include "esp_err.h"

/**
 * OBD-II Bridge for Raspberry Pi Communication
 *
 * Handles USB/UART communication between ESP32-C5 and RPi 4
 * for dashboard data transmission.
 */

/* Maximum message size for OBD-II parameters */
#define OBDII_MAX_PARAMS        32
#define OBDII_PARAM_NAME_LEN    16

/**
 * Parameter definition structure
 */
typedef struct {
    uint8_t pid;           /* Parameter ID */
    const char *name;       /* Human readable name */
    uint8_t byte_offset;   /* Byte position in response */
    uint8_t num_bytes;     /* Number of bytes (1-2) */
    float (*scale_func)(uint16_t raw);  /* Scaling function */
} obdii_param_t;

/**
 * ECU data snapshot
 */
typedef struct {
    float rpm;              /* Engine RPM */
    float coolant_temp;     /* Coolant temperature (°C) */
    float throttle_pos;     /* Throttle position (%) */
    float vehicle_speed;    /* Vehicle speed (km/h) */
    float manifold_press;   /* Manifold pressure (kPa) */
    float fuel_level;       /* Fuel level (%) */
    float odometer;         /* Odometer (km) */

    /* Fault codes */
    uint8_t fault_count;
    uint32_t fault_codes[4];

    /* Status flags */
    bool check_engine;
    bool dtc_active;        /* Diagnostic Trouble Code active */
    bool prepared;           /* ECU initialized? */

} obdii_data_t;

/**
 * Packed payload for the BLE Engine Metrics characteristic.
 *
 * Fixed 6-byte little-endian layout — deliberately smaller than the
 * default 23-byte ATT MTU (20 usable) so notifications are never
 * truncated even for clients that do not exchange a larger MTU
 * (see docs/hisun-dashboard-ble-plan.md). Both the Read and the
 * Notify of the metrics characteristic carry exactly this structure.
 *
 * The Raspberry Pi UART bridge keeps the JSON schema; this binary
 * shape is the BLE-client encoding of the same values.
 */
typedef struct __attribute__((packed)) {
    uint16_t rpm;          /* offset 0: engine speed, rpm        */
    int16_t  coolant_c;    /* offset 2: coolant temperature, °C  */
    uint8_t  volt_x10;     /* offset 4: battery voltage, 0.1 V   */
    uint8_t  tps;          /* offset 5: throttle position, %     */
} engine_metrics_t;

_Static_assert(sizeof(engine_metrics_t) == 6,
               "engine_metrics_t must keep its 6-byte client layout");

/**
 * Initialize OBD-II bridge interface
 *
 * @return ESP_OK on success
 */
esp_err_t obdii_bridge_init(void);

/**
 * Read all parameter values from ECU
 *
 * @param data Output structure containing read values
 * @return ESP_OK on success
 */
esp_err_t obdii_read_all(obdii_data_t *data);

/**
 * Send event to Raspberry Pi
 *
 * @param event_id Event identifier
 * @param value Parameter value
 * @return ESP_OK on success
 */
esp_err_t obdii_send_event(uint32_t event_id, float value);

/**
 * Start OBD-II polling task
 *
 * This task periodically reads all parameters and tracks changes.
 */
void obdii_start_task(void);

#endif /* OBDII_BRIDGE_H */