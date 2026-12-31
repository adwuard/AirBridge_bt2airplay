// cc -std=c11 -Wall -Wextra -Werror -DAIRBRIDGE_TUYA -DAB_BT_TEST -Istandalone/main -Istandalone/tests standalone/main/bt_devices.c standalone/tests/bt_devices_test.c -o /tmp/bt_devices_test
#include "bt_devices.h"
#include "direct.h"
#include <stdio.h>
#include <string.h>

atomic_bool connected, playing, pairing, pair_request, active;
atomic_int testing;
bool in_critical;
static bool confirmed, fail_io, fail_connect;
static int64_t clock_ms;
static unsigned dialed, closed, removed, named;
static unsigned calls;
static esp_avrc_ct_cb_t controller;
static bool fail_media;
static unsigned media_count;
static uint8_t tl, code, state;
static struct store { uint8_t data[1024]; size_t size; } flash;
static bool bonded[16] = {[1] = true, [2] = true};
static const char *one = "AABBCCDDEE01", *two = "AABBCCDDEE02", *three = "AABBCCDDEE03";

static void address(esp_bd_addr_t addr, unsigned n)
{
    memcpy(addr, (uint8_t[]){0xaa,0xbb,0xcc,0xdd,0xee,n}, 6);
}

esp_err_t nvs_open(const char *ns, int mode, nvs_handle_t *handle)
{
    assert(!in_critical && !strcmp(ns, "direct") && mode == NVS_READWRITE);
    *handle = &flash;
    return ESP_OK;
}
esp_err_t nvs_get_blob(nvs_handle_t h, const char *key, void *data, size_t *size)
{
    assert(!in_critical && !strcmp(key, "bt_devs_v1") && h->size <= *size);
    if (!h->size) return ESP_ERR_NVS_NOT_FOUND;
    memcpy(data, h->data, h->size);
    *size = h->size;
    return ESP_OK;
}
esp_err_t nvs_set_blob(nvs_handle_t h, const char *key, const void *data, size_t size)
{
    assert(!in_critical && !strcmp(key, "bt_devs_v1") && size <= sizeof(h->data));
    if (fail_io) return TEST_IO_ERROR;
    memcpy(h->data, data, size);
    h->size = size;
    return ESP_OK;
}
esp_err_t nvs_commit(nvs_handle_t h) { assert(!in_critical && h == &flash); return ESP_OK; }
int64_t esp_timer_get_time(void) { assert(!in_critical); return clock_ms * 1000; }
esp_err_t esp_bt_gap_get_bond_device_list(int *count, esp_bd_addr_t *out)
{
    assert(!in_critical);
    int n = 0;
    for (unsigned i = 1; i < 16 && n < *count; ++i)
        if (bonded[i]) address(out[n++], i);
    *count = n;
    return ESP_OK;
}
esp_err_t esp_bt_gap_ssp_confirm_reply(esp_bd_addr_t a, bool allow)
{ assert(!in_critical && a[5]); confirmed = allow; return ESP_OK; }
esp_err_t esp_bt_gap_remove_bond_device(esp_bd_addr_t a)
{ assert(!in_critical); removed = a[5]; return ESP_OK; }
esp_err_t esp_bt_gap_read_remote_name(esp_bd_addr_t a)
{ assert(!in_critical); named = a[5]; return ESP_OK; }
esp_err_t esp_a2d_sink_connect(esp_bd_addr_t a)
{ assert(!in_critical); ++calls; dialed = a[5]; return fail_connect ? TEST_IO_ERROR : ESP_OK; }
esp_err_t esp_a2d_sink_disconnect(esp_bd_addr_t a)
{ assert(!in_critical); closed = a[5]; return ESP_OK; }
esp_err_t esp_avrc_ct_init(void)
{ assert(!in_critical); controller = NULL; return ESP_OK; }
esp_err_t esp_avrc_ct_register_callback(esp_avrc_ct_cb_t cb)
{ assert(!in_critical && !controller && cb); controller = cb; return ESP_OK; }
esp_err_t esp_avrc_ct_send_passthrough_cmd(uint8_t label, uint8_t key, uint8_t action)
{
    assert(!in_critical && controller && label <= 15 && action <= 1);
    if (fail_media) return TEST_IO_ERROR;
    assert(!media_count || tl != label);
    tl = label; code = key; state = action; media_count++;
    return ESP_OK;
}

