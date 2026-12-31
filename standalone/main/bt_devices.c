#ifdef AIRBRIDGE_TUYA
#include "bt_devices.h"
#include "direct.h"
#include "nvs.h"
#include <stdio.h>
#include <string.h>
#ifndef AB_BT_TEST
#include "esp_avrc_api.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#endif

#define PREF_KEY "bt_devs_v1"
#define OPEN_TIMEOUT_MS 15000

typedef struct {
    esp_bd_addr_t addr;
    char name[64];
} device;
typedef struct {
    uint8_t count, automatic;
    device devices[AB_BT_MAX];
} preferences;

static nvs_handle_t store;
static preferences prefs;
static portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
// BTC and the main loop share these fields. Never hold mux over calls to
// Bluedroid, NVS, logging, or the PCM pipeline. Only the main loop saves.
static struct {
    bool ready, dirty, read_name, manual, auto_open;
    unsigned attempts;
    int64_t due, deadline, save_after, ignore_until, forget_until;
    enum { IDLE, OPENING, LINKED, REJECTED } state;
    esp_bd_addr_t peer, ignored, forgetting;
    esp_bd_addr_t remote;
    uint8_t key, label, response;
    int64_t pressed_at;
    esp_bd_addr_t denied[AB_BT_MAX];
    unsigned denied_count;
} bt;

static int64_t now_ms(void) { return esp_timer_get_time() / 1000; }
static bool same(const uint8_t *a, const uint8_t *b) { return !memcmp(a, b, ESP_BD_ADDR_LEN); }

static int index_of(const preferences *list, const uint8_t *addr)
{
    for (unsigned i = 0; i < list->count; ++i)
        if (same(addr, list->devices[i].addr)) return (int)i;
    return -1;
}

static void erase(unsigned i)
{
    --prefs.count;
    memmove(prefs.devices+i, prefs.devices+i+1, (prefs.count-i)*sizeof(device));
    memset(&prefs.devices[prefs.count], 0, sizeof(device));
    bt.dirty = true;
    bt.attempts = 0;
}

static bool save(const preferences *record)
{
    return nvs_set_blob(store, PREF_KEY, record, sizeof(*record)) == ESP_OK &&
           nvs_commit(store) == ESP_OK;
}

typedef struct {
    int count;
    esp_bd_addr_t addr[CONFIG_BT_SMP_MAX_BONDS];
} bonds;

static bool read_bonds(bonds *b)
{
    b->count = CONFIG_BT_SMP_MAX_BONDS;
    return esp_bt_gap_get_bond_device_list(&b->count, b->addr) == ESP_OK;
}

static bool bonded(const bonds *b, const uint8_t *addr)
{
    for (int i = 0; i < b->count; ++i)
        if (same(b->addr[i], addr)) return true;
    return false;
}

static void remote_event(esp_avrc_ct_cb_event_t event, esp_avrc_ct_cb_param_t *p)
{
    portENTER_CRITICAL(&mux);
    if (event == ESP_AVRC_CT_CONNECTION_STATE_EVT) {
        // Bluedroid supports a single CT peer. It may connect before A2DP,
        // and IDF 5.4 clears the address before notifying us of a disconnect.
        if (!p->conn_stat.connected) {
            memset(bt.remote, 0, sizeof(bt.remote));
            bt.key = 0;
        } else {
            if (!same(bt.remote, p->conn_stat.remote_bda)) bt.key = 0;
            memcpy(bt.remote, p->conn_stat.remote_bda, sizeof(bt.remote));
        }
    } else if (event == ESP_AVRC_CT_PASSTHROUGH_RSP_EVT &&
               p->psth_rsp.key_state == ESP_AVRC_PT_CMD_STATE_PRESSED &&
               p->psth_rsp.key_code == bt.key && p->psth_rsp.tl == bt.label) {
        bt.response = p->psth_rsp.rsp_code;
    }
    portEXIT_CRITICAL(&mux);
}

static bool media_ready_locked(void)
{
    return bt.ready && bt.state == LINKED && !bt.manual &&
           same(bt.remote, bt.peer) && !same(bt.forgetting, bt.peer) &&
           index_of(&prefs, bt.peer) >= 0;
}

