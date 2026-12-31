// Single owner of the Tuya client. The IDF STA is driven by Tuya netcfg,
// never by the local web panel, and Wi-Fi callbacks never block on MQTT.
#include "bridge.h"
#include "binding.h"
#include "esp_app_desc.h"
#include "esp_bt.h"
#include "esp_bt_main.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "esp_system.h"
#include "nvs_flash.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "cJSON.h"
#include "core_api.h"
#include "core_netif.h"
#include "core_event_info.h"
#include "tuya_iot.h"
#include "tuya_iot_dp.h"
#include "tuya_lan.h"
#include "ble_mgr.h"
#include "ble_netcfg.h"
#include <stdio.h>
#include <string.h>

#define SETUP_NAME "AB04"
static tuya_iot_client_t client;
static char product[17], uuid[21], authkey[33];
static nvs_handle_t station;
static QueueHandle_t credentials;
static atomic_bool resetting, mqtt, reboot, bound;
static bool joining, licensed, token_requested;
static int64_t retry_at, expires;
static network pending;
static tuya_binding_info_t binding;

const char *ab_cloud_setup_name(void) { return licensed ? SETUP_NAME : NULL; }

static void require_ok(int rc, const char *step)
{
    if (rc != OPRT_OK) {
        printf("Tuya startup failed at %s (%d)\n",step,rc);
        abort();
    }
}
#ifdef AB_SETUP_DIAG
#include "setup_diag.h"
#else
static void quiet_log(const char *unused) { (void)unused; }
#endif
static bool network_check(void) { return online; }
static void link_changed(CORE_NETIF_LINK_STAT_E link)
{
    NW_IP_S ip = {0};
    TUYA_IP_ADDR_T addr = 0;
    if (link == CORE_NETIF_LINK_UP && core_netif_get_ip(&ip) == OPRT_OK && *ip.ip)
        addr = core_net_str2addr(ip.ip);
    core_network_set_active_ip(addr);
}
static bool read_license(void)
{
    // Factory data is never part of the distributable application image.
    nvs_handle_t keys;
    if (nvs_flash_init_partition("ab_keys") != ESP_OK ||
        nvs_open_from_partition("ab_keys","tuya",NVS_READONLY,&keys) != ESP_OK) return false;
    size_t p = sizeof(product), u = sizeof(uuid), a = sizeof(authkey);
    bool ok = nvs_get_str(keys,"pid",product,&p)==ESP_OK && p==17 &&
              nvs_get_str(keys,"uuid",uuid,&u)==ESP_OK && (u==17 || u==21) &&
              nvs_get_str(keys,"authkey",authkey,&a)==ESP_OK && a==33;
    nvs_close(keys);
    return ok;
}
static int received_credentials(ble_netcfg_info_t *info)
{
    if (!info || !setup_mode || !info->s_len || info->s_len>32 || info->p_len>64 ||
        info->t_len<10 || info->t_len>BLE_NETCFG_TOKEN_LEN) {
        reboot=true;
        return OPRT_INVALID_PARM;
    }
    return xQueueSend(credentials, info, 0)==pdTRUE ? OPRT_OK : OPRT_COM_ERROR;
}
static int request_token(tuya_iot_config_t *cfg)
{
    (void)cfg;
    // Core's token wait blocks on a semaphore, including when the callback
    // fails. Return to clean provisioning state on retry or startup failure.
    if (!setup_mode || token_requested) { reboot=true; return OPRT_COM_ERROR; }
    token_requested=true;
    tuya_ble_cfg_t ble = {.client=&client,.device_name=SETUP_NAME};
    int result = tuya_ble_init(&ble);
    if (!result) result=ble_netcfg_start(received_credentials);
    if (result) {
        printf("Tuya BLE netcfg failed (%d)\n",result);
        vTaskDelay(pdMS_TO_TICKS(5000));
        reboot=true;
    }
    else puts("Tuya BLE netcfg ready");
    return result;
}
static void on_event(tuya_iot_client_t *c, tuya_event_msg_t *e)
{
    (void)c;
#ifdef AB_SETUP_DIAG
    if (e->id == TUYA_EVENT_ACTIVATE_SUCCESSED) puts("ABdiag activated");
    if (e->id == TUYA_EVENT_BINDED_NOTIFY) puts("ABdiag bound");
    if (e->id == TUYA_EVENT_MQTT_CONNECTED) puts("ABdiag MQTT up");
    if (e->id == TUYA_EVENT_MQTT_DISCONNECT) puts("ABdiag MQTT down");
    if (e->id == TUYA_EVENT_DP_RECEIVE_OBJ) puts("ABdiag DP received");
    if (e->id == TUYA_EVENT_RESET) puts("ABdiag reset event");
#endif
    switch (e->id) {
    case TUYA_EVENT_ACTIVATE_SUCCESSED: bound=true; break;
    case TUYA_EVENT_MQTT_CONNECTED:
        mqtt=true;
        if (setup_mode) reboot=true;
        else ab_dp_refresh();
        break;
    case TUYA_EVENT_MQTT_DISCONNECT: mqtt=false; break;
    case TUYA_EVENT_RESET: mqtt=false; blocked=true; break;
    case TUYA_EVENT_RESET_COMPLETE:
        nvs_erase_key(station,"sta");
        nvs_commit(station);
        reboot=true;
        break;
    case TUYA_EVENT_DP_RECEIVE_OBJ: {
        const dp_obj_recv_t *r=e->value.dpobj;
        if (setup_mode || !r || (r->devid && *r->devid && strcmp(r->devid,c->activate.devid))) break;
        for (uint32_t i=0;i<r->dpscnt;i++) {
            const dp_obj_t *dp=&r->dps[i];
            if (dp->id==101 && dp->type==PROP_STR && dp->value.dp_str)
                ab_dp_receive(dp->value.dp_str);
        }
        break;
    }
    default: break;
    }
}

