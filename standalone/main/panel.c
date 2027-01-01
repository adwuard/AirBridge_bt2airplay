#include "direct.h"
#include "buffer.h"
#include "settings.h"
#include "esp_timer.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include "esp_http_server.h"
#include "esp_system.h"
#include "mdns.h"
#include "nvs.h"
#include "lwip/inet.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

#define LIMIT 12
#ifdef AIRBRIDGE_TUYA
#include "bridge.h"
_Static_assert(AB_SPEAKERS==LIMIT, "Match discovery buffer");
#else
static speaker_t choices[LIMIT];
static int count;
static nvs_handle_t storage;
#endif
static SemaphoreHandle_t scan_lock;
extern const char page[] asm("_binary_index_html_start");

// The RAOP "cn" TXT field is a comma-separated list. Match the entire
// ALAC token and respect the record length even on a malformed reply.
static bool offers_alac(const mdns_result_t *record)
{
    if (!record->txt || !record->txt_value_len) return false;
    for (size_t i = 0; i < record->txt_count; i++) {
        const mdns_txt_item_t *txt = &record->txt[i];
        if (!txt->key || !txt->value || strcasecmp(txt->key, "cn") != 0) continue;
        size_t len = record->txt_value_len[i];
        for (size_t j = 0; j < len; j++) {
            if (txt->value[j] == '1' && (!j || txt->value[j-1] == ',') &&
                (j+1 == len || txt->value[j+1] == ',')) return true;
        }
    }
    return false;
}

static int discover(speaker_t *out)
{
    if (!online || xSemaphoreTake(scan_lock, pdMS_TO_TICKS(3500)) != pdTRUE) return 0;
    mdns_result_t *answers = NULL;
    int n = 0;
    mdns_query_ptr("_raop", "_tcp", 2200, LIMIT, &answers);
    for (mdns_result_t *r = answers; r && n < LIMIT; r = r->next) {
        const char *name = r->instance_name;
        if (!name || strlen(name) < 14 || name[12] != '@' || !r->port) continue;
        bool valid = true;
        for (int i = 0; i < 12; ++i) if (!isxdigit((unsigned char)name[i])) valid = false;
        if (!valid) continue;
        esp_ip4_addr_t ip = {0};
        for (mdns_ip_addr_t *a = r->addr; a; a = a->next) {
            if (a->addr.type == ESP_IPADDR_TYPE_V4) { ip = a->addr.u_addr.ip4; break; }
        }
        if (!ip.addr && r->hostname) mdns_query_a(r->hostname, 600, &ip);
        unsigned head = ntohl(ip.addr) >> 24;
        if (!head || head == 127 || head >= 224) continue;
        speaker_t s = {.port = r->port, .alac = offers_alac(r)};
        for (int i = 0; i < 12; i++) s.id[i] = toupper((unsigned char)name[i]);
        snprintf(s.ip, sizeof(s.ip), IPSTR, IP2STR(&ip));
        snprintf(s.name, sizeof(s.name), "%.70s", name+13);
        for (char *c = s.name; *c; ++c) if ((unsigned char)*c < 32) *c = ' ';
        bool duplicate = false;
        for (int i = 0; i < n; i++) {
            if (!strcmp(out[i].id,s.id) && !strcmp(out[i].ip,s.ip) && out[i].port == s.port)
                duplicate = true;
        }
        if (!duplicate) out[n++] = s;
    }
    if (answers) mdns_query_results_free(answers);
    xSemaphoreGive(scan_lock);
    return n;
}

static const speaker_t *unique(const speaker_t *items, int n, const char *id)
{
    const speaker_t *match = NULL;
    for (int i = 0; i < n; ++i) {
        if (strcmp(items[i].id, id)) continue;
        if (match) return NULL;
        match = items+i;
    }
    return match;
}

int lookup(const char *left, const char *right, speaker_t targets[2])
{
    if (!left[0]) return -5;
    speaker_t items[LIMIT];
    int n = discover(items);
    const speaker_t *a = unique(items, n, left);
    if (!a) return -6;
    targets[0] = *a;
    if (*right) {
        const speaker_t *b = unique(items, n, right);
        if (!b || !strcmp(a->ip, b->ip)) return -6;
        targets[1] = *b;
    }
    return 0;
}