bool ab_bt_media_ready(void)
{
    portENTER_CRITICAL(&mux);
    bool ready = media_ready_locked();
    portEXIT_CRITICAL(&mux);
    return ready;
}

ab_key_result ab_bt_media_press(ab_media_key key)
{
    static const uint8_t codes[] = {
        [AB_KEY_PREV] = ESP_AVRC_PT_CMD_BACKWARD, [AB_KEY_PLAY] = ESP_AVRC_PT_CMD_PLAY,
        [AB_KEY_PAUSE] = ESP_AVRC_PT_CMD_PAUSE, [AB_KEY_NEXT] = ESP_AVRC_PT_CMD_FORWARD
    };
    if ((unsigned)key >= sizeof(codes)) return AB_KEY_UNSUPPORTED;
    int64_t now = now_ms();
    portENTER_CRITICAL(&mux);
    bool ready = media_ready_locked();
    if (!ready || bt.key) {
        portEXIT_CRITICAL(&mux);
        return ready ? AB_KEY_FAILED : AB_KEY_UNSUPPORTED;
    }
    // A tap consumes two distinct four-bit transaction labels.
    uint8_t label = (bt.label + 2) & ESP_AVRC_TRANS_LABEL_MAX;
    bt.label = label;
    bt.key = codes[key];
    bt.response = 0;
    bt.pressed_at = now;
    portEXIT_CRITICAL(&mux);
    if (esp_avrc_ct_send_passthrough_cmd(label, codes[key], ESP_AVRC_PT_CMD_STATE_PRESSED) == ESP_OK)
        return AB_KEY_PENDING;
    portENTER_CRITICAL(&mux);
    bt.key = 0;
    portEXIT_CRITICAL(&mux);
    return AB_KEY_FAILED;
}

ab_key_result ab_bt_media_poll(void)
{
    int64_t now = now_ms();
    portENTER_CRITICAL(&mux);
    if (!bt.key || !media_ready_locked()) {
        bt.key = 0;
        portEXIT_CRITICAL(&mux);
        return AB_KEY_UNSUPPORTED;
    }
    // Allow a short tap, even on targets that omit the PRESS response.
    // Never sleep on the audio path or resend PRESS on a queue failure.
    int64_t elapsed = now - bt.pressed_at;
    bool wait = elapsed < 50 || (!bt.response && elapsed < 120);
    uint8_t key = bt.key, label = bt.label + 1;
    portEXIT_CRITICAL(&mux);
    if (wait) return AB_KEY_PENDING;
    esp_err_t err = esp_avrc_ct_send_passthrough_cmd(label, key, ESP_AVRC_PT_CMD_STATE_RELEASED);
    if (err != ESP_OK && elapsed < 300) return AB_KEY_PENDING;
    portENTER_CRITICAL(&mux);
    bool cancelled = !bt.key;
    uint8_t response = bt.response;
    bt.key = 0;
    portEXIT_CRITICAL(&mux);
    if (cancelled || response == ESP_AVRC_RSP_NOT_IMPL) return AB_KEY_UNSUPPORTED;
    if (err != ESP_OK || response == ESP_AVRC_RSP_REJECT) return AB_KEY_FAILED;
    return AB_KEY_SENT;
}

void ab_bt_init(void)
{
    // Called once before registering the Bluetooth callbacks. Import stock
    // firmware bonds only on migration. A Just Works key written outside the
    // window must never turn into an approved peer after a power interruption.
    memset(&bt, 0, sizeof(bt));
    // Init CT before esp_a2d_sink_init(). A missing control profile must not
    // prevent the same phone from playing over A2DP.
    if (esp_avrc_ct_init() != ESP_OK || esp_avrc_ct_register_callback(remote_event) != ESP_OK)
        puts("AVRCP unavailable, continuing with audio only");
    bonds b;
    ESP_ERROR_CHECK(nvs_open("direct", NVS_READWRITE, &store));
    size_t size = sizeof(prefs);
    esp_err_t err = nvs_get_blob(store, PREF_KEY, &prefs, &size);
    if (!read_bonds(&b)) {
        memset(&prefs, 0, sizeof(prefs));
        puts("Bluetooth bond list unavailable");
        return;
    }
    if (err == ESP_ERR_NVS_NOT_FOUND) {
        prefs = (preferences){.automatic = true};
        for (int i = 0; i < b.count && i < AB_BT_MAX; ++i)
            memcpy(prefs.devices[prefs.count++].addr, b.addr[i], ESP_BD_ADDR_LEN);
        bt.dirty = !save(&prefs);
    } else if (err != ESP_OK || size != sizeof(prefs) || prefs.count > AB_BT_MAX ||
               prefs.automatic > 1) {
        memset(&prefs, 0, sizeof(prefs));
        puts("Invalid Bluetooth settings, open pairing to register devices");
    } else {
        for (int i = prefs.count-1; i >= 0; --i) {
            device *dev = &prefs.devices[i];
            dev->name[sizeof(dev->name)-1] = 0;
            if (!bonded(&b, dev->addr) || index_of(&prefs, dev->addr) != i) erase(i);
        }
    }
    bt.due = now_ms() + 2000;
}