static void tick(int elapsed) { clock_ms += elapsed; ab_bt_tick(clock_ms); }
static void ready(void)
{
    esp_a2d_cb_param_t p = {.a2d_prof_stat.init_state = ESP_A2D_INIT_SUCCESS};
    ab_bt_a2dp(ESP_A2D_PROF_STATE_EVT, &p);
}
static bool link(unsigned n, int state, int reason)
{
    esp_a2d_cb_param_t p = {.conn_stat = {.state = state, .disc_rsn = reason}};
    address(p.conn_stat.remote_bda, n);
    bool accept = ab_bt_a2dp(ESP_A2D_CONNECTION_STATE_EVT, &p);
    if (accept) connected = state == ESP_A2D_CONNECTION_STATE_CONNECTED;
    if (connected) pairing = false;
    return accept;
}
static void auth(unsigned n, const char *name)
{
    esp_bt_gap_cb_param_t p = {0};
    address(p.auth_cmpl.bda, n);
    strcpy((char *)p.auth_cmpl.device_name, name);
    bonded[n] = true;
    ab_bt_gap(ESP_BT_GAP_AUTH_CMPL_EVT, &p);
}
static void removed_event(unsigned n)
{
    esp_bt_gap_cb_param_t p = {0};
    address(p.remove_bond_dev_cmpl.bda, n);
    bonded[n] = false;
    ab_bt_gap(ESP_BT_GAP_REMOVE_BOND_DEV_COMPLETE_EVT, &p);
}

static void remote(unsigned n)
{
    esp_avrc_ct_cb_param_t p = {.conn_stat.connected = n != 0};
    if (n) address(p.conn_stat.remote_bda, n);
    controller(ESP_AVRC_CT_CONNECTION_STATE_EVT, &p);
}

static void response(uint8_t label, int result)
{
    esp_avrc_ct_cb_param_t p = {.psth_rsp = {.tl = label, .key_code = code,
        .key_state = ESP_AVRC_PT_CMD_STATE_PRESSED, .rsp_code = result}};
    controller(ESP_AVRC_CT_PASSTHROUGH_RSP_EVT, &p);
}

// Phone 2 is the only approved, linked A2DP source in this test.
static void media_controls(void)
{
    assert(!ab_bt_media_ready() && ab_bt_media_press(AB_KEY_PLAY) == AB_KEY_UNSUPPORTED);
    remote(1);
    assert(!ab_bt_media_ready() && ab_bt_media_press(AB_KEY_NEXT) == AB_KEY_UNSUPPORTED);
    remote(0);
    remote(2);
    assert(ab_bt_media_ready() && !media_count);
    const ab_media_key keys[] = {AB_KEY_PREV, AB_KEY_PLAY, AB_KEY_PAUSE, AB_KEY_NEXT};
    const uint8_t expected[] = {0x4c, 0x44, 0x46, 0x4b};
    for (int i = 0; i < 12; i++) { // Include transaction label wraparound
        assert(ab_bt_media_press(keys[i%4]) == AB_KEY_PENDING);
        assert(!state && code == expected[i%4]);
        assert(ab_bt_media_press(AB_KEY_NEXT) == AB_KEY_FAILED);
        response(tl, ESP_AVRC_RSP_ACCEPT);
        tick(40);
        assert(ab_bt_media_poll() == AB_KEY_PENDING && !state);
        tick(20);
        assert(ab_bt_media_poll() == AB_KEY_SENT && state == 1 && code == expected[i%4]);
    }
    assert(media_count == 24 && !playing);
    assert(ab_bt_media_press(AB_KEY_PLAY) == AB_KEY_PENDING);
    response(tl ^ 2, ESP_AVRC_RSP_REJECT); // Wrong transaction, no valid response.
    tick(80);
    assert(ab_bt_media_poll() == AB_KEY_PENDING);
    tick(40);
    assert(ab_bt_media_poll() == AB_KEY_SENT && state == 1);

    assert(ab_bt_media_press(AB_KEY_NEXT) == AB_KEY_PENDING);
    response(tl, ESP_AVRC_RSP_NOT_IMPL);
    tick(100);
    assert(ab_bt_media_poll() == AB_KEY_UNSUPPORTED && state == 1);
    assert(ab_bt_media_press(AB_KEY_PREV) == AB_KEY_PENDING);
    response(tl, ESP_AVRC_RSP_REJECT);
    tick(100);
    assert(ab_bt_media_poll() == AB_KEY_FAILED && state == 1);

    fail_media = true;
    assert(ab_bt_media_press(AB_KEY_PAUSE) == AB_KEY_FAILED);
    fail_media = false;
    assert(ab_bt_media_press(AB_KEY_PAUSE) == AB_KEY_PENDING);
    tick(120);
    fail_media = true;
    assert(ab_bt_media_poll() == AB_KEY_PENDING);
    fail_media = false;
    tick(20);
    assert(ab_bt_media_poll() == AB_KEY_SENT && state == 1 && media_count == 32);

    assert(ab_bt_media_press(AB_KEY_PAUSE) == AB_KEY_PENDING);
    remote(0); // IDF 5.4 emits a zero BDA on AVRCP disconnect.
    assert(!ab_bt_media_ready());
    remote(2);
    tick(150);
    assert(ab_bt_media_poll() == AB_KEY_UNSUPPORTED && media_count == 33);
}

