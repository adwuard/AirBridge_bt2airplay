// TuyaOpen-Core's FD50 peripheral on the same Bluedroid host as A2DP.
// The application owns BTDM and Bluedroid. This port owns only BLE GAP/GATTS.
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/semphr.h"
#include "esp_bt_device.h"
#include "esp_bt_main.h"
#include "esp_gap_ble_api.h"
#include "esp_gatt_common_api.h"
#include "esp_gatts_api.h"
#include "esp_log.h"
#include "core_bluetooth_ops.h"

#define TAG "ab_ble"
#define APP_ID 0x4152
#define VALUE_MAX 244
#define LOCAL_MTU (VALUE_MAX + 3)
#define NO_LINK CORE_BLE_GATT_INVALID_HANDLE
#define WAIT_TICKS pdMS_TO_TICKS(3000)

enum { SERVICE, WRITE_DECL, WRITE_VALUE, NOTIFY_DECL, NOTIFY_VALUE, CCCD,
       READ_DECL, READ_VALUE, ATTR_COUNT };

// IDF keeps pointers to the UUIDs and values until the table callback.
// Use the SDK's little-endian UUIDs directly, with static storage throughout.
static const uint16_t primary = ESP_GATT_UUID_PRI_SERVICE;
static const uint16_t declaration = ESP_GATT_UUID_CHAR_DECLARE;
static const uint16_t client_config = ESP_GATT_UUID_CHAR_CLIENT_CONFIG;
static const uint16_t service_uuid = CORE_BLE_CMD_SERVICE_UUID_V2;
static const uint8_t write_uuid[] = CORE_BLE_CMD_WRITE_CHAR_UUID128_V2;
static const uint8_t notify_uuid[] = CORE_BLE_CMD_NOTIFY_CHAR_UUID128_V2;
static const uint8_t read_uuid[] = CORE_BLE_CMD_READ_CHAR_UUID128_V2;
static const uint8_t write_prop = ESP_GATT_CHAR_PROP_BIT_WRITE | ESP_GATT_CHAR_PROP_BIT_WRITE_NR;
static const uint8_t notify_prop = ESP_GATT_CHAR_PROP_BIT_NOTIFY;
static const uint8_t read_prop = ESP_GATT_CHAR_PROP_BIT_READ;
static const uint16_t zero = 0;

#define DECL(uuid, value) {{ESP_GATT_AUTO_RSP}, {sizeof(uuid), (uint8_t *)&(uuid), \
    ESP_GATT_PERM_READ, sizeof(value), sizeof(value), (uint8_t *)&(value)}}
#define VALUE(uuid, perm) {{ESP_GATT_RSP_BY_APP}, {sizeof(uuid), (uint8_t *)(uuid), \
    (perm), VALUE_MAX, 0, (uint8_t *)&zero}}

static const esp_gatts_attr_db_t attributes[ATTR_COUNT] = {
    [SERVICE]      = DECL(primary, service_uuid),
    [WRITE_DECL]   = DECL(declaration, write_prop),
    [WRITE_VALUE]  = VALUE(write_uuid, ESP_GATT_PERM_WRITE),
    [NOTIFY_DECL]  = DECL(declaration, notify_prop),
    [NOTIFY_VALUE] = VALUE(notify_uuid, 0),
    [CCCD]         = {{ESP_GATT_RSP_BY_APP}, {sizeof(client_config), (uint8_t *)&client_config,
                      ESP_GATT_PERM_READ | ESP_GATT_PERM_WRITE, 2, 2, (uint8_t *)&zero}},
    [READ_DECL]    = DECL(declaration, read_prop),
    [READ_VALUE]   = VALUE(read_uuid, ESP_GATT_PERM_READ),
};
#undef DECL
#undef VALUE

// One control operation at a time. Only Tuya worker tasks take the mutex and
// wait for completions. BTC callbacks just publish results and forward events
// to Core, whose ble_mgr copies reports onto its work queue before returning.
enum {
    REGISTERED = 1 << 0, TABLE_CREATED = 1 << 1, STARTED = 1 << 2,
    ADV_SET = 1 << 3, RSP_SET = 1 << 4, ADV_STARTED = 1 << 5,
    ADV_STOPPED = 1 << 6, DISCONNECTED = 1 << 7, STOPPED = 1 << 8,
    DELETED = 1 << 9, UNREGISTERED = 1 << 10, ADDRESS_SET = 1 << 11,
};
#define FAILED(bit) ((bit) << 12)
static StaticEventGroup_t event_storage;
static StaticSemaphore_t control_storage;
static EventGroupHandle_t events;
static SemaphoreHandle_t control;
static CORE_BLE_GAP_EVT_FUNC_CB gap_cb;
static CORE_BLE_GATT_EVT_FUNC_CB gatt_cb;
static esp_gatt_if_t iface = ESP_GATT_IF_NONE;
static uint16_t handles[ATTR_COUNT];
static bool service_started, data_ready;
static esp_ble_adv_params_t advertising_params;
static CORE_BLE_GAP_ADDR_T local_addr;