static void format_id(char id[13], const uint8_t *addr)
{
    static const char digits[] = "0123456789ABCDEF";
    for (unsigned i = 0; i < ESP_BD_ADDR_LEN; ++i) {
        id[2*i] = digits[addr[i] >> 4];
        id[2*i+1] = digits[addr[i] & 15];
    }
    id[12] = 0;
}

unsigned ab_bt_list(ab_bt_entry out[AB_BT_MAX])
{
    portENTER_CRITICAL(&mux);
    unsigned count = prefs.count;
    for (unsigned i = 0; i < count; ++i) {
        const device *dev = &prefs.devices[i];
        format_id(out[i].id, dev->addr);
        memcpy(out[i].name, dev->name, sizeof(out[i].name));
        out[i].connected = bt.state == LINKED && same(dev->addr, bt.peer);
    }
    portEXIT_CRITICAL(&mux);
    for (unsigned i = 0; i < count; ++i) {
        if (out[i].name[0]) continue;
        char suffix[5];
        memcpy(suffix, out[i].id+8, sizeof(suffix));
        snprintf(out[i].name, sizeof(out[i].name), "蓝牙设备 %s", suffix);
    }
    return count;
}

// A remote name is untrusted. Keep only complete UTF-8 characters, even at
// the 63-byte limit. Bluedroid supplies at least 64 bytes for both name fields.
static void update_name(device *dev, const uint8_t *s)
{
    char name[64] = {0};
    unsigned i = 0;
    while (i < sizeof(name)-1 && s[i] >= 0x20 && s[i] != 0x7f) {
        uint8_t c = s[i];
        unsigned n = c < 0x80 ? 1 : c < 0xc2 ? 0 : c < 0xe0 ? 2 :
                     c < 0xf0 ? 3 : c <= 0xf4 ? 4 : 0;
        if (!n || i+n >= sizeof(name)) break;
        if ((c == 0xe0 && s[i+1] < 0xa0) || (c == 0xed && s[i+1] >= 0xa0) ||
            (c == 0xf0 && s[i+1] < 0x90) || (c == 0xf4 && s[i+1] >= 0x90)) break;
        for (unsigned j = 1; j < n; ++j)
            if ((s[i+j] & 0xc0) != 0x80) return;
        memcpy(name+i, s+i, n);
        i += n;
    }
    if (i && strcmp(dev->name, name)) {
        memcpy(dev->name, name, sizeof(name));
        bt.dirty = true;
    }
}

static bool can_pair(const uint8_t *addr)
{
    return pairing && bt.state != LINKED && !same(bt.forgetting, addr) &&
           (prefs.count < AB_BT_MAX || index_of(&prefs, addr) >= 0);
}

