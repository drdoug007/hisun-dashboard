#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_heap_caps.h"

/* NimBLE host */
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "host/ble_hs.h"
#include "host/ble_gap.h"
#include "host/ble_att.h"
#include "host/ble_gatt.h"
#include "host/ble_uuid.h"
#include "services/gap/ble_svc_gap.h"
#include "services/gatt/ble_svc_gatt.h"

#include "ble_server.h"
#include "obdii_bridge.h"

static const char *TAG = "BLE_SERVER";

/*
 * Custom 128-bit UUIDs from docs/hisun-dashboard-ble-plan.md.
 * BLE_UUID128_INIT takes the UUID bytes in little-endian order, i.e.
 * the reverse of the textual UUID:
 *   service : 4fafc201-1fb5-459e-8fcc-c5c9c331914b
 *   metrics : 4fafc202-1fb5-459e-8fcc-c5c9c331914b
 *   dtc     : 4fafc203-1fb5-459e-8fcc-c5c9c331914b
 */
static const ble_uuid128_t uuid_svc =
    BLE_UUID128_INIT(0x4b, 0x91, 0x31, 0xc3, 0xc9, 0xc5, 0xcc, 0x8f,
                     0x9e, 0x45, 0xb5, 0x1f, 0x01, 0xc2, 0xaf, 0x4f);
static const ble_uuid128_t uuid_chr_metrics =
    BLE_UUID128_INIT(0x4b, 0x91, 0x31, 0xc3, 0xc9, 0xc5, 0xcc, 0x8f,
                     0x9e, 0x45, 0xb5, 0x1f, 0x02, 0xc2, 0xaf, 0x4f);
static const ble_uuid128_t uuid_chr_dtc =
    BLE_UUID128_INIT(0x4b, 0x91, 0x31, 0xc3, 0xc9, 0xc5, 0xcc, 0x8f,
                     0x9e, 0x45, 0xb5, 0x1f, 0x03, 0xc2, 0xaf, 0x4f);

/* Latest metrics snapshot, shared with the GATT access callback
 * (single-core targets, but keep the lock: the access callback runs
 * in the NimBLE host task, producers run elsewhere). */
static uint8_t  metrics_latest[BLE_SERVER_MAX_PAYLOAD];
static size_t   metrics_latest_len;
static portMUX_TYPE metrics_lock = portMUX_INITIALIZER_UNLOCKED;

/*
 * Connection / subscription state — one slot per permitted central.
 *
 * The phone/iPad app and the Waveshare AMOLED display are expected to
 * be connected at the same time. NimBLE stops advertising the moment a
 * central connects, so we restart it after every connect/disconnect
 * that leaves room for another. Table size is
 * CONFIG_BT_NIMBLE_MAX_CONNECTIONS — the host connection pool is sized
 * from the same Kconfig value, so the host will never accept a
 * connection we cannot track.
 *
 * GAP events (and thus slot writes) run in the NimBLE host task; the
 * producer task reads the table in ble_server_notify_metrics(). These
 * are single-core targets and a 16-bit handle + flag cannot tear, so
 * the table is read without a lock — the same policy this file already
 * applied to the single global conn_handle. A read that races a
 * disconnect can only yield a just-closed handle, in which case the
 * notify fails harmlessly in the host.
 */
#ifndef CONFIG_BT_NIMBLE_MAX_CONNECTIONS
#define CONFIG_BT_NIMBLE_MAX_CONNECTIONS 1
#endif
#define BLE_SERVER_MAX_CLIENTS CONFIG_BT_NIMBLE_MAX_CONNECTIONS

typedef struct {
    uint16_t conn_handle;        /* BLE_HS_CONN_HANDLE_NONE when free */
    bool     metrics_subscribed;
} ble_client_t;

static ble_client_t clients[BLE_SERVER_MAX_CLIENTS];
static bool         host_ready;

/* Characteristic value handles, filled in by the stack at registration. */
static uint16_t metrics_val_handle;
static uint16_t dtc_val_handle;

/* Forward declarations */
static int  ble_server_gap_event(struct ble_gap_event *event, void *arg);
static void ble_server_advertise(void);