typedef struct {
    bool enabled, advertising, subscribed, congested;
    uint16_t id, mtu;
    esp_bd_addr_t addr;
} link_state;
static portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;
static link_state peer = {.id = NO_LINK};
static uint8_t read_buf[VALUE_MAX];
static uint16_t read_len;

static link_state snapshot(void)
{
    portENTER_CRITICAL(&lock);
    link_state state = peer;
    portEXIT_CRITICAL(&lock);
    return state;
}

static void complete(EventBits_t bit, int status)
{
    if (status) ESP_LOGW(TAG, "BLE operation 0x%x failed (%d)", (unsigned)bit, status);
    xEventGroupSetBits(events, status ? FAILED(bit) : bit);
}

static bool wait_result(EventBits_t bit, esp_err_t queued)
{
    if (queued != ESP_OK) {
        ESP_LOGE(TAG, "BLE operation 0x%x rejected (%s)", (unsigned)bit, esp_err_to_name(queued));
        return false;
    }
    EventBits_t mask = bit | FAILED(bit);
    EventBits_t result = xEventGroupWaitBits(events, mask, pdTRUE, pdFALSE, WAIT_TICKS) & mask;
    if (!result) ESP_LOGE(TAG, "BLE operation 0x%x timed out", (unsigned)bit);
    return result == bit;
}

static void gap_event(esp_gap_ble_cb_event_t event, esp_ble_gap_cb_param_t *p)
{
    link_state state = snapshot();
    CORE_BLE_GAP_PARAMS_EVT_T out = {.conn_handle = state.id};
    switch (event) {
    case ESP_GAP_BLE_ADV_DATA_RAW_SET_COMPLETE_EVT:
        complete(ADV_SET, p->adv_data_raw_cmpl.status);
        return;
    case ESP_GAP_BLE_SCAN_RSP_DATA_RAW_SET_COMPLETE_EVT:
        complete(RSP_SET, p->scan_rsp_data_raw_cmpl.status);
        return;
    case ESP_GAP_BLE_ADV_START_COMPLETE_EVT:
        portENTER_CRITICAL(&lock);
        peer.advertising = p->adv_start_cmpl.status == ESP_BT_STATUS_SUCCESS && peer.id == NO_LINK;
        portEXIT_CRITICAL(&lock);
        if (p->adv_start_cmpl.status == ESP_BT_STATUS_SUCCESS)
            puts("AirBridge: BLE advertising started");
        complete(ADV_STARTED, p->adv_start_cmpl.status);
        return;
    case ESP_GAP_BLE_ADV_STOP_COMPLETE_EVT:
        portENTER_CRITICAL(&lock);
        if (p->adv_stop_cmpl.status == ESP_BT_STATUS_SUCCESS) peer.advertising = false;
        portEXIT_CRITICAL(&lock);
        complete(ADV_STOPPED, p->adv_stop_cmpl.status);
        return;
    case ESP_GAP_BLE_SET_STATIC_RAND_ADDR_EVT:
        complete(ADDRESS_SET, p->set_rand_addr_cmpl.status);
        return;
    case ESP_GAP_BLE_READ_RSSI_COMPLETE_EVT:
        if (memcmp(state.addr, p->read_rssi_cmpl.remote_addr, sizeof(state.addr))) return;
        out.type = CORE_BLE_GAP_EVT_CONN_RSSI;
        out.result = p->read_rssi_cmpl.status;
        out.gap_event.link_rssi = p->read_rssi_cmpl.rssi;
        break;
    case ESP_GAP_BLE_UPDATE_CONN_PARAMS_EVT:
        if (memcmp(state.addr, p->update_conn_params.bda, sizeof(state.addr))) return;
        out.type = CORE_BLE_GAP_EVT_CONN_PARAM_UPDATE;
        out.result = p->update_conn_params.status;
        out.gap_event.conn_param = (CORE_BLE_GAP_CONN_PARAMS_T){
            .conn_interval_min = p->update_conn_params.conn_int,
            .conn_interval_max = p->update_conn_params.conn_int,
            .conn_latency = p->update_conn_params.latency,
            .conn_sup_timeout = p->update_conn_params.timeout,
        };
        break;
    default:
        return;
    }
    if (state.enabled && state.id != NO_LINK) gap_cb(&out);
}