void ab_bt_gap(esp_bt_gap_cb_event_t event, esp_bt_gap_cb_param_t *p)
{
    if (event == ESP_BT_GAP_CFM_REQ_EVT) {
        portENTER_CRITICAL(&mux);
        bool allow = can_pair(p->cfm_req.bda);
        portEXIT_CRITICAL(&mux);
        esp_bt_gap_ssp_confirm_reply(p->cfm_req.bda, allow);
    } else if (event == ESP_BT_GAP_AUTH_CMPL_EVT) {
        // Bluedroid confirms Just Works internally, without a CFM_REQ. Consult
        // the approved set, not the stack's newly written key alone.
        uint8_t *addr = p->auth_cmpl.bda;
        bonds b;
        bool valid = read_bonds(&b);
        bool key = valid && bonded(&b, addr);
        portENTER_CRITICAL(&mux);
        int i = index_of(&prefs, addr);
        if (i >= 0 && valid && !key) {
            erase(i); // Bluedroid may have deleted a stale key on auth failure.
        } else if (p->auth_cmpl.stat == ESP_BT_STATUS_SUCCESS) {
            if (i < 0 && key && can_pair(addr)) {
                i = prefs.count++;
                memcpy(prefs.devices[i].addr, addr, ESP_BD_ADDR_LEN);
                bt.dirty = true;
            }
            if (i >= 0) update_name(&prefs.devices[i], p->auth_cmpl.device_name);
            else if (bt.denied_count < AB_BT_MAX)
                memcpy(bt.denied[bt.denied_count++], addr, ESP_BD_ADDR_LEN);
        }
        portEXIT_CRITICAL(&mux);
    } else if (event == ESP_BT_GAP_READ_REMOTE_NAME_EVT &&
               p->read_rmt_name.stat == ESP_BT_STATUS_SUCCESS) {
        portENTER_CRITICAL(&mux);
        int i = index_of(&prefs, p->read_rmt_name.bda);
        if (i >= 0) update_name(&prefs.devices[i], p->read_rmt_name.rmt_name);
        portEXIT_CRITICAL(&mux);
    } else if (event == ESP_BT_GAP_REMOVE_BOND_DEV_COMPLETE_EVT) {
        uint8_t *addr = p->remove_bond_dev_cmpl.bda;
        portENTER_CRITICAL(&mux);
        if (same(addr, bt.forgetting)) {
            memset(bt.forgetting, 0, ESP_BD_ADDR_LEN);
            bt.forget_until = 0;
        }
        int i = index_of(&prefs, addr);
        if (i >= 0 && p->remove_bond_dev_cmpl.status == ESP_BT_STATUS_SUCCESS) erase(i);
        portEXIT_CRITICAL(&mux);
        if (p->remove_bond_dev_cmpl.status != ESP_BT_STATUS_SUCCESS)
            puts("Bluetooth removal failed");
    }
}

static void opening(const uint8_t *addr, bool automatic, int64_t now)
{
    memcpy(bt.peer, addr, ESP_BD_ADDR_LEN);
    bt.state = OPENING;
    bt.auto_open = automatic;
    bt.deadline = now + OPEN_TIMEOUT_MS;
}

bool ab_bt_a2dp(esp_a2d_cb_event_t event, esp_a2d_cb_param_t *p)
{
    int64_t now = now_ms();
    bool accept = false;
    portENTER_CRITICAL(&mux);
    if (event == ESP_A2D_PROF_STATE_EVT) {
        bt.ready = p->a2d_prof_stat.init_state == ESP_A2D_INIT_SUCCESS;
    } else if (event == ESP_A2D_AUDIO_CFG_EVT) {
        // SBC configuration can precede CONNECTED in Bluedroid's OPENING state.
        accept = same(bt.peer, p->audio_cfg.remote_bda) &&
                 (bt.state == LINKED || (bt.state == OPENING &&
                  (index_of(&prefs, bt.peer) >= 0 || can_pair(bt.peer))));
    } else if (event == ESP_A2D_AUDIO_STATE_EVT) {
        accept = bt.state == LINKED && same(bt.peer, p->audio_stat.remote_bda);
    } else if (event == ESP_A2D_CONNECTION_STATE_EVT) {
        uint8_t *addr = p->conn_stat.remote_bda;
        bool current = same(bt.peer, addr);
        if (p->conn_stat.state == ESP_A2D_CONNECTION_STATE_CONNECTING) {
            if (bt.state == IDLE || (bt.state == OPENING && !current))
                opening(addr, false, now);
        } else if (p->conn_stat.state == ESP_A2D_CONNECTION_STATE_CONNECTED &&
                   bt.state != LINKED && bt.state != REJECTED) {
            bool cancelled = current && bt.state == OPENING && bt.auto_open &&
                             (!prefs.automatic || pairing || pair_request);
            bool held = same(addr, bt.ignored) && now < bt.ignore_until && !pairing;
            accept = !cancelled && !held && !same(addr, bt.forgetting) && index_of(&prefs, addr) >= 0;
            memcpy(bt.peer, addr, ESP_BD_ADDR_LEN);
            bt.state = accept ? LINKED : REJECTED;
            bt.deadline = now;
            if (accept) {
                bt.read_name = true;
                bt.attempts = 0;
                bt.manual = false;
            }
        } else if (p->conn_stat.state == ESP_A2D_CONNECTION_STATE_DISCONNECTED &&
                   bt.state != IDLE && current) {
            // A failed outbound attempt also reports a normal disconnection.
            // A stale event for another BDA must never stop the active stream.
            accept = bt.state == LINKED;
            if (accept) {
                bt.manual |= p->conn_stat.disc_rsn == ESP_A2D_DISC_RSN_NORMAL;
                bt.attempts = 0;
            }
            bt.due = now + (bt.attempts == prefs.count ? 8000 : 2000);
            bt.state = IDLE;
            bt.key = 0;
            bt.read_name = false;
        }
    }
    portEXIT_CRITICAL(&mux);
    return accept;
}

