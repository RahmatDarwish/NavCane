#include "ble_navcane.h"

#include "esp_log.h"
#include "nvs_flash.h"

#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "host/ble_hs.h"
#include "services/gap/ble_svc_gap.h"
#include "services/gatt/ble_svc_gatt.h"

#include <string.h>

static const char *TAG = "ble_navcane";

static uint16_t g_distance_mm = 0;
static uint8_t  g_obstacle    = 0;

static uint16_t g_conn_handle = BLE_HS_CONN_HANDLE_NONE;
static uint16_t g_distance_val_handle;
static uint16_t g_obstacle_val_handle;

// UUIDs
static const ble_uuid128_t UUID_SVC = BLE_UUID128_INIT(
    0xb9, 0x4c, 0xb0, 0x6d, 0x54, 0xef, 0x5b, 0xb1,
    0x51, 0x4f, 0x1d, 0x79, 0xb7, 0x42, 0x27, 0xc9);

static const ble_uuid128_t UUID_DISTANCE = BLE_UUID128_INIT(
    0xc4, 0x58, 0x14, 0x64, 0xd9, 0x92, 0x26, 0x88,
    0x5d, 0x4c, 0xab, 0x7f, 0x5c, 0x07, 0x0f, 0x56);

static const ble_uuid128_t UUID_OBSTACLE = BLE_UUID128_INIT(
    0xdc, 0xd2, 0x5d, 0x81, 0x55, 0xd0, 0x43, 0xa7,
    0xd4, 0x44, 0x63, 0xf9, 0x01, 0xe8, 0x3c, 0x57);

static int gap_event_cb(struct ble_gap_event *event, void *arg);

static int gatt_read_cb(uint16_t conn_handle, uint16_t attr_handle,
                        struct ble_gatt_access_ctxt *ctxt, void *arg)
{
    const ble_uuid_t *uuid = ctxt->chr->uuid;

    if (ble_uuid_cmp(uuid, &UUID_DISTANCE.u) == 0) {
        return os_mbuf_append(ctxt->om, &g_distance_mm, sizeof(g_distance_mm)) == 0
                   ? 0
                   : BLE_ATT_ERR_INSUFFICIENT_RES;
    }
    if (ble_uuid_cmp(uuid, &UUID_OBSTACLE.u) == 0) {
        return os_mbuf_append(ctxt->om, &g_obstacle, sizeof(g_obstacle)) == 0
                   ? 0
                   : BLE_ATT_ERR_INSUFFICIENT_RES;
    }
    return BLE_ATT_ERR_UNLIKELY;
}

static const struct ble_gatt_svc_def gatt_svcs[] = {
    {
        .type = BLE_GATT_SVC_TYPE_PRIMARY,
        .uuid = &UUID_SVC.u,
        .characteristics = (struct ble_gatt_chr_def[]) {
            {
                .uuid = &UUID_DISTANCE.u,
                .access_cb = gatt_read_cb,
                .flags = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_NOTIFY,
                .val_handle = &g_distance_val_handle,
            },
            {
                .uuid = &UUID_OBSTACLE.u,
                .access_cb = gatt_read_cb,
                .flags = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_NOTIFY,
                .val_handle = &g_obstacle_val_handle,
            },
            {0}
        }
    },
    {0}
};

static void advertise(void)
{
    struct ble_gap_adv_params adv_params = {0};
    adv_params.conn_mode = BLE_GAP_CONN_MODE_UND;
    adv_params.disc_mode = BLE_GAP_DISC_MODE_GEN;

    struct ble_hs_adv_fields fields = {0};
    const char *name = "NavCane";
    fields.name = (uint8_t*)name;
    fields.name_len = strlen(name);
    fields.name_is_complete = 1;

    ble_gap_adv_set_fields(&fields);

    int rc = ble_gap_adv_start(BLE_OWN_ADDR_PUBLIC, NULL, BLE_HS_FOREVER,
                               &adv_params, gap_event_cb, NULL);
    ESP_LOGI(TAG, "Advertising as %s (rc=%d)", name, rc);
}

static int gap_event_cb(struct ble_gap_event *event, void *arg)
{
    switch (event->type) {
    case BLE_GAP_EVENT_CONNECT:
        if (event->connect.status == 0) {
            g_conn_handle = event->connect.conn_handle;
            ESP_LOGI(TAG, "Connected");
        } else {
            ESP_LOGI(TAG, "Connect failed; restarting adv");
            advertise();
        }
        break;

    case BLE_GAP_EVENT_DISCONNECT:
        ESP_LOGI(TAG, "Disconnected; restarting adv");
        g_conn_handle = BLE_HS_CONN_HANDLE_NONE;
        advertise();
        break;

    default:
        break;
    }
    return 0;
}

static void on_sync(void)
{
    advertise();
}

static void host_task(void *param)
{
    nimble_port_run();
    nimble_port_freertos_deinit();
}

esp_err_t ble_navcane_init(void)
{
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ESP_ERROR_CHECK(nvs_flash_init());
    }

    nimble_port_init();

    ble_svc_gap_init();
    ble_svc_gatt_init();

    ble_hs_cfg.sync_cb = on_sync;

    int rc = ble_gatts_count_cfg(gatt_svcs);
    if (rc != 0) return ESP_FAIL;
    rc = ble_gatts_add_svcs(gatt_svcs);
    if (rc != 0) return ESP_FAIL;

    nimble_port_freertos_init(host_task);

    ESP_LOGI(TAG, "BLE initialized");
    return ESP_OK;
}

void ble_navcane_update(uint16_t distance_cm, uint8_t obstacle)
{
    g_distance_mm = distance_cm;
    g_obstacle = obstacle;

    if (g_conn_handle == BLE_HS_CONN_HANDLE_NONE) return;

    // distance as text
    char buf[16];
    int len = snprintf(buf, sizeof(buf), "%u cm", (unsigned)distance_cm);
    struct os_mbuf *om1 = ble_hs_mbuf_from_flat(buf, len);
    if (om1) ble_gatts_notify_custom(g_conn_handle, g_distance_val_handle, om1);

    // obstacle as 0/1 byte
    struct os_mbuf *om2 = ble_hs_mbuf_from_flat(&g_obstacle, sizeof(g_obstacle));
    if (om2) ble_gatts_notify_custom(g_conn_handle, g_obstacle_val_handle, om2);
}