static void connected(esp_ble_gatts_cb_param_t *p)
{
    const struct gatts_connect_evt_param *c = &p->connect;
    portENTER_CRITICAL(&lock);
    bool accept = peer.enabled && peer.id == NO_LINK;
    if (accept) {
        peer = (link_state){.enabled = true, .id = c->conn_id, .mtu = ESP_GATT_DEF_BLE_MTU_SIZE};
        memcpy(peer.addr, c->remote_bda, sizeof(peer.addr));
        read_len = 0;
    }
    portEXIT_CRITICAL(&lock);
    if (!accept) {
        esp_ble_gap_disconnect(p->connect.remote_bda);
        return;
    }
    xEventGroupClearBits(events, DISCONNECTED);
    CORE_BLE_GAP_PARAMS_EVT_T out = {.type = CORE_BLE_GAP_EVT_CONNECT, .conn_handle = c->conn_id};
    out.gap_event.connect.role = CORE_BLE_ROLE_SERVER;
    out.gap_event.connect.peer_addr.type = c->ble_addr_type & 1;
    memcpy(out.gap_event.connect.peer_addr.addr, c->remote_bda, sizeof(c->remote_bda));
    out.gap_event.connect.conn_params = (CORE_BLE_GAP_CONN_PARAMS_T){
        .conn_interval_min = c->conn_params.interval, .conn_interval_max = c->conn_params.interval,
        .conn_latency = c->conn_params.latency, .conn_sup_timeout = c->conn_params.timeout,
    };
    gap_cb(&out);
}

static void disconnected(esp_ble_gatts_cb_param_t *p)
{
    portENTER_CRITICAL(&lock);
    bool ours = peer.id == p->disconnect.conn_id;
    bool enabled = peer.enabled;
    if (ours) {
        peer = (link_state){.enabled = enabled, .id = NO_LINK};
        read_len = 0;
    }
    portEXIT_CRITICAL(&lock);
    if (!ours) return;
    complete(DISCONNECTED, 0);
    if (enabled) {
        CORE_BLE_GAP_PARAMS_EVT_T out = {
            .type = CORE_BLE_GAP_EVT_DISCONNECT, .conn_handle = p->disconnect.conn_id,
        };
        out.gap_event.disconnect.role = CORE_BLE_ROLE_SERVER;
        out.gap_event.disconnect.reason = p->disconnect.reason;
        gap_cb(&out); // Core decides whether to resume advertising.
    }
}

static void write_request(const struct gatts_write_evt_param *w, link_state state)
{
    esp_gatt_status_t status = ESP_GATT_OK;
    CORE_BLE_GATT_PARAMS_EVT_T out = {.conn_handle = w->conn_id};
    if (!state.enabled || state.id != w->conn_id) {
        status = ESP_GATT_INVALID_HANDLE;
    } else if (w->is_prep) {
        // Core fragments frames itself. Never treat a partial prepare as a frame.
        status = ESP_GATT_REQ_NOT_SUPPORTED;
    } else if (w->offset) {
        status = ESP_GATT_INVALID_OFFSET;
    } else if (!w->value || !w->len || w->len > VALUE_MAX || w->len > state.mtu - 3) {
        status = ESP_GATT_INVALID_ATTR_LEN;
    } else if (w->handle == handles[CCCD]) {
        if (w->len != 2) {
            status = ESP_GATT_INVALID_ATTR_LEN;
        } else if (w->value[1] || w->value[0] > 1) {
            status = ESP_GATT_REQ_NOT_SUPPORTED;
        } else {
            portENTER_CRITICAL(&lock);
            peer.subscribed = w->value[0] != 0;
            portEXIT_CRITICAL(&lock);
            out.type = CORE_BLE_GATT_EVT_SUBSCRIBE;
            out.gatt_event.subscribe.char_handle = handles[NOTIFY_VALUE];
            out.gatt_event.subscribe.prev_notify = state.subscribed;
            out.gatt_event.subscribe.cur_notify = w->value[0];
        }
    } else if (w->handle == handles[WRITE_VALUE]) {
        out.type = CORE_BLE_GATT_EVT_WRITE_REQ;
        out.gatt_event.write_report.char_handle = w->handle;
        out.gatt_event.write_report.report = (CORE_BLE_DATA_T){.len = w->len, .p_data = w->value};
    } else {
        status = ESP_GATT_WRITE_NOT_PERMIT;
    }
    if (w->need_rsp && esp_ble_gatts_send_response(iface, w->conn_id, w->trans_id, status, NULL) != ESP_OK)
        ESP_LOGW(TAG, "write response failed");
    if (status == ESP_GATT_OK) gatt_cb(&out);
}

