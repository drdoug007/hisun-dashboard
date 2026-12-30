#include "ble_client.h"

#include <string.h>
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/portmacro.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "host/ble_hs.h"
#include "host/util/util.h"

static const char *TAG = "BLE_CLIENT";
static const char *TARGET_NAME = "HiSun-MT05";

/* Replace the placeholder SVC_UUID and METRICS_CHR_UUID with these: */
static const ble_uuid128_t SVC_UUID =
    BLE_UUID128_INIT(0x4b, 0x91, 0x31, 0xc3, 0xc9, 0xc5, 0xcc, 0x8f,
                     0x9e, 0x45, 0xb5, 0x1f, 0x01, 0xc2, 0xaf, 0x4f);
static const ble_uuid128_t METRICS_CHR_UUID =
    BLE_UUID128_INIT(0x4b, 0x91, 0x31, 0xc3, 0xc9, 0xc5, 0xcc, 0x8f,
                     0x9e, 0x45, 0xb5, 0x1f, 0x02, 0xc2, 0xaf, 0x4f);

static uint16_t s_conn_handle = BLE_HS_CONN_HANDLE_NONE;
static uint16_t s_svc_start, s_svc_end;
static uint16_t s_metrics_val_handle;
static uint16_t s_cccd_handle;
static uint8_t  s_own_addr_type;

static portMUX_TYPE     s_lock = portMUX_INITIALIZER_UNLOCKED;
static engine_metrics_t s_latest;
static int64_t          s_last_rx_us;

static void start_scan(void);
static int  gap_event_cb(struct ble_gap_event *event, void *arg);

bool ble_client_get_metrics(engine_metrics_t *out, uint32_t *age_ms) {
    portENTER_CRITICAL(&s_lock);
    bool valid = (s_last_rx_us != 0);
    if (valid && out) {
        *out = s_latest;
    }
    int64_t rx_us = s_last_rx_us;
    portEXIT_CRITICAL(&s_lock);

    if (age_ms) {
        *age_ms = valid ? (uint32_t)((esp_timer_get_time() - rx_us) / 1000) : UINT32_MAX;
    }
    return valid;
}

static int cccd_write_cb(uint16_t conn_handle, const struct ble_gatt_error *error,
                         struct ble_gatt_attr *attr, void *arg) {
    if (error->status == 0) {
        ESP_LOGI(TAG, "Subscribed to metrics notifications (handle %u)", conn_handle);
    } else {
        ESP_LOGW(TAG, "CCCD write failed: status=%d", error->status);
    }
    return 0;
}

static int dsc_disc_cb(uint16_t conn_handle, const struct ble_gatt_error *error,
                       uint16_t chr_val_handle, const struct ble_gatt_dsc *dsc, void *arg) {
    if (error->status == 0 && dsc != NULL) {
        if (ble_uuid_u16(&dsc->uuid.u) == BLE_GATT_DSC_CLT_CFG_UUID16) {
            s_cccd_handle = dsc->handle;
        }
        return 0;
    }
    if (error->status == BLE_HS_EDONE && s_cccd_handle != 0) {
        uint8_t value[2] = { 0x01, 0x00 }; /* Enable Notify */
        int rc = ble_gattc_write_flat(conn_handle, s_cccd_handle, value, sizeof(value),
                                      cccd_write_cb, NULL);
        if (rc != 0) {
            ESP_LOGE(TAG, "ble_gattc_write_flat rc=%d", rc);
        }
    }
    return 0;
}

static int chr_disc_cb(uint16_t conn_handle, const struct ble_gatt_error *error,
                       const struct ble_gatt_chr *chr, void *arg) {
    if (error->status == 0 && chr != NULL) {
        if (ble_uuid_cmp(&chr->uuid.u, &METRICS_CHR_UUID.u) == 0) {
            s_metrics_val_handle = chr->val_handle;
        }
        return 0;
    }
    if (error->status == BLE_HS_EDONE && s_metrics_val_handle != 0) {
        s_cccd_handle = 0;
        ble_gattc_disc_all_dscs(conn_handle, s_metrics_val_handle, s_svc_end,
                                dsc_disc_cb, NULL);
    }
    return 0;
}