/* Connection-table helpers (NimBLE host task context). */
static int
client_slot(uint16_t conn_handle)
{
    for (size_t i = 0; i < BLE_SERVER_MAX_CLIENTS; i++) {
        if (clients[i].conn_handle == conn_handle) {
            return (int)i;
        }
    }
    return -1;
}

/* Take a slot for a new connection; -1 if the table is full. */
static int
client_take(uint16_t conn_handle)
{
    int idx = client_slot(conn_handle);
    if (idx < 0) {
        for (size_t i = 0; i < BLE_SERVER_MAX_CLIENTS; i++) {
            if (clients[i].conn_handle == BLE_HS_CONN_HANDLE_NONE) {
                idx = (int)i;
                break;
            }
        }
    }
    if (idx >= 0) {
        clients[idx].conn_handle = conn_handle;
        clients[idx].metrics_subscribed = false;
    }
    return idx;
}

static int
client_count(void)
{
    int n = 0;
    for (size_t i = 0; i < BLE_SERVER_MAX_CLIENTS; i++) {
        if (clients[i].conn_handle != BLE_HS_CONN_HANDLE_NONE) {
            n++;
        }
    }
    return n;
}

/* GATT service: Engine Metrics (Read|Notify) + Fault Codes (Read).
 * DTC notify (plan section 1) arrives with the real DTC readout. */
static int
gatts_access_cb(uint16_t conn_handle, uint16_t attr_handle,
                struct ble_gatt_access_ctxt *ctxt, void *arg)
{
    if (ctxt->op != BLE_GATT_ACCESS_OP_READ_CHR) {
        return BLE_ATT_ERR_READ_NOT_PERMITTED;
    }

    if (attr_handle == metrics_val_handle) {
        uint8_t local[BLE_SERVER_MAX_PAYLOAD];
        portENTER_CRITICAL(&metrics_lock);
        size_t n = metrics_latest_len;
        if (n > sizeof(local)) {
            n = sizeof(local);
        }
        memcpy(local, metrics_latest, n);
        portEXIT_CRITICAL(&metrics_lock);

        if (os_mbuf_append(ctxt->om, local, n) != 0) {
            return BLE_ATT_ERR_UNLIKELY;
        }
        return 0;
    }

    if (attr_handle == dtc_val_handle) {
        uint8_t no_faults = 0;
        if (os_mbuf_append(ctxt->om, &no_faults, 1) != 0) {
            return BLE_ATT_ERR_UNLIKELY;
        }
        return 0;
    }

    return BLE_ATT_ERR_UNLIKELY;
}

static const struct ble_gatt_svc_def gatt_svcs[] = {
    {
        .type = BLE_GATT_SVC_TYPE_PRIMARY,
        .uuid = &uuid_svc.u,
        .characteristics = (struct ble_gatt_chr_def[]) {
            {
                .uuid = &uuid_chr_metrics.u,
                .access_cb = gatts_access_cb,
                .flags = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_NOTIFY,
                .val_handle = &metrics_val_handle,
            },
            {
                .uuid = &uuid_chr_dtc.u,
                .access_cb = gatts_access_cb,
                .flags = BLE_GATT_CHR_F_READ,
                .val_handle = &dtc_val_handle,
            },
            { 0 /* No more characteristics in this service */ },
        },
    },
    { 0 /* No more services */ },
};

static void
gatts_register_cb(struct ble_gatt_register_ctxt *ctxt, void *arg)
{
    /* Fired by the stack once per service/characteristic as it is
     * registered; the service itself is defined in ble_server_init(). */
    ESP_LOGD(TAG, "GATT registered op=%d", ctxt->op);
}

static void
ble_server_on_reset(int rc)
{
    /* The host task will restart us; log and move on. */
    ESP_LOGE(TAG, "NimBLE host reset, rc=%d", rc);
    host_ready = false;
    for (size_t i = 0; i < BLE_SERVER_MAX_CLIENTS; i++) {
        clients[i].conn_handle = BLE_HS_CONN_HANDLE_NONE;
        clients[i].metrics_subscribed = false;
    }
}