bool ab_report(unsigned id, const char *value)
{
    if (id<102 || id>114 || strlen(value)>AB_DP_MAX || !online) return false;
    dp_obj_t dp={.id=id,.type=PROP_STR,.value.dp_str=(char*)value};
    int rc=tuya_iot_dp_obj_report(&client,NULL,&dp,1,DP_REPT_NO_FILTER_FLAG);
#ifdef AB_SETUP_DIAG
    if (id==102 || id==103 || rc!=OPRT_OK) printf("ABdiag DP %u report rc=%d\n",id,rc);
#endif
    return rc==OPRT_OK;
}

static void worker(void *unused)
{
    require_ok(tuya_iot_start(&client),"start");
    for (;;) {
        if (atomic_exchange(&resetting,false)) tuya_iot_reset(&client);
#ifdef AB_SETUP_DIAG
        diag_yield(&client);
#else
        tuya_iot_yield(&client);
#endif
        if (!setup_mode && online && (mqtt || tuya_lan_is_connected())) ab_dp_flush();
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}
static bool configure(const network *saved)
{
    wifi_config_t cfg={0};
    memcpy(cfg.sta.ssid,saved->ssid,sizeof(saved->ssid));
    memcpy(cfg.sta.password,saved->pass,sizeof(saved->pass));
    cfg.sta.scan_method=WIFI_ALL_CHANNEL_SCAN;
    cfg.sta.sort_method=WIFI_CONNECT_AP_BY_SIGNAL;
    cfg.sta.threshold.authmode=saved->pass[0]?WIFI_AUTH_WPA2_PSK:WIFI_AUTH_OPEN;
    return esp_wifi_set_config(WIFI_IF_STA,&cfg)==ESP_OK;
}

void ab_cloud_init(void)
{
    setup_mode=true;
    licensed=read_license();
    if (!licensed) {
        puts("AirBridge Tuya: missing per-device factory license. Activation disabled.");
        return;
    }
    ESP_ERROR_CHECK(nvs_flash_init_partition("ab_cloud"));
    ESP_ERROR_CHECK(nvs_open_from_partition("ab_cloud","tuya_sta",NVS_READWRITE,&station));
    cJSON_InitHooks(&(cJSON_Hooks){.malloc_fn=core_malloc,.free_fn=core_free});
    require_ok(core_time_service_init(),"time");
#ifdef AB_SETUP_DIAG
    require_ok(core_log_init(CORE_LOG_LEVEL_WARN,512,diag_log),"log");
    tuya_dev_evt_set_cb(diag_network);
#else
    require_ok(core_log_init(CORE_LOG_LEVEL_ERR,512,quiet_log),"log");
#endif
    require_ok(core_kv_init(&(core_kv_cfg_t){0}),"kv");
    require_ok(core_sw_timer_init(),"timer");
    require_ok(core_workq_init(),"queue");
    require_ok(tuya_iot_init(&client,&(tuya_iot_config_t){
        .software_ver=esp_app_get_description()->version,
        .productkey=product, .uuid=uuid, .authkey=authkey,
        .event_handler=on_event,.network_check=network_check
    }),"client");
    setup_mode=!tuya_iot_activated(&client);
    if (setup_mode) {
        credentials=xQueueCreate(1,sizeof(ble_netcfg_info_t));
        if (!credentials) abort();
        esp_bt_controller_config_t ctrl=BT_CONTROLLER_INIT_CONFIG_DEFAULT();
        ESP_ERROR_CHECK(esp_bt_controller_init(&ctrl));
        ESP_ERROR_CHECK(esp_bt_controller_enable(ESP_BT_MODE_BTDM));
        esp_bluedroid_config_t host=BT_BLUEDROID_INIT_CONFIG_DEFAULT();
        ESP_ERROR_CHECK(esp_bluedroid_init_with_cfg(&host));
        ESP_ERROR_CHECK(esp_bluedroid_enable());
    } else {
        size_t len=sizeof pending;
        if (nvs_get_blob(station,"sta",&pending,&len)==ESP_OK && len==sizeof pending &&
            pending.ssid[0] && configure(&pending)) puts("Restoring Tuya station");
        else {
            memset(&pending,0,sizeof pending);
            puts("Tuya network unavailable. Hold IO0 for 5s to reset pairing.");
        }
    }
    require_ok(core_netif_set_link_cb(link_changed),"netif");
    require_ok(tuya_iot_token_get_port_register(&client,request_token),"BLE");
}
void ab_cloud_start(void)
{
    if (licensed && xTaskCreate(worker,"tuya",12288,NULL,4,NULL)!=pdPASS) abort();
}
void ab_cloud_reset(void)
{
    if (setup_mode) reboot=true;
    else if (licensed) resetting=true;
}
void ab_cloud_tick(int64_t now)
{
#ifdef AB_SETUP_DIAG
    diag_tick(now);
#endif
    if (reboot || (expires && now>expires)) {
        vTaskDelay(pdMS_TO_TICKS(800));
        esp_restart();
    }
    if (!licensed) return;
    if (setup_mode && !joining) {
        ble_netcfg_info_t info;
        if (xQueueReceive(credentials,&info,0)!=pdTRUE) return;
        memcpy(pending.ssid,info.ssid,info.s_len);
        memcpy(pending.pass,info.passwd,info.p_len);
        if (!ab_decode_token(info.token,info.t_len,binding.region,binding.token,binding.regist_key) ||
            !configure(&pending)) {
            puts("Invalid provisioning data, returning to BLE setup");
            reboot=true; return;
        }
        joining=true;
        expires=now+120000;
    }
    if (setup_mode && online && binding.token[0]) {
        // Only persist a network after DHCP. Never save the transient token.
        ESP_ERROR_CHECK(nvs_set_blob(station,"sta",&pending,sizeof pending));
        ESP_ERROR_CHECK(nvs_commit(station));
        ble_netcfg_stop();
        require_ok(core_event_publish(EVENT_LINK_ACTIVATE,&binding),"activation");
        memset(&binding,0,sizeof binding);
    }
    if (atomic_exchange(&bound,false)) expires=now+15000;
    if (!online && now>=retry_at && pending.ssid[0]) {
        esp_wifi_connect();
        retry_at=now+7000;
    }
}