int main(void)
{
    ab_bt_entry list[AB_BT_MAX];
    assert(!ab_bt_auto() && !ab_bt_set_auto(true) && !ab_bt_list(list));
    ab_bt_init();
    assert(ab_bt_auto() && ab_bt_list(list) == 2 && !strcmp(list[0].id, one));
    tick(3000);
    assert(!calls); // Asynchronous profile init.
    ready();
    assert(!ab_bt_command("connect", three) && !ab_bt_command("forget", "xyz"));
    assert(ab_bt_command("prefer", two));
    assert(ab_bt_set_auto(false) && !ab_bt_auto());
    fail_io = true;
    assert(!ab_bt_set_auto(true) && !ab_bt_auto() && !ab_bt_command("prefer", one));
    fail_io = false;
    ab_bt_init();
    ready();
    tick(30000);
    assert(!calls && !ab_bt_auto() && ab_bt_list(list) == 2 && !strcmp(list[0].id, two));

    assert(ab_bt_set_auto(true));
    pair_request = true;
    tick(3000);
    pair_request = false;
    pairing = true;
    tick(120000);
    assert(!calls);
    pairing = false;
    active = true;
    tick(10000);
    assert(!calls);
    active = false;
    tick(1);
    assert(dialed == 2 && calls == 1 && !ab_bt_command("connect", one));
    link(2, ESP_A2D_CONNECTION_STATE_CONNECTING, 0);
    tick(10000);
    assert(calls == 1);
    assert(!link(2, ESP_A2D_CONNECTION_STATE_DISCONNECTED, ESP_A2D_DISC_RSN_NORMAL));
    tick(1999);
    assert(calls == 1);
    tick(1);
    assert(calls == 2 && dialed == 1);
    link(1, ESP_A2D_CONNECTION_STATE_DISCONNECTED, ESP_A2D_DISC_RSN_NORMAL);
    tick(7999);
    assert(calls == 2);
    fail_connect = true;
    tick(1);
    assert(calls == 3 && dialed == 2);
    tick(2000);
    assert(calls == 4 && dialed == 1);
    fail_connect = false;
    tick(120000);
    assert(calls == 4);

    assert(ab_bt_command("connect", two));
    esp_a2d_cb_param_t a = {0};
    address(a.audio_cfg.remote_bda, 2);
    assert(ab_bt_a2dp(ESP_A2D_AUDIO_CFG_EVT, &a));
    assert(!ab_bt_a2dp(ESP_A2D_AUDIO_STATE_EVT, &a));
    assert(link(2, ESP_A2D_CONNECTION_STATE_CONNECTED, 0));
    assert(ab_bt_a2dp(ESP_A2D_AUDIO_STATE_EVT, &a));
    assert(!link(1, ESP_A2D_CONNECTION_STATE_DISCONNECTED, ESP_A2D_DISC_RSN_NORMAL));
    assert(connected && !ab_bt_command("connect", one) && !ab_bt_command("disconnect", one));
    tick(30000);
    assert(named == 2 && calls == 5);
    esp_bt_gap_cb_param_t g = {0};
    address(g.read_rmt_name.bda, 2);
    strcpy((char *)g.read_rmt_name.rmt_name, "客厅手机");
    ab_bt_gap(ESP_BT_GAP_READ_REMOTE_NAME_EVT, &g);
    assert(ab_bt_list(list) == 2 && list[0].connected && !strcmp(list[0].name, "客厅手机"));
    media_controls();
    assert(link(2, ESP_A2D_CONNECTION_STATE_DISCONNECTED, ESP_A2D_DISC_RSN_ABNORMAL));
    assert(!ab_bt_media_ready());
    remote(0);
    tick(2000);
    assert(calls == 6 && dialed == 2);
    remote(2); // AVRCP may connect before the A2DP event.
    assert(!ab_bt_media_ready());
    assert(link(2, ESP_A2D_CONNECTION_STATE_CONNECTED, 0));
    assert(ab_bt_media_ready());
    assert(ab_bt_command("disconnect", two) && closed == 2);
    assert(!ab_bt_media_ready());
    assert(link(2, ESP_A2D_CONNECTION_STATE_DISCONNECTED, ESP_A2D_DISC_RSN_ABNORMAL));
    closed = 0;
    assert(!link(2, ESP_A2D_CONNECTION_STATE_CONNECTED, 0));
    tick(10);
    assert(closed == 2);
    link(2, ESP_A2D_CONNECTION_STATE_DISCONNECTED, ESP_A2D_DISC_RSN_NORMAL);
    tick(120000);
    assert(calls == 6 && ab_bt_auto());

    esp_bt_gap_cb_param_t confirm = {0};
    address(confirm.cfm_req.bda, 3);
    ab_bt_gap(ESP_BT_GAP_CFM_REQ_EVT, &confirm);
    assert(!confirmed);
    auth(3, "unknown");
    assert(!link(3, ESP_A2D_CONNECTION_STATE_CONNECTED, 0));
    address(a.audio_stat.remote_bda, 3);
    assert(!ab_bt_a2dp(ESP_A2D_AUDIO_STATE_EVT, &a));
    tick(20);
    assert(removed == 3 && ab_bt_list(list) == 2);
    // Simulate power loss between Just Works and removal completion.
    ab_bt_init();
    ready();
    assert(ab_bt_list(list) == 2 && !ab_bt_command("connect", three));
    removed_event(3);
    pairing = true;
    ab_bt_gap(ESP_BT_GAP_CFM_REQ_EVT, &confirm);
    assert(confirmed);
    auth(3, "123456789012345678901234567890123456789012345678901234567890x手机");
    assert(ab_bt_list(list) == 3 && strlen(list[2].name) == 61);
    assert(link(3, ESP_A2D_CONNECTION_STATE_CONNECTED, 0));
    remote(3);
    assert(ab_bt_media_ready());
    tick(20);
    assert(ab_bt_command("forget", three) && removed == 3);
    assert(!ab_bt_media_ready());
    assert(!ab_bt_command("connect", one));
    removed_event(3);
    assert(link(3, ESP_A2D_CONNECTION_STATE_DISCONNECTED, ESP_A2D_DISC_RSN_ABNORMAL));
    tick(30000);
    assert(calls == 6 && ab_bt_list(list) == 2);
    bonded[1] = false;
    ab_bt_init();
    assert(ab_bt_list(list) == 1 && !strcmp(list[0].name, "客厅手机"));
    ready();
    tick(2000);
    assert(calls == 7 && dialed == 2);
    assert(ab_bt_set_auto(false));
    assert(!link(2, ESP_A2D_CONNECTION_STATE_CONNECTED, 0));
    tick(20);
    assert(closed == 2);
    link(2, ESP_A2D_CONNECTION_STATE_DISCONNECTED, ESP_A2D_DISC_RSN_NORMAL);
    tick(60000);
    assert(calls == 7);
    assert(ab_bt_command("forget", two));
    bonded[2] = false; // Bluedroid removed the key but no completion arrived.
    tick(15000);
    assert(ab_bt_list(list) == 0);
    pairing = true;
    for (unsigned i = 1; i <= AB_BT_MAX; ++i) auth(i, "手机");
    auth(9, "overflow");
    tick(20);
    assert(removed == 9 && ab_bt_list(list) == AB_BT_MAX);
    assert(ab_bt_command("prefer", three));
    ab_bt_init();
    assert(ab_bt_list(list) == AB_BT_MAX && !strcmp(list[0].id, three));
    puts("Bluetooth device manager tests passed");
}