static void read_request(const struct gatts_read_evt_param *r, link_state state)
{
    if (!r->need_rsp) return;
    esp_gatt_rsp_t rsp = {0};
    esp_gatt_status_t status = ESP_GATT_OK;
    rsp.attr_value.handle = r->handle;
    rsp.attr_value.offset = r->offset;
    if (!state.enabled || state.id != r->conn_id) {
        status = ESP_GATT_INVALID_HANDLE;
    } else if (r->handle == handles[CCCD]) {
        if (r->offset > 2) status = ESP_GATT_INVALID_OFFSET;
        else {
            rsp.attr_value.len = 2 - r->offset;
            rsp.attr_value.value[0] = r->offset == 0 && state.subscribed;
        }
    } else if (r->handle == handles[READ_VALUE]) {
        CORE_BLE_GATT_PARAMS_EVT_T out = {.type = CORE_BLE_GATT_EVT_READ_CHAR_VALUE, .conn_handle = r->conn_id};
        out.gatt_event.char_read.char_handle = r->handle;
        out.gatt_event.char_read.offset = r->offset;
        gatt_cb(&out);
        portENTER_CRITICAL(&lock);
        if (r->offset > read_len) status = ESP_GATT_INVALID_OFFSET;
        else {
            uint16_t size = read_len - r->offset;
            if (size > state.mtu - 1) size = state.mtu - 1;
            rsp.attr_value.len = size;
            memcpy(rsp.attr_value.value, read_buf + r->offset, size);
        }
        portEXIT_CRITICAL(&lock);
    } else {
        status = ESP_GATT_READ_NOT_PERMIT;
    }
    if (esp_ble_gatts_send_response(iface, r->conn_id, r->trans_id, status, &rsp) != ESP_OK)
        ESP_LOGW(TAG, "read response failed");
}

static void gatts_event(esp_gatts_cb_event_t event, esp_gatt_if_t app, esp_ble_gatts_cb_param_t *p)
{
    if (event == ESP_GATTS_REG_EVT) {
        if (p->reg.app_id != APP_ID) return;
        if (p->reg.status == ESP_GATT_OK) iface = app;
        complete(REGISTERED, p->reg.status);
        return;
    }
    if (iface == ESP_GATT_IF_NONE || (app != iface && app != ESP_GATT_IF_NONE)) return;
    link_state state = snapshot();
    switch (event) {
    case ESP_GATTS_CREAT_ATTR_TAB_EVT:
        if (p->add_attr_tab.status == ESP_GATT_OK && p->add_attr_tab.num_handle == ATTR_COUNT &&
            p->add_attr_tab.handles) {
            memcpy(handles, p->add_attr_tab.handles, sizeof(handles));
            // Bluedroid 5.4 can complete the table with a zero handle when an
            // individual attribute allocation failed. Never advertise that.
            for (unsigned i = 0; i < ATTR_COUNT; ++i) {
                if (!handles[i] || handles[i] == NO_LINK || (i && handles[i] <= handles[i - 1])) {
                    complete(TABLE_CREATED, ESP_GATT_ERROR);
                    return;
                }
            }
            complete(TABLE_CREATED, 0);
        } else {
            complete(TABLE_CREATED, ESP_GATT_ERROR);
        }
        break;
    case ESP_GATTS_START_EVT:
        complete(STARTED, p->start.status);
        break;
    case ESP_GATTS_STOP_EVT:
        complete(STOPPED, p->stop.status);
        break;
    case ESP_GATTS_DELETE_EVT:
        complete(DELETED, p->del.status);
        break;
    case ESP_GATTS_UNREG_EVT: // p is NULL
        iface = ESP_GATT_IF_NONE;
        complete(UNREGISTERED, 0);
        break;
    case ESP_GATTS_CONNECT_EVT:
        connected(p);
        break;
    case ESP_GATTS_DISCONNECT_EVT:
        disconnected(p);
        break;
    case ESP_GATTS_WRITE_EVT:
        write_request(&p->write, state);
        break;
    case ESP_GATTS_EXEC_WRITE_EVT:
        esp_ble_gatts_send_response(iface, p->exec_write.conn_id, p->exec_write.trans_id,
                                    ESP_GATT_REQ_NOT_SUPPORTED, NULL);
        break;
    case ESP_GATTS_READ_EVT:
        read_request(&p->read, state);
        break;
    case ESP_GATTS_MTU_EVT:
        if (state.enabled && state.id == p->mtu.conn_id && p->mtu.mtu >= ESP_GATT_DEF_BLE_MTU_SIZE) {
            portENTER_CRITICAL(&lock);
            peer.mtu = p->mtu.mtu;
            portEXIT_CRITICAL(&lock);
            CORE_BLE_GATT_PARAMS_EVT_T out = {.type = CORE_BLE_GATT_EVT_MTU_REQUEST, .conn_handle = state.id};
            out.gatt_event.exchange_mtu = p->mtu.mtu;
            gatt_cb(&out);
        }
        break;
    case ESP_GATTS_CONGEST_EVT:
        if (state.id == p->congest.conn_id) {
            portENTER_CRITICAL(&lock);
            peer.congested = p->congest.congested;
            portEXIT_CRITICAL(&lock);
        }
        break;
    case ESP_GATTS_CONF_EVT:
        if (state.enabled && state.id == p->conf.conn_id && p->conf.handle == handles[NOTIFY_VALUE]) {
            CORE_BLE_GATT_PARAMS_EVT_T out = {.type = CORE_BLE_GATT_EVT_NOTIFY_TX, .conn_handle = state.id};
            out.gatt_event.notify_result.char_handle = p->conf.handle;
            out.gatt_event.notify_result.result = p->conf.status;
            gatt_cb(&out);
        }
        break;
    default:
        break;
    }
}