bool ab_bt_auto(void)
{
    portENTER_CRITICAL(&mux);
    bool enabled = prefs.automatic;
    portEXIT_CRITICAL(&mux);
    return enabled;
}

static void promote(preferences *list, int i)
{
    device first = list->devices[i];
    memmove(list->devices+1, list->devices, i*sizeof(device));
    list->devices[0] = first;
}

// Commit explicit settings before publishing them. A name or membership change
// from BTC during the commit remains dirty and is saved on the next tick.
static bool set_preference(bool enabled, const uint8_t *first)
{
    portENTER_CRITICAL(&mux);
    preferences record = prefs;
    bool ready = bt.ready;
    portEXIT_CRITICAL(&mux);
    if (!ready) return false;
    bool changed = record.automatic != enabled;
    if (first) {
        int i = index_of(&record, first);
        if (i < 0) return false;
        changed |= i > 0;
        promote(&record, i);
    }
    record.automatic = enabled;
    if (changed && !save(&record)) return false;
    int64_t now = now_ms();
    portENTER_CRITICAL(&mux);
    bool ok = true;
    if (first) {
        int i = index_of(&prefs, first);
        if (i > 0) {
            promote(&prefs, i);
            bt.attempts = 0;
        } else ok = i == 0;
    } else if (prefs.automatic != enabled) {
        prefs.automatic = enabled;
        bt.manual = false;
        bt.attempts = 0;
        bt.due = now + 2000;
    }
    portEXIT_CRITICAL(&mux);
    return ok;
}

bool ab_bt_set_auto(bool enabled) { return set_preference(enabled, NULL); }

static bool request_connection(esp_bd_addr_t addr)
{
    if (esp_a2d_sink_connect(addr) == ESP_OK) return true;
    portENTER_CRITICAL(&mux);
    if (bt.state == OPENING && same(addr, bt.peer)) bt.state = IDLE;
    portEXIT_CRITICAL(&mux);
    return false;
}