#ifdef AIRBRIDGE_TUYA
int ab_scan(speaker_t out[AB_SPEAKERS])
{
    return discover(out);
}

void panel_start(void)
{
    // mDNS only. No HTTP server or setup AP in the Tuya image.
    scan_lock = xSemaphoreCreateMutex();
    if (!scan_lock) abort();
}
#else
static void copy_target(saved_speaker *out, const speaker_t *s)
{
    memcpy(out->id, s->id, sizeof(out->id));
    memcpy(out->name, s->name, sizeof(out->name));
}

static esp_err_t index_page(httpd_req_t *r)
{
    httpd_resp_set_type(r, "text/html; charset=utf-8");
    httpd_resp_set_hdr(r, "Cache-Control", "no-store");
    httpd_resp_set_hdr(r, "X-Frame-Options", "DENY");
    return httpd_resp_sendstr(r, page);
}

static esp_err_t reject(httpd_req_t *r, const char *msg)
{
    httpd_resp_set_status(r, "400 Bad Request");
    return httpd_resp_sendstr(r, msg);
}

static esp_err_t api(httpd_req_t *r)
{
    static login_guard guard;
    char key[sizeof(device.web_code)] = {0}, cmd[144];
    httpd_resp_set_type(r, "text/plain; charset=utf-8");
    httpd_resp_set_hdr(r, "Cache-Control", "no-store");
    // Truncated headers must never authenticate by their first four bytes.
    if (httpd_req_get_hdr_value_len(r, "X-AirBridge") != sizeof(key)-1 ||
        httpd_req_get_hdr_value_str(r, "X-AirBridge", key, sizeof(key)) != ESP_OK)
        key[0] = 0;
    enum login_result login = check_code(&guard, key, esp_timer_get_time()/1000);
    if (login == LOGIN_WAIT) {
        httpd_resp_set_status(r, "429 Too Many Requests");
        return httpd_resp_sendstr(r, "输入错误次数过多，请稍等 30 秒再试");
    }
    if (login != LOGIN_OK) {
        httpd_resp_set_status(r, "403 Forbidden");
        return httpd_resp_sendstr(r, "管理码错误，请重新输入 4 位数字和字母");
    }
    if (!r->content_len || r->content_len >= sizeof(cmd)) return reject(r, "参数长度错误");
    size_t offset = 0;
    while (offset < r->content_len) {
        int got = httpd_req_recv(r, cmd+offset, r->content_len-offset);
        if (got <= 0) return ESP_FAIL;
        offset += got;
    }
    cmd[offset] = 0;
    if (strlen(cmd) != offset) return reject(r, "参数错误");
    if (!strcmp(cmd, "status")) {
        char status[512], room[180];
        destination dest;
        load_destination(storage, &dest);
        bool dual = dest.right.id[0] != 0;
        if (dual)
            snprintf(room, sizeof(room), "左 %s · 右 %s", dest.left.name, dest.right.name);
        else snprintf(room, sizeof(room), "%s", dest.left.name);
        snprintf(status, sizeof(status), "%d %d %d %d %d %d %d %u %u %u %s %u %u %d %u %u %u %d %s "
                 "rt=%u,%u,%u,%u,%u,%u,%d,%d,%u stereo=%s %s",
                 setup_mode, (int)online, (int)pairing, (int)connected, (int)playing, (int)active,
                 (int)last_result, (unsigned)source_rate(), (unsigned)drops, (unsigned)underflows,
                 dest.left.id, active ? source_buffer_ms() : 0, source_target_ms(), (int)sending, source_frames(),
                 (unsigned)input_level, (unsigned)output_level, (int)previewing, device.uuid,
                 (unsigned)transport.sent, (unsigned)transport.busy, (unsigned)transport.lost,
                 (unsigned)transport.requested, (unsigned)transport.resent, (unsigned)transport.late_ms,
                 (int)wifi_rssi, (int)transport.last_errno, (unsigned)failures,
                 dual ? dest.right.id : "0", room);
        return httpd_resp_sendstr(r, status);
    }
    if (setup_mode && !strncmp(cmd, "wifi\n", 5)) {
        char *pw = strchr(cmd+5, '\n');
        if (!pw) return reject(r, "需要 Wi-Fi 名称和密码");
        *pw++ = 0;
        if (!set_wifi(cmd+5, pw)) return reject(r, "请检查名称和密码长度");
        httpd_resp_sendstr(r, "已保存，即将重启。请回到家庭 Wi-Fi。");
        vTaskDelay(pdMS_TO_TICKS(600));
        esp_restart();
    }
    if (setup_mode) return reject(r, "请先配网");
    if (!strcmp(cmd, "stop")) {
        blocked = true;
        testing = NONE_QUEUED;
        revision++;
        return httpd_resp_sendstr(r, "已停止，手机暂停后再播放可恢复");
    }
    if (!strcmp(cmd, "pair") && !connected) {
        pair_request = true;
        return httpd_resp_sendstr(r, "请在手机蓝牙中选择 AirBridge");
    }
    if (active || testing || playing) return reject(r, "请先暂停手机播放并等待会话结束");
    if (!strcmp(cmd, "scan")) {
        count = discover(choices);
        for (int i = 0; i < count; i++) {
            char line[150];
            speaker_t *s = &choices[i];
            snprintf(line, sizeof(line), "%.12s\t%.15s\t%.79s\n", s->id, s->ip, s->name);
            if (httpd_resp_sendstr_chunk(r, line) != ESP_OK) return ESP_FAIL;
        }
        return httpd_resp_sendstr_chunk(r, NULL);
    }
    if (!strcmp(cmd, "swap")) {
        destination dest;
        if (!load_destination(storage, &dest) || !dest.right.id[0])
            return reject(r, "请先保存双音箱");
        saved_speaker tmp = dest.left;
        dest.left = dest.right;
        dest.right = tmp;
        if (!save_destination(storage, &dest)) return reject(r, "未能互换左右");
        return httpd_resp_sendstr(r, "已互换左右并保存");
    }
    bool dual = !strncmp(cmd, "stereo\n", 7);
    if (dual || !strncmp(cmd, "pick\n", 5)) {
        char *left = cmd + (dual ? 7 : 5);
        char *right = dual ? strchr(left, '\n') : NULL;
        if (dual && !right) return reject(r, "请选择左右音箱");
        if (right) *right++ = 0;
        const speaker_t *a = unique(choices, count, left);
        const speaker_t *b = right ? unique(choices, count, right) : NULL;
        if (!a || (dual && !b)) return reject(r, "目标不唯一，请重新扫描");
        if (b && !strcmp(a->ip, b->ip)) return reject(r, "左右必须选择两台不同的音箱");
        destination dest = {0};
        copy_target(&dest.left, a);
        if (b) copy_target(&dest.right, b);
        if (!save_destination(storage, &dest)) return reject(r, "未能保存目标");
        return httpd_resp_sendstr(r, "已保存目标，尚未播放");
    }
    if (!strcmp(cmd, "channels") && request_demo(CHANNELS))
        return httpd_resp_sendstr(r, "正在连接，接下来依次提示左、右、左、右");
    if (!strcmp(cmd, "demo") && request_demo(TEST_TONE)) {
        return httpd_resp_sendstr(r, "正在连接已选音箱，请留意 6 秒测试音");
    }
    return reject(r, "请先选择音箱，或检查蓝牙状态");
}

void panel_start(void)
{
    ESP_ERROR_CHECK(nvs_open("direct", NVS_READWRITE, &storage));
    scan_lock = xSemaphoreCreateMutex();
    if (!scan_lock) abort();
    httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
    cfg.stack_size = 8192;
    cfg.max_open_sockets = 3;
    cfg.lru_purge_enable = true;
    httpd_handle_t server;
    ESP_ERROR_CHECK(httpd_start(&server, &cfg));
    httpd_uri_t root = {.uri="/", .method=HTTP_GET, .handler=index_page};
    httpd_uri_t control = {.uri="/api", .method=HTTP_POST, .handler=api};
    ESP_ERROR_CHECK(httpd_register_uri_handler(server, &root));
    ESP_ERROR_CHECK(httpd_register_uri_handler(server, &control));
}
#endif