static OPERATE_RET register_gap(CORE_BLE_GAP_EVT_FUNC_CB cb)
{
    if (!cb) return OPRT_INVALID_PARM;
    gap_cb = cb;
    return OPRT_OK;
}

static OPERATE_RET register_gatt(CORE_BLE_GATT_EVT_FUNC_CB cb)
{
    if (!cb) return OPRT_INVALID_PARM;
    gatt_cb = cb;
    return OPRT_OK;
}

static bool stop_advertising(void)
{
    return !snapshot().advertising || wait_result(ADV_STOPPED, esp_ble_gap_stop_advertising());
}

// Called with control held. Suppress late callbacks before tearing down the
// service: Core frees its characteristic table before calling stack_deinit.
static bool release_service(void)
{
    portENTER_CRITICAL(&lock);
    peer.enabled = false;
    portEXIT_CRITICAL(&lock);
    bool ok = stop_advertising();
    link_state state = snapshot();
    if (state.id != NO_LINK)
        ok &= wait_result(DISCONNECTED, esp_ble_gap_disconnect(state.addr));
    if (service_started)
        ok &= wait_result(STOPPED, esp_ble_gatts_stop_service(handles[SERVICE]));
    service_started = false;
    data_ready = false;
    if (handles[SERVICE])
        ok &= wait_result(DELETED, esp_ble_gatts_delete_service(handles[SERVICE]));
    if (iface != ESP_GATT_IF_NONE)
        ok &= wait_result(UNREGISTERED, esp_ble_gatts_app_unregister(iface));
    if (esp_ble_gatts_get_callback() == gatts_event)
        ok &= esp_ble_gatts_register_callback(NULL) == ESP_OK;
    if (esp_ble_gap_get_callback() == gap_event)
        ok &= esp_ble_gap_register_callback(NULL) == ESP_OK;
    portENTER_CRITICAL(&lock);
    peer = (link_state){.id = NO_LINK};
    read_len = 0;
    portEXIT_CRITICAL(&lock);
    memset(handles, 0, sizeof(handles));
    return ok;
}

static bool matches_service(const CORE_BLE_SERVICE_PARAMS_T *s)
{
    if (s->type != CORE_BLE_UUID_SERVICE_PRIMARY || s->svc_uuid.uuid_type != CORE_BLE_UUID_TYPE_16 ||
        s->svc_uuid.uuid.uuid16 != service_uuid || s->char_num != 3 || !s->p_char) return false;
    const uint8_t *uuids[] = {write_uuid, notify_uuid, read_uuid};
    const uint8_t props[] = {write_prop, notify_prop, read_prop};
    for (unsigned i = 0; i < 3; ++i) {
        const CORE_BLE_CHAR_PARAMS_T *c = &s->p_char[i];
        if (c->char_uuid.uuid_type != CORE_BLE_UUID_TYPE_128 ||
            memcmp(c->char_uuid.uuid.uuid128, uuids[i], ESP_UUID_LEN_128) ||
            c->property != props[i] || c->value_len != VALUE_MAX) return false;
    }
    return true;
}