bool ab_bt_command(const char *action, const char *id)
{
    if (!action || !id || strlen(id) != 12) return false;
    bool connect = !strcmp(action, "connect"), disconnect = !strcmp(action, "disconnect");
    bool forget = !strcmp(action, "forget"), prefer = !strcmp(action, "prefer");
    int64_t now = now_ms();
    esp_bd_addr_t addr = {0};
    bool valid = false;
    portENTER_CRITICAL(&mux);
    for (unsigned i = 0; bt.ready && i < prefs.count; ++i) {
        char key[13];
        format_id(key, prefs.devices[i].addr);
        if (strcmp(id, key)) continue;
        memcpy(addr, prefs.devices[i].addr, ESP_BD_ADDR_LEN);
        if (same(addr, bt.forgetting)) break;
        if (connect && bt.state == IDLE) {
            opening(addr, false, now);
            bt.ignore_until = 0;
            valid = true;
        } else if (disconnect && bt.state == LINKED && same(addr, bt.peer)) {
            memcpy(bt.ignored, addr, ESP_BD_ADDR_LEN);
            bt.ignore_until = now + 10000;
            bt.manual = true;
            valid = true;
        } else if (forget && !bt.forget_until) {
            // RemoveDevice tears down the matching ACL before deleting the key.
            memcpy(bt.forgetting, addr, ESP_BD_ADDR_LEN);
            bt.forget_until = now + OPEN_TIMEOUT_MS;
            if (bt.state != IDLE && same(bt.peer, addr)) bt.manual = true;
            valid = true;
        } else valid = prefer;
        break;
    }
    portEXIT_CRITICAL(&mux);
    if (!valid) return false;
    if (prefer) return set_preference(ab_bt_auto(), addr);
    if (connect) return request_connection(addr);
    esp_err_t err = forget ? esp_bt_gap_remove_bond_device(addr) : esp_a2d_sink_disconnect(addr);
    if (err == ESP_OK) return true;
    portENTER_CRITICAL(&mux);
    if (forget) {
        memset(bt.forgetting, 0, ESP_BD_ADDR_LEN);
        bt.forget_until = 0;
    }
    if (bt.state == LINKED && same(addr, bt.peer)) {
        bt.manual = false;
        bt.ignore_until = 0;
    }
    portEXIT_CRITICAL(&mux);
    return false;
}

void ab_bt_tick(int64_t now)
{
    enum { NONE_PENDING, REMOVE, CLOSE, NAME, CONNECT, VERIFY } job = NONE_PENDING;
    esp_bd_addr_t addr;
    preferences record;
    portENTER_CRITICAL(&mux);
    bool persist = bt.dirty && now >= bt.save_after;
    if (persist) {
        bt.dirty = false;
        record = prefs;
    }
    if (bt.state == OPENING && now >= bt.deadline) bt.state = IDLE;
    if (bt.denied_count) {
        memcpy(addr, bt.denied[--bt.denied_count], ESP_BD_ADDR_LEN);
        if (index_of(&prefs, addr) < 0) job = REMOVE;
    } else if (bt.state == REJECTED && now >= bt.deadline) {
        memcpy(addr, bt.peer, ESP_BD_ADDR_LEN);
        job = CLOSE;
        bt.deadline = now + 2000;
    } else if (bt.state == LINKED && bt.read_name) {
        memcpy(addr, bt.peer, ESP_BD_ADDR_LEN);
        job = NAME;
        bt.read_name = false;
    } else if (bt.forget_until && now >= bt.forget_until) {
        memcpy(addr, bt.forgetting, ESP_BD_ADDR_LEN);
        job = VERIFY;
    } else if (bt.ready && bt.state == IDLE && prefs.automatic && !bt.manual &&
               !pairing && !pair_request && !connected && !playing && !active &&
               !testing && !bt.forget_until && now >= bt.due && bt.attempts < 2u*prefs.count) {
        // Two ordered passes per boot or link loss, with a longer gap between them.
        memcpy(addr, prefs.devices[bt.attempts++ % prefs.count].addr, ESP_BD_ADDR_LEN);
        bt.due = now + (bt.attempts == prefs.count ? 8000 : 2000);
        opening(addr, true, now);
        job = CONNECT;
    }
    portEXIT_CRITICAL(&mux);
    if (job == REMOVE) esp_bt_gap_remove_bond_device(addr);
    if (job == CLOSE) esp_a2d_sink_disconnect(addr);
    if (job == NAME) esp_bt_gap_read_remote_name(addr);
    if (job == CONNECT) request_connection(addr);
    if (job == VERIFY) {
        // If a completion event was lost, don't permanently block other removals.
        bonds b;
        bool gone = read_bonds(&b) && !bonded(&b, addr);
        portENTER_CRITICAL(&mux);
        if (same(addr, bt.forgetting)) {
            int i = index_of(&prefs, addr);
            if (gone && i >= 0) erase(i);
            memset(bt.forgetting, 0, ESP_BD_ADDR_LEN);
            bt.forget_until = 0;
        }
        portEXIT_CRITICAL(&mux);
    }
    if (persist && !save(&record)) {
        portENTER_CRITICAL(&mux);
        bt.dirty = true;
        bt.save_after = now + 5000;
        portEXIT_CRITICAL(&mux);
        puts("Bluetooth settings save failed, will retry");
    }
}
#endif