static void
ble_server_on_sync(void)
{
    host_ready = true;
    ESP_LOGI(TAG, "NimBLE host synced, free internal heap: %u bytes",
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
    /* Attribute handles are only assigned when the GATT server starts,
     * which happens inside ble_hs_start() just before this callback —
     * so log them here, not in ble_server_init(). */
    ESP_LOGI(TAG, "GATT handles: metrics val=%u, dtc val=%u",
             metrics_val_handle, dtc_val_handle);
    ble_server_advertise();
}

static void
ble_server_advertise(void)
{
    struct ble_hs_adv_fields fields;
    struct ble_hs_adv_fields rsp_fields;
    struct ble_gap_adv_params adv_params;
    int rc;

    /*
     * Advertising packet: flags + tx power + complete 128-bit service
     * UUID (3 + 2 + 17 = 22 bytes). The device name lives in the scan
     * response instead — stuffing it in here as well would push the
     * packet past the 31-byte legacy limit (BLE_HS_EMSGSIZE) and
     * advertising would never start.
     */
    memset(&fields, 0, sizeof(fields));
    fields.flags = BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP;
    fields.tx_pwr_lvl_is_present = 1;
    fields.tx_pwr_lvl = BLE_HS_ADV_TX_PWR_LVL_AUTO;
    fields.uuids128 = &uuid_svc;
    fields.num_uuids128 = 1;
    fields.uuids128_is_complete = 1;
    rc = ble_gap_adv_set_fields(&fields);
    if (rc != 0) {
        ESP_LOGE(TAG, "adv_set_fields rc=%d", rc);
        return;
    }

    /* Scan response: complete device name (12 bytes, well within its
     * own 31-byte limit). Clients see the name when they scan. */
    memset(&rsp_fields, 0, sizeof(rsp_fields));
    rsp_fields.name = (const uint8_t *)BLE_DEVICE_NAME;
    rsp_fields.name_len = strlen(BLE_DEVICE_NAME);
    rsp_fields.name_is_complete = 1;
    rc = ble_gap_adv_rsp_set_fields(&rsp_fields);
    if (rc != 0) {
        ESP_LOGE(TAG, "adv_rsp_set_fields rc=%d", rc);
        return;
    }

    memset(&adv_params, 0, sizeof(adv_params));
    adv_params.conn_mode = BLE_GAP_CONN_MODE_UND;
    adv_params.disc_mode = BLE_GAP_DISC_MODE_GEN;

    /* No data buffers: this ESP-IDF's ble_gap_adv_start() consumes the
     * fields set above. (Re-setting them on every call also covers host
     * resets, which wipe the gap state.) */
    rc = ble_gap_adv_start(BLE_OWN_ADDR_PUBLIC, NULL, BLE_HS_FOREVER,
                           &adv_params, ble_server_gap_event, NULL);
    if (rc != 0) {
        ESP_LOGE(TAG, "adv_start rc=%d", rc);
        return;
    }
    ESP_LOGI(TAG, "Advertising as \"%s\"", BLE_DEVICE_NAME);
}

static int
ble_server_gap_event(struct ble_gap_event *event, void *arg)
{
    switch (event->type) {
    case BLE_GAP_EVENT_CONNECT:
        if (event->connect.status == 0) {
            int idx = client_take(event->connect.conn_handle);
            if (idx < 0) {
                /* The host connection pool is sized from the same
                 * Kconfig value as the table, so this should be
                 * unreachable; drop the connection anyway rather than
                 * track it in a stale slot. */
                ESP_LOGW(TAG, "Client table full (%d), terminating "
                         "handle %u",
                         (int)BLE_SERVER_MAX_CLIENTS,
                         event->connect.conn_handle);
                (void)ble_gap_terminate(event->connect.conn_handle,
                                        0x13 /* remote user terminated */);
                break;
            }
            struct ble_gap_conn_desc desc;
            if (ble_gap_conn_find(event->connect.conn_handle, &desc) == 0) {
                const uint8_t *a = desc.peer_id_addr.val;
                ESP_LOGI(TAG, "Client connected (handle %u, addr %02X:%02X:%02X:%02X:%02X:%02X type %u, %d of %d)",
                         event->connect.conn_handle,
                         a[5], a[4], a[3], a[2], a[1], a[0],
                         desc.peer_id_addr.type,
                         client_count(),
                         (int)BLE_SERVER_MAX_CLIENTS);
            } else {
                ESP_LOGI(TAG, "Client connected (handle %u, %d of %d)",
                         event->connect.conn_handle, client_count(),
                         (int)BLE_SERVER_MAX_CLIENTS);
            }
            /* NimBLE stops advertising the moment a central connects;
             * restart it while there is room for another (phone +
             * AMOLED display, or a phone reconnect overlapping the old
             * handle). */
            if (client_count() < BLE_SERVER_MAX_CLIENTS
                && !ble_gap_adv_active()) {
                ble_server_advertise();
            }
        } else {
            ESP_LOGW(TAG, "Connect failed (status %d), re-advertising",
                     event->connect.status);
            if (!ble_gap_adv_active()) {
                ble_server_advertise();
            }
        }
        break;

    case BLE_GAP_EVENT_DISCONNECT: {
        /* This NimBLE carries the pre-termination connection descriptor,
         * not a bare handle. */
        uint16_t handle = event->disconnect.conn.conn_handle;
        int idx = client_slot(handle);
        if (idx >= 0) {
            clients[idx].conn_handle = BLE_HS_CONN_HANDLE_NONE;
            clients[idx].metrics_subscribed = false;
        }
        ESP_LOGI(TAG, "Client disconnected (handle %u, reason %d, %d left)",
                 handle, event->disconnect.reason, client_count());
        if (!ble_gap_adv_active()) {
            ble_server_advertise();
        }
        break;
    }

    case BLE_GAP_EVENT_SUBSCRIBE:
        if (event->subscribe.attr_handle == metrics_val_handle) {
            int idx = client_slot(event->subscribe.conn_handle);
            if (idx >= 0) {
                clients[idx].metrics_subscribed =
                    event->subscribe.cur_notify;
                ESP_LOGI(TAG, "Metrics %s (client %u)",
                         event->subscribe.cur_notify ? "subscribed"
                                                     : "unsubscribed",
                         event->subscribe.conn_handle);
            }
        }
        break;

    default:
        break;
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/* Mock telemetry (bench stand-in for the real K-Line poller)          */
/* ------------------------------------------------------------------ */

static void
ble_server_mock_task(void *arg)
{
    ESP_LOGI(TAG, "Mock engine telemetry started (10 Hz)");

    int cycle = 0;
    for (;;) {
        /* 8 s period: 800 -> 4000 -> 800 rpm triangle */
        int t = (cycle++) % 160;
        int phase = t < 80 ? t : 159 - t;        /* 0..80 */

        engine_metrics_t m;
        m.rpm = (uint16_t)(800 + 3200 * phase / 80);
        m.coolant_c = (int16_t)(82 + (t % 5));
        m.volt_x10 = 138;        /* 13.8 V: static until PID 0x42 is polled */
        m.tps = (uint8_t)(10 + 20 * (phase % 41) / 40);

        /* 6 bytes — fits the default 23-byte ATT MTU even for clients
         * that never exchange a larger one. Snapshot is stored
         * unconditionally; the notify itself is a no-op until a client
         * subscribes. */
        (void)ble_server_notify_metrics((const uint8_t *)&m, sizeof(m));

        vTaskDelay(pdMS_TO_TICKS(100));
    }
}

esp_err_t
ble_server_start_mock(void)
{
    BaseType_t ok = xTaskCreate(ble_server_mock_task, "ble_mock", 4096,
                                NULL, 5, NULL);
    if (ok != pdPASS) {
        ESP_LOGE(TAG, "Failed to create mock task");
        return ESP_FAIL;
    }
    return ESP_OK;
}

/* ------------------------------------------------------------------ */
/* Public API                                                          */
/* ------------------------------------------------------------------ */

esp_err_t
ble_server_notify_metrics(const uint8_t *data, size_t len)
{
    if (data == NULL || len > BLE_SERVER_MAX_PAYLOAD) {
        return ESP_ERR_INVALID_ARG;
    }

    portENTER_CRITICAL(&metrics_lock);
    memcpy(metrics_latest, data, len);
    metrics_latest_len = len;
    portEXIT_CRITICAL(&metrics_lock);

    if (!host_ready) {
        return ESP_OK;    /* Snapshot stored; stack is not up yet */
    }

    /*
     * Push to every subscribed client (phone + AMOLED display).
     * ble_gatts_notify() re-reads the characteristic through
     * gatts_access_cb() in the host task, so all clients receive the
     * same just-stored snapshot; each notify targets its own
     * conn_handle, never a single global one.
     */
    int attempted = 0;
    int delivered = 0;
    for (size_t i = 0; i < BLE_SERVER_MAX_CLIENTS; i++) {
        uint16_t handle = clients[i].conn_handle;
        if (handle == BLE_HS_CONN_HANDLE_NONE
            || !clients[i].metrics_subscribed) {
            continue;
        }
        attempted++;
        if (ble_gatts_notify(handle, metrics_val_handle) == 0) {
            delivered++;
        } else {
            ESP_LOGW(TAG, "Metrics notify failed (client %u)", handle);
        }
    }

    return (attempted && delivered == 0) ? ESP_FAIL : ESP_OK;
}

bool
ble_server_is_subscribed(void)
{
    for (size_t i = 0; i < BLE_SERVER_MAX_CLIENTS; i++) {
        if (clients[i].conn_handle != BLE_HS_CONN_HANDLE_NONE
            && clients[i].metrics_subscribed) {
            return true;
        }
    }
    return false;
}

static void
ble_server_host_task(void *param)
{
    ESP_LOGI(TAG, "NimBLE host task started");
    /* Returns only when nimble_port_stop() is executed. */
    nimble_port_run();
    nimble_port_freertos_deinit();
}

esp_err_t
ble_server_init(void)
{
    int rc = nimble_port_init();
    if (rc != ESP_OK && rc != ESP_ERR_INVALID_STATE) {
        ESP_LOGE(TAG, "nimble_port_init failed, rc=%d", rc);
        return ESP_FAIL;
    }

    ble_hs_cfg.reset_cb = ble_server_on_reset;
    ble_hs_cfg.sync_cb = ble_server_on_sync;
    ble_hs_cfg.gatts_register_cb = gatts_register_cb;

    /* No bonding / MITM for an open telemetry dashboard. */
    ble_hs_cfg.sm_io_cap = BLE_SM_IO_CAP_NO_IO;
    ble_hs_cfg.sm_bonding = 0;
    ble_hs_cfg.sm_mitm = 0;
    ble_hs_cfg.sm_sc = 0;

    rc = ble_svc_gap_device_name_set(BLE_DEVICE_NAME);
    if (rc != 0) {
        ESP_LOGE(TAG, "Setting device name failed, rc=%d", rc);
        return ESP_FAIL;
    }

    for (size_t i = 0; i < BLE_SERVER_MAX_CLIENTS; i++) {
        clients[i].conn_handle = BLE_HS_CONN_HANDLE_NONE;
        clients[i].metrics_subscribed = false;
    }

#if CONFIG_BT_NIMBLE_GAP_SERVICE
    ble_svc_gap_init();
#endif
    ble_svc_gatt_init();

    /* Register the custom service before the host task starts. */
    rc = ble_gatts_count_cfg(gatt_svcs);
    if (rc != 0) {
        ESP_LOGE(TAG, "ble_gatts_count_cfg rc=%d", rc);
        return ESP_FAIL;
    }
    rc = ble_gatts_add_svcs(gatt_svcs);
    if (rc != 0) {
        ESP_LOGE(TAG, "ble_gatts_add_svcs rc=%d", rc);
        return ESP_FAIL;
    }
    /* Attribute handles are not assigned until the stack registers the
     * service at host sync, so they are still 0 here — the real values
     * are logged in ble_server_on_sync(). */
    ESP_LOGI(TAG, "GATT service registered");

    /* No host store / NVS backend for this milestone: no bonding, no
     * MITM, fixed public address — the store would never get anything
     * worth persisting, and v6.1.1's NimBLE keeps its store tables in
     * RAM. (If bonding/privacy lands later, initialize the vendored
     * store from store/config/ble_store_config.h instead.) */

    nimble_port_freertos_init(ble_server_host_task);

    ESP_LOGI(TAG, "BLE server initialized, free internal heap: %u bytes",
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
    return ESP_OK;
}