// Core calls this before stack_init. The application has already enabled
// Bluedroid, so complete registration here without retaining any Core pointers.
static OPERATE_RET add_service(CORE_BLE_GATTS_PARAMS_T *cfg)
{
    if (!cfg || !cfg->p_service) return OPRT_INVALID_PARM;
    if (cfg->svc_num != 1 || !matches_service(cfg->p_service)) return OPRT_NOT_SUPPORTED;
    if (!gap_cb || !gatt_cb || esp_bluedroid_get_status() != ESP_BLUEDROID_STATUS_ENABLED)
        return OPRT_RESOURCE_NOT_READY;
    if (!control) control = xSemaphoreCreateMutexStatic(&control_storage);
    if (!events) events = xEventGroupCreateStatic(&event_storage);
    if (!control || !events) return OPRT_MALLOC_FAILED;
    if (!xSemaphoreTake(control, WAIT_TICKS)) return OPRT_OS_ADAPTER_BLE_BUSY;
    OPERATE_RET ret = OPRT_OS_ADAPTER_BLE_INIT_FAILED;
    if (!service_started) {
        const uint8_t *mac = esp_bt_dev_get_address();
        if (!mac || iface != ESP_GATT_IF_NONE || esp_ble_gap_get_callback() || esp_ble_gatts_get_callback()) {
            ESP_LOGE(TAG, "BLE host unavailable or in use");
            goto done;
        }
        local_addr.type = CORE_BLE_GAP_ADDR_TYPE_PUBLIC;
        memcpy(local_addr.addr, mac, sizeof(local_addr.addr));
        xEventGroupClearBits(events, 0xffffff);
        if (esp_ble_gap_register_callback(gap_event) != ESP_OK ||
            esp_ble_gatts_register_callback(gatts_event) != ESP_OK ||
            esp_ble_gatt_set_local_mtu(LOCAL_MTU) != ESP_OK ||
            !wait_result(REGISTERED, esp_ble_gatts_app_register(APP_ID)) ||
            !wait_result(TABLE_CREATED, esp_ble_gatts_create_attr_tab(attributes, iface, ATTR_COUNT, 0)) ||
            !wait_result(STARTED, esp_ble_gatts_start_service(handles[SERVICE]))) {
            release_service();
            goto done;
        }
        service_started = true;
    }
    cfg->p_service->handle = handles[SERVICE];
    cfg->p_service->p_char[CORE_COMMON_WRITE_CHAR_INDEX].handle = handles[WRITE_VALUE];
    cfg->p_service->p_char[CORE_COMMON_NOTIFY_CHAR_INDEX].handle = handles[NOTIFY_VALUE];
    cfg->p_service->p_char[CORE_COMMON_READ_CHAR_INDEX].handle = handles[READ_VALUE];
    ret = OPRT_OK;
done:
    xSemaphoreGive(control);
    return ret;
}

static OPERATE_RET stack_init(uint8_t role)
{
    // ble_mgr requests both role flags, but only uses the peripheral API.
    if (!(role & CORE_BLE_ROLE_SERVER)) return OPRT_NOT_SUPPORTED;
    if (!service_started) return OPRT_RESOURCE_NOT_READY;
    portENTER_CRITICAL(&lock);
    peer.enabled = true;
    portEXIT_CRITICAL(&lock);
    CORE_BLE_GAP_PARAMS_EVT_T out = {.type = CORE_BLE_EVT_STACK_INIT, .conn_handle = NO_LINK};
    gap_cb(&out);
    return OPRT_OK;
}

static OPERATE_RET stack_deinit(uint8_t role)
{
    (void)role;
    if (!control || !service_started) return OPRT_OK;
    if (!xSemaphoreTake(control, WAIT_TICKS)) return OPRT_OS_ADAPTER_BLE_BUSY;
    bool ok = release_service();
    xSemaphoreGive(control);
    CORE_BLE_GAP_PARAMS_EVT_T out = {
        .type = CORE_BLE_EVT_STACK_DEINIT, .conn_handle = NO_LINK,
        .result = ok ? OPRT_OK : OPRT_OS_ADAPTER_BLE_DEINIT_FAILED,
    };
    gap_cb(&out);
    return out.result;
}

static OPERATE_RET max_links(uint16_t *count)
{
    if (!count) return OPRT_INVALID_PARM;
    *count = 1;
    return OPRT_OK;
}

static OPERATE_RET get_address(CORE_BLE_GAP_ADDR_T *addr)
{
    if (!addr) return OPRT_INVALID_PARM;
    if (!control || !xSemaphoreTake(control, WAIT_TICKS)) return OPRT_RESOURCE_NOT_READY;
    *addr = local_addr;
    xSemaphoreGive(control);
    return OPRT_OK;
}

static OPERATE_RET set_address(const CORE_BLE_GAP_ADDR_T *addr)
{
    if (!addr) return OPRT_INVALID_PARM;
    if (!control || !xSemaphoreTake(control, WAIT_TICKS)) return OPRT_RESOURCE_NOT_READY;
    link_state state = snapshot();
    OPERATE_RET ret = OPRT_OS_ADAPTER_BLE_BUSY;
    if (state.enabled && !state.advertising && state.id == NO_LINK) {
        CORE_BLE_GAP_ADDR_T copy = *addr;
        if (addr->type == CORE_BLE_GAP_ADDR_TYPE_RANDOM) {
            ret = wait_result(ADDRESS_SET, esp_ble_gap_set_rand_addr(copy.addr)) ? OPRT_OK : OPRT_COM_ERROR;
        } else {
            const uint8_t *mac = esp_bt_dev_get_address();
            ret = addr->type == CORE_BLE_GAP_ADDR_TYPE_PUBLIC && mac &&
                  !memcmp(mac, addr->addr, sizeof(addr->addr)) ? OPRT_OK : OPRT_NOT_SUPPORTED;
        }
        if (ret == OPRT_OK) local_addr = copy;
    }
    xSemaphoreGive(control);
    return ret;
}

static OPERATE_RET adv_stop(void)
{
    if (!control || !xSemaphoreTake(control, WAIT_TICKS)) return OPRT_RESOURCE_NOT_READY;
    bool ok = stop_advertising();
    xSemaphoreGive(control);
    return ok ? OPRT_OK : OPRT_OS_ADAPTER_BLE_ADV_STOP_FAILED;
}

static OPERATE_RET adv_start(const CORE_BLE_GAP_ADV_PARAMS_T *params)
{
    if (!params || params->adv_interval_min < 20 || params->adv_interval_max > 10240 ||
        params->adv_interval_min > params->adv_interval_max) return OPRT_INVALID_PARM;
    // ble_mgr uses milliseconds (default 30/60), as does the SDK's NimBLE
    // adapter. Bluedroid wants 0.625 ms units and rejects values below 32.
    esp_ble_adv_params_t next = {
        .adv_int_min = params->adv_interval_min * 8 / 5,
        .adv_int_max = params->adv_interval_max * 8 / 5,
        .channel_map = params->adv_channel_map ? params->adv_channel_map : ADV_CHNL_ALL,
        .adv_filter_policy = ADV_FILTER_ALLOW_SCAN_ANY_CON_ANY,
    };
    switch (params->adv_type) {
    case CORE_BLE_GAP_ADV_TYPE_CONN_SCANNABLE_UNDIRECTED: next.adv_type = ADV_TYPE_IND; break;
    case CORE_BLE_GAP_ADV_TYPE_NONCONN_SCANNABLE_UNDIRECTED: next.adv_type = ADV_TYPE_SCAN_IND; break;
    case CORE_BLE_GAP_ADV_TYPE_NONCONN_NONSCANNABLE_UNDIRECTED: next.adv_type = ADV_TYPE_NONCONN_IND; break;
    default: return OPRT_NOT_SUPPORTED;
    }
    if (!control || !xSemaphoreTake(control, WAIT_TICKS)) return OPRT_RESOURCE_NOT_READY;
    link_state state = snapshot();
    bool ok = state.enabled && state.id == NO_LINK && data_ready && stop_advertising();
    if (ok) {
        next.own_addr_type = local_addr.type == CORE_BLE_GAP_ADDR_TYPE_RANDOM ? BLE_ADDR_TYPE_RANDOM : BLE_ADDR_TYPE_PUBLIC;
        advertising_params = next;
        ok = wait_result(ADV_STARTED, esp_ble_gap_start_advertising(&advertising_params));
    }
    xSemaphoreGive(control);
    return ok ? OPRT_OK : OPRT_OS_ADAPTER_BLE_ADV_START_FAILED;
}

static OPERATE_RET adv_data(const CORE_BLE_DATA_T *adv, const CORE_BLE_DATA_T *rsp)
{
    if ((adv && (adv->len > ESP_BLE_ADV_DATA_LEN_MAX || (adv->len && !adv->p_data))) ||
        (rsp && (rsp->len > ESP_BLE_ADV_DATA_LEN_MAX || (rsp->len && !rsp->p_data))))
        return OPRT_INVALID_PARM;
    if (!control || !xSemaphoreTake(control, WAIT_TICKS)) return OPRT_RESOURCE_NOT_READY;
    link_state state = snapshot();
    bool ok = state.enabled && stop_advertising();
    if (ok && adv && adv->len)
        ok = wait_result(ADV_SET, esp_ble_gap_config_adv_data_raw(adv->p_data, adv->len));
    if (ok && rsp && rsp->len)
        ok = wait_result(RSP_SET, esp_ble_gap_config_scan_rsp_data_raw(rsp->p_data, rsp->len));
    data_ready = ok && (data_ready || (adv && adv->len));
    if (ok && state.advertising && snapshot().id == NO_LINK)
        ok = wait_result(ADV_STARTED, esp_ble_gap_start_advertising(&advertising_params));
    xSemaphoreGive(control);
    return ok ? OPRT_OK : OPRT_OS_ADAPTER_BLE_ADV_START_FAILED;
}

static bool connected_to(link_state state, uint16_t id)
{
    return state.enabled && state.id != NO_LINK && state.id == id;
}

static OPERATE_RET disconnect_peer(uint16_t id, uint8_t reason)
{
    (void)reason; // The IDF GAP API selects the local termination reason.
    link_state state = snapshot();
    if (!connected_to(state, id)) return OPRT_OS_ADAPTER_BLE_HANDLE_ERROR;
    return esp_ble_gap_disconnect(state.addr) == ESP_OK ? OPRT_OK : OPRT_OS_ADAPTER_BLE_GATT_DISCONN_FAILED;
}

static OPERATE_RET update_params(uint16_t id, const CORE_BLE_GAP_CONN_PARAMS_T *params)
{
    if (!params) return OPRT_INVALID_PARM;
    link_state state = snapshot();
    if (!connected_to(state, id)) return OPRT_OS_ADAPTER_BLE_HANDLE_ERROR;
    esp_ble_conn_update_params_t req = {
        .min_int = params->conn_interval_min, .max_int = params->conn_interval_max,
        .latency = params->conn_latency, .timeout = params->conn_sup_timeout,
    };
    memcpy(req.bda, state.addr, sizeof(req.bda));
    return esp_ble_gap_update_conn_params(&req) == ESP_OK ? OPRT_OK : OPRT_OS_ADAPTER_BLE_CONN_PARAM_UPDATE_FAILED;
}

static OPERATE_RET get_rssi(uint16_t id)
{
    link_state state = snapshot();
    if (!connected_to(state, id)) return OPRT_OS_ADAPTER_BLE_HANDLE_ERROR;
    return esp_ble_gap_read_rssi(state.addr) == ESP_OK ? OPRT_OK : OPRT_OS_ADAPTER_BLE_CONN_RSSI_GET_FAILED;
}

static OPERATE_RET set_value(uint16_t id, uint16_t handle, uint8_t *data, uint16_t len)
{
    if (len > VALUE_MAX || (len && !data)) return OPRT_INVALID_PARM;
    portENTER_CRITICAL(&lock);
    bool valid = connected_to(peer, id) && handle == handles[READ_VALUE];
    if (valid) {
        if (len) memcpy(read_buf, data, len);
        read_len = len;
    }
    portEXIT_CRITICAL(&lock);
    return valid ? OPRT_OK : OPRT_OS_ADAPTER_BLE_HANDLE_ERROR;
}

static OPERATE_RET notify_value(uint16_t id, uint16_t handle, uint8_t *data, uint16_t len)
{
    link_state state = snapshot();
    if (!connected_to(state, id) || handle != handles[NOTIFY_VALUE]) return OPRT_OS_ADAPTER_BLE_HANDLE_ERROR;
    if (!data || !len || len > VALUE_MAX || len > state.mtu - 3) return OPRT_INVALID_PARM;
    if (!state.subscribed) return OPRT_RESOURCE_NOT_READY;
    if (state.congested) return OPRT_OS_ADAPTER_BLE_BUSY;
    return esp_ble_gatts_send_indicate(iface, id, handle, len, data, false) == ESP_OK
        ? OPRT_OK : OPRT_OS_ADAPTER_BLE_NOTIFY_FAILED;
}

static OPERATE_RET mtu_reply(uint16_t id, uint16_t mtu)
{
    // Bluedroid has already replied when ESP_GATTS_MTU_EVT arrives.
    if (!connected_to(snapshot(), id)) return OPRT_OS_ADAPTER_BLE_HANDLE_ERROR;
    return mtu >= ESP_GATT_DEF_BLE_MTU_SIZE && mtu <= ESP_GATT_MAX_MTU_SIZE ? OPRT_OK : OPRT_INVALID_PARM;
}

// Match the non-const extern in TuyaOpen-Core's core_bluetooth.c.
CORE_BLUETOOTH_OPS_T core_bluetooth_ops_platform = {
    .stack_init = stack_init,
    .stack_deinit = stack_deinit,
    .stack_gatt_link = max_links,
    .gap_callback_register = register_gap,
    .gatt_callback_register = register_gatt,
    .gap_addr_set = set_address,
    .gap_address_get = get_address,
    .gap_adv_start = adv_start,
    .gap_adv_stop = adv_stop,
    .gap_adv_rsp_data_set = adv_data,
    .gap_adv_rsp_data_update = adv_data,
    .gap_disconnect = disconnect_peer,
    .gap_conn_param_update = update_params,
    .gap_rssi_get = get_rssi,
    .gatts_service_add = add_service,
    .gatts_value_set = set_value,
    .gatts_value_notify = notify_value,
    .gatts_exchange_mtu_reply = mtu_reply,
};