static int svc_disc_cb(uint16_t conn_handle, const struct ble_gatt_error *error,
                       const struct ble_gatt_svc *service, void *arg) {
    if (error->status == 0 && service != NULL) {
        s_svc_start = service->start_handle;
        s_svc_end   = service->end_handle;
        return 0;
    }
    if (error->status == BLE_HS_EDONE && s_svc_start != 0) {
        s_metrics_val_handle = 0;
        ble_gattc_disc_all_chrs(conn_handle, s_svc_start, s_svc_end,
                                chr_disc_cb, NULL);
    }
    return 0;
}

static bool adv_matches_target(const struct ble_gap_disc_desc *disc) {
    struct ble_hs_adv_fields fields;
    if (ble_hs_adv_parse_fields(&fields, disc->data, disc->length_data) != 0) {
        return false;
    }
    if (fields.name == NULL || fields.name_len != strlen(TARGET_NAME)) {
        return false;
    }
    return memcmp(fields.name, TARGET_NAME, fields.name_len) == 0;
}

static int gap_event_cb(struct ble_gap_event *event, void *arg) {
    switch (event->type) {
    case BLE_GAP_EVENT_DISC:
        if (!adv_matches_target(&event->disc)) {
            return 0;
        }
        ESP_LOGI(TAG, "Found %s, connecting...", TARGET_NAME);
        ble_gap_disc_cancel();
        int rc = ble_gap_connect(s_own_addr_type, &event->disc.addr,
                                 30000, NULL, gap_event_cb, NULL);
        if (rc != 0) {
            ESP_LOGW(TAG, "ble_gap_connect rc=%d, rescanning", rc);
            start_scan();
        }
        return 0;

    case BLE_GAP_EVENT_CONNECT:
        if (event->connect.status == 0) {
            s_conn_handle = event->connect.conn_handle;
            ESP_LOGI(TAG, "Connected (handle %u), discovering service...", s_conn_handle);
            s_svc_start = s_svc_end = 0;
            ble_gattc_disc_svc_by_uuid(s_conn_handle, &SVC_UUID.u, svc_disc_cb, NULL);
        } else {
            ESP_LOGW(TAG, "Connect failed (status %d), rescanning", event->connect.status);
            start_scan();
        }
        return 0;

    case BLE_GAP_EVENT_DISCONNECT:
        ESP_LOGI(TAG, "Disconnected (reason %d), rescanning", event->disconnect.reason);
        s_conn_handle = BLE_HS_CONN_HANDLE_NONE;
        start_scan();
        return 0;

    case BLE_GAP_EVENT_NOTIFY_RX:
        if (event->notify_rx.attr_handle == s_metrics_val_handle) {
            uint8_t buf[sizeof(engine_metrics_t)];
            uint16_t out_len = 0;
            if (ble_hs_mbuf_to_flat(event->notify_rx.om, buf, sizeof(buf), &out_len) == 0
                && out_len == sizeof(engine_metrics_t)) {
                portENTER_CRITICAL(&s_lock);
                memcpy(&s_latest, buf, sizeof(buf));
                s_last_rx_us = esp_timer_get_time();
                portEXIT_CRITICAL(&s_lock);
            }
        }
        return 0;

    default:
        return 0;
    }
}

static void start_scan(void) {
    struct ble_gap_disc_params params = {
        .passive = 0,          /* active scan to get scan-response name */
        .itvl = 0,
        .window = 0,
        .filter_duplicates = 1,
    };
    int rc = ble_gap_disc(s_own_addr_type, BLE_HS_FOREVER, &params, gap_event_cb, NULL);
    if (rc != 0) {
        ESP_LOGW(TAG, "ble_gap_disc rc=%d", rc);
    }
}

static void on_sync(void) {
    ble_hs_util_ensure_addr(0);
    ble_hs_id_infer_auto(0, &s_own_addr_type);
    start_scan();
}

static void host_task(void *param) {
    nimble_port_run();
    nimble_port_freertos_deinit();
}

esp_err_t ble_client_init(void) {
    esp_err_t err = nimble_port_init();
    if (err != ESP_OK) return err;

    ble_hs_cfg.sync_cb = on_sync;
    nimble_port_freertos_init(host_task);
    return ESP_OK;
}