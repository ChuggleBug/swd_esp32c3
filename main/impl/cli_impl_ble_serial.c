
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <ctype.h>

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

#include "esp_err.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "sdkconfig.h"

#include "console/console.h"
#include "driver/uart.h"
#include "host/ble_hs.h"
#include "host/util/util.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "services/gap/ble_svc_gap.h"
#include "services/gatt/ble_svc_gatt.h"

#include "cli_config.h"
#include "cli_io.h"
#include "main.h"

static const char *TAG   = "cli-impl";
const char *SHELL_PROMPT = "swd ble $ ";

/* NimBLE Defines */
#define BLE_DEVICE_NAME "swd-cli"
#define IO_BUFSZ_MAX 512
#define IO_MTU_DEFAULT 128
#define USE_RANDOM_ADDRESSS 1

/*
 * BLE GATT UUID Defines
 * Serial Service UUID: 12345678-1234-5678-1234-56789abcdef0
 * RX Characteristic:  12345678-1234-5678-1234-56789abcdef1
 * TX Characteristic:  12345678-1234-5678-1234-56789abcdef2
 */

static const ble_uuid128_t BLE_SVC_SERIAL_UUID128 = BLE_UUID128_INIT(
    0xf0, 0xde, 0xbc, 0x9a, 0x78, 0x56, 0x34, 0x12, 0x78, 0x56, 0x34, 0x12, 0x78, 0x56, 0x34, 0x12);

static const ble_uuid128_t BLE_SVC_SERIAL_RX_UUID128 = BLE_UUID128_INIT(
    0xf1, 0xde, 0xbc, 0x9a, 0x78, 0x56, 0x34, 0x12, 0x78, 0x56, 0x34, 0x12, 0x78, 0x56, 0x34, 0x12);

static const ble_uuid128_t BLE_SVC_SERIAL_TX_UUID128 = BLE_UUID128_INIT(
    0xf2, 0xde, 0xbc, 0x9a, 0x78, 0x56, 0x34, 0x12, 0x78, 0x56, 0x34, 0x12, 0x78, 0x56, 0x34, 0x12);

/* NimBLE Setup Prototypes */
void cli_impl_init_task(void *arg);
static void app_nimble_host_task(void *arg);
static void app_on_reset(int reason);
static void app_on_sync(void);
static void app_gatt_svr_register_cb(struct ble_gatt_register_ctxt *ctxt, void *arg);
static int app_ble_gatt_rx_access_cb(uint16_t conn_handle, uint16_t attr_handle,
                                     struct ble_gatt_access_ctxt *ctxt, void *arg);
static int app_ble_gatt_tx_access_cb(uint16_t conn_handle, uint16_t attr_handle,
                                     struct ble_gatt_access_ctxt *ctxt, void *arg);
static int app_gap_event(struct ble_gap_event *event, void *arg);
static void app_advertise(void);

// extern void ble_store_config_init(void);
/* NimBLE Private Variables */
static uint8_t own_addr_type;
static bool first_client_notif_set = false;
static uint16_t client_mtu         = IO_MTU_DEFAULT;
static char rx_buf[IO_BUFSZ_MAX];
static char tx_buf[IO_BUFSZ_MAX];

/* BLE GATT Service Definitions */
static uint16_t app_ble_conn_handle;
static uint16_t app_ble_rx_chr_handle;
static uint16_t app_ble_tx_chr_handle;
static const struct ble_gatt_svc_def app_ble_svc_gatt_defs[] = {
    {
        /*** Service: Serial over BLE */
        .type            = BLE_GATT_SVC_TYPE_PRIMARY,
        .uuid            = &BLE_SVC_SERIAL_UUID128.u,
        .characteristics = (struct ble_gatt_chr_def[]){{
                                                           /* RX Characteristic */
                                                           .uuid = &BLE_SVC_SERIAL_RX_UUID128.u,
                                                           .access_cb  = app_ble_gatt_rx_access_cb,
                                                           .val_handle = &app_ble_rx_chr_handle,
                                                           .flags      = BLE_GATT_CHR_F_WRITE |
                                                                    BLE_GATT_CHR_F_WRITE_NO_RSP,
                                                       },
                                                       {
                                                           /* TX Characteristic */
                                                           .uuid = &BLE_SVC_SERIAL_TX_UUID128.u,
                                                           .access_cb  = app_ble_gatt_tx_access_cb,
                                                           .val_handle = &app_ble_tx_chr_handle,
                                                           .flags      = BLE_GATT_CHR_F_NOTIFY,
                                                       },
                                                       {
                                                           0, /* No more characteristics */
                                                       }},
    },
    {
        0, /* No more services. */
    },
};

/*
 * CLI IO Implementations
 * Relies on a *PACKET* based communication
 */
#ifdef CLI_TEXT_INPUT_STREAM
#error "This tcp socket cli io implementation relies on the packet input config to to be set"
#endif // CLI_TEXT_INPUT_STREAM
void cli_printf(const char *fmt, ...);
const char *cli_read_str(void);
bool cli_read_ready(void);

/* LED utilities */
extern void app_led_init();
extern void app_led_set();
extern void app_led_reset();

/* String utilities */
char *str_prettify(const char* str);

void cli_printf(const char *fmt, ...) {
    char *pretty_buf;
    uint32_t len;
    va_list arg;
    struct os_mbuf *om;

    va_start(arg, fmt);
    // Cant rely on vsnprintf's return value
    vsnprintf(tx_buf, IO_BUFSZ_MAX, fmt, arg);
    len = strlen(tx_buf);
    pretty_buf = str_prettify(tx_buf);

    // Send data over buffer
    om = ble_hs_mbuf_from_flat(tx_buf, len);
    ESP_LOGI(TAG, "Sending |%s| (%d bytes)", pretty_buf, len);
    ble_gatts_notify_custom(app_ble_conn_handle, app_ble_tx_chr_handle, om);
    va_end(arg);

    free(pretty_buf);
}

#ifdef CLI_TEXT_INPUT_PACKET
const char *cli_read_str(void) {
    return rx_buf;
}
#endif // CLI_TEXT_INPUT_PACKET

bool cli_read_ready(void) {
    char *pretty_buf;
    uint32_t len;
    // Block until a notified that a read occurred
    ulTaskNotifyTake(pdPASS, portMAX_DELAY);
    
    len = strlen(rx_buf);
    pretty_buf = str_prettify(rx_buf);
    ESP_LOGI(TAG, "Data Arrived: |%s| (%d bytes)", pretty_buf, len);
    free(pretty_buf);
    return true;
}

char *str_prettify(const char* str) {
    uint32_t bufsz = 0;
    uint32_t len = strlen(str);
    for (size_t i = 0; i < len; i++) {
        bufsz += (isspace((int)str[i]) && str[i] != ' ') ? 2 : 1;
    }

    char *pretty_buf = (char *)malloc((bufsz + 1) * sizeof(char));
    pretty_buf[0]    = '\0';
    char esc_buf[3]; // Escape characters
    esc_buf[0] = '\\';
    esc_buf[2] = '\0';
    char cpy_buf[2]; // Regular characters
    cpy_buf[1] = '\0';
    for (size_t i = 0; i < len; i++) {
        switch (str[i]) {
        case '\n':
            esc_buf[1] = 'n';
            strncat(pretty_buf, esc_buf, bufsz + 1);
            break;
        case '\r':
            esc_buf[1] = 'r';
            strncat(pretty_buf, esc_buf, bufsz + 1);
            break;
        case '\t':
            esc_buf[1] = 't';
            strncat(pretty_buf, esc_buf, bufsz + 1);
            break;
        case '\v':
            esc_buf[1] = 'v';
            strncat(pretty_buf, esc_buf, bufsz + 1);
            break;
        case '\f':
            esc_buf[1] = 'f';
            strncat(pretty_buf, esc_buf, bufsz + 1);
            break;
        default:
            cpy_buf[0] = str[i];
            strncat(pretty_buf, cpy_buf, bufsz + 1);
            break;
        }
    }

    return pretty_buf;
}

void cli_impl_init_task(void *arg) {
    int rc;
    esp_err_t ret;

    app_led_init();
    app_led_set();

    ret = nvs_flash_init();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to init nvs flash (%s)", esp_err_to_name(ret));
        vTaskDelete(NULL);
    }

    ret = nimble_port_init();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to init nimble port (%s)", esp_err_to_name(ret));
        vTaskDelete(NULL);
    }

    // Set connection handlers
    ble_hs_cfg.reset_cb          = app_on_reset;
    ble_hs_cfg.sync_cb           = app_on_sync;
    ble_hs_cfg.gatts_register_cb = app_gatt_svr_register_cb;

    /* Register custom service */
    ble_svc_gap_init();
    ble_svc_gatt_init();

    rc = ble_gatts_count_cfg(app_ble_svc_gatt_defs);
    if (rc != 0) {
        ESP_LOGE(TAG, "Failed to count configurations");
        vTaskDelete(NULL);
    }

    rc = ble_gatts_add_svcs(app_ble_svc_gatt_defs);
    if (rc != 0) {
        ESP_LOGE(TAG, "Failed to add gatt services");
        vTaskDelete(NULL);
    }

    /* Set the default device name. */
    rc = ble_svc_gap_device_name_set(BLE_DEVICE_NAME);
    if (rc != 0) {
        ESP_LOGE(TAG, "Failed to set device name");
        vTaskDelete(NULL);
    }

    nimble_port_freertos_init(app_nimble_host_task);

    vTaskDelete(NULL);
}

static void app_nimble_host_task(void *param) {
    ESP_LOGI(TAG, "BLE Host Task Started");

    /* This function will return only when nimble_port_stop() is executed */
    nimble_port_run();

    nimble_port_freertos_deinit();
}

static void app_on_reset(int reason) {
    ESP_LOGW(TAG, "Resetting state; reason=%d\n", reason);
}

static void app_on_sync(void) {
    int rc;

#if USE_RANDOM_ADDRESSS
    rc = ble_hs_util_ensure_addr(1);
#else
    rc = ble_hs_util_ensure_addr(0);
#endif
    assert(rc == 0);

    /* Figure out address to use while advertising (no privacy for now) */
    rc = ble_hs_id_infer_auto(0, &own_addr_type);
    if (rc != 0) {
        ESP_LOGE(TAG, "error determining address type; rc=%d\n", rc);
        return;
    }

    /* Printing ADDR */
    uint8_t addr_val[6] = {0};
    rc                  = ble_hs_id_copy_addr(own_addr_type, addr_val, NULL);

    ESP_LOGI(TAG, "Device Address: ");
    ESP_LOGI(TAG, "%02x:%02x:%02x:%02x:%02x:%02x", addr_val[5], addr_val[4], addr_val[3],
             addr_val[2], addr_val[1], addr_val[0]);

    /* Begin advertising. */
    app_advertise();
}

static void app_advertise(void) {
    struct ble_gap_adv_params adv_params;
    struct ble_hs_adv_fields fields;
    const char *name;
    int rc;

    memset(&fields, 0, sizeof fields);

    fields.flags = BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP;

    name                    = ble_svc_gap_device_name();
    fields.name             = (uint8_t *)name;
    fields.name_len         = strlen(name);
    fields.name_is_complete = 1;

    fields.uuids128             = (ble_uuid128_t[]){BLE_SVC_SERIAL_UUID128};
    fields.num_uuids128         = 1;
    fields.uuids128_is_complete = 1;

    rc = ble_gap_adv_set_fields(&fields);
    if (rc != 0) {
        ESP_LOGE(TAG, "error setting advertisement data; rc=%d\n", rc);
        return;
    }

    /* Begin advertising. */
    memset(&adv_params, 0, sizeof adv_params);
    adv_params.conn_mode = BLE_GAP_CONN_MODE_UND;
    adv_params.disc_mode = BLE_GAP_DISC_MODE_GEN;
    rc = ble_gap_adv_start(own_addr_type, NULL, BLE_HS_FOREVER, &adv_params, app_gap_event, NULL);
    if (rc != 0) {
        ESP_LOGE(TAG, "error enabling advertisement; rc=%d\n", rc);
        return;
    }

    ESP_LOGI(TAG, "Device name: %s", name);
}

static int app_gap_event(struct ble_gap_event *event, void *arg) {
    struct ble_gap_conn_desc desc;
    int rc;

    switch (event->type) {
    case BLE_GAP_EVENT_CONNECT:
        /* A new connection was established or a connection attempt failed. */
        ESP_LOGI(TAG, "connection %s; status=%d ",
                 event->connect.status == 0 ? "established" : "failed", event->connect.status);
        app_ble_conn_handle = event->connect.conn_handle;
        if (event->connect.status == 0) {
            rc = ble_gap_conn_find(event->connect.conn_handle, &desc);
            assert(rc == 0);
        }
        ESP_LOGI(TAG, "\n");

        if (event->connect.status != 0) {
            /* Connection failed; resume advertising. */
            app_advertise();
        }

        return 0;

    case BLE_GAP_EVENT_DISCONNECT:
        app_ble_conn_handle = 0;
        ESP_LOGI(TAG, "disconnect; reason=%d ", event->disconnect.reason);
        ESP_LOGI(TAG, "\n");

        client_mtu = IO_MTU_DEFAULT;
        app_led_set();

        /* Connection terminated; resume advertising. */
        app_advertise();
        return 0;

    case BLE_GAP_EVENT_CONN_UPDATE:
        /* The central has updated the connection parameters. */
        ESP_LOGI(TAG, "connection updated; status=%d ", event->conn_update.status);
        rc = ble_gap_conn_find(event->conn_update.conn_handle, &desc);
        assert(rc == 0);
        ESP_LOGI(TAG, "\n");
        return 0;

    case BLE_GAP_EVENT_ADV_COMPLETE:
        ESP_LOGI(TAG, "advertise complete; reason=%d", event->adv_complete.reason);
        app_advertise();
        return 0;

    case BLE_GAP_EVENT_ENC_CHANGE:
        /* Encryption has been enabled or disabled for this connection. */
        ESP_LOGI(TAG, "encryption change event; status=%d ", event->enc_change.status);
        rc = ble_gap_conn_find(event->enc_change.conn_handle, &desc);
        assert(rc == 0);
        ESP_LOGI(TAG, "\n");
        return 0;

    case BLE_GAP_EVENT_NOTIFY_TX:
        ESP_LOGI(TAG,
                 "notify_tx event; conn_handle=%d attr_handle=%d "
                 "status=%d is_indication=%d",
                 event->notify_tx.conn_handle, event->notify_tx.attr_handle,
                 event->notify_tx.status, event->notify_tx.indication);
        return 0;

    case BLE_GAP_EVENT_SUBSCRIBE:
        ESP_LOGI(TAG,
                 "subscribe event; conn_handle=%d attr_handle=%d "
                 "reason=%d prevn=%d curn=%d previ=%d curi=%d\n",
                 event->subscribe.conn_handle, event->subscribe.attr_handle,
                 event->subscribe.reason, event->subscribe.prev_notify, event->subscribe.cur_notify,
                 event->subscribe.prev_indicate, event->subscribe.cur_indicate);
        // Only start the connection when the client is listening to TX
        if (event->subscribe.attr_handle == app_ble_tx_chr_handle &&
            event->subscribe.cur_notify == 1) {
            app_led_reset();
            if (first_client_notif_set == false) {
                first_client_notif_set = true;
                ESP_LOGI(TAG, "Client subscribed to TX characterisitic for the first time");
                xTaskNotifyGive(cli_main_task);
            }
        }
        return 0;

    case BLE_GAP_EVENT_MTU:
        ESP_LOGI(TAG, "mtu update event; conn_handle=%d cid=%d mtu=%d\n", event->mtu.conn_handle,
                 event->mtu.channel_id, event->mtu.value);
        client_mtu = event->mtu.value;
        if (client_mtu > IO_BUFSZ_MAX) {
            client_mtu = IO_BUFSZ_MAX;
        }
        return 0;
    default:
        ESP_LOGI(TAG, "GAP Unhandled Event %d", event->type);
    }
    return 0;
}

void app_gatt_svr_register_cb(struct ble_gatt_register_ctxt *ctxt, void *arg) {
    char buf[BLE_UUID_STR_LEN];

    switch (ctxt->op) {
    case BLE_GATT_REGISTER_OP_SVC:
        ESP_LOGD(TAG, "registered service %s with handle=%d\n",
                 ble_uuid_to_str(ctxt->svc.svc_def->uuid, buf), ctxt->svc.handle);
        break;

    case BLE_GATT_REGISTER_OP_CHR:
        ESP_LOGD(TAG,
                 "registering characteristic %s with "
                 "def_handle=%d val_handle=%d\n",
                 ble_uuid_to_str(ctxt->chr.chr_def->uuid, buf), ctxt->chr.def_handle,
                 ctxt->chr.val_handle);
        break;

    case BLE_GATT_REGISTER_OP_DSC:
        ESP_LOGD(TAG, "registering descriptor %s with handle=%d\n",
                 ble_uuid_to_str(ctxt->dsc.dsc_def->uuid, buf), ctxt->dsc.handle);
        break;

    default:
        assert(0);
        break;
    }
}

// RX Characteristic (Central → Peripheral)
static int app_ble_gatt_rx_access_cb(uint16_t conn_handle, uint16_t attr_handle,
                                     struct ble_gatt_access_ctxt *ctxt, void *arg) {
    // const ble_uuid_t *uuid;
    // int rc;
    uint16_t len;

    switch (ctxt->op) {
    case BLE_GATT_ACCESS_OP_WRITE_CHR: {
        ESP_LOGI(TAG, "RX Write length: %d", ctxt->om->om_len);
        memset(rx_buf, 0, IO_BUFSZ_MAX);
        len = OS_MBUF_PKTLEN(ctxt->om);
        if (len > IO_BUFSZ_MAX - 1) {
            ESP_LOGW(TAG, "Buffer overflow detected. Packet length %d, Buffer length %d", len,
                     IO_BUFSZ_MAX);
            len = IO_BUFSZ_MAX - 1;
        }
        ble_hs_mbuf_to_flat(ctxt->om, rx_buf, len, NULL);
        xTaskNotifyGive(cli_main_task);
        break;
    }
    default:
        ESP_LOGW(TAG, "Not handled rx operation");
        break;
    }

    return 0;
}

// TX Characteristic (Peripheral → Central)
static int app_ble_gatt_tx_access_cb(uint16_t conn_handle, uint16_t attr_handle,
                                     struct ble_gatt_access_ctxt *ctxt, void *arg) {
    switch (ctxt->op) {
    default:
        ESP_LOGW(TAG, "Not handled tx operation");
    }

    return 0;
}