#include "direct.h"
#ifdef AIRBRIDGE_TUYA
#include "bridge.h"
#include "bt_devices.h"
#endif
#include "buffer.h"
#include "controls.h"
#include "status_led.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "driver/gpio.h"
#include "esp_event.h"
#include "esp_gap_bt_api.h"
#include "esp_heap_caps.h"
#include "esp_netif.h"
#include "esp_psram.h"
#include "settings.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "mdns.h"
#include "nvs_flash.h"

#if !CONFIG_IDF_TARGET_ESP32
#error "This firmware requires an original ESP32 with PSRAM."
#endif
atomic_bool online, connected, playing, pairing, active, pair_request, blocked;
atomic_int testing;
atomic_uint revision, drops, underflows;
atomic_uint failures;
atomic_int wifi_rssi;
atomic_int last_result;
bool setup_mode;
static nvs_handle_t store;
static char hostname[32];
static atomic_uint ipv4;
atomic_bool sending, previewing;
atomic_uint input_level, output_level;
static atomic_uint out_peak;

typedef struct { enum preview_kind demo; unsigned generation; size_t offset; } playback;
extern const uint8_t preview_start[] asm("_binary_tone_raw_start");
extern const uint8_t preview_end[] asm("_binary_tone_raw_end");
extern const uint8_t cues_start[] asm("_binary_channels_raw_start");
extern const uint8_t cues_end[] asm("_binary_channels_raw_end");

#ifndef AIRBRIDGE_TUYA
bool set_wifi(const char *ssid, const char *password)
{
    return setup_mode && save_network(store, ssid, password);
}

#endif
static void event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *e = data;
#ifdef AIRBRIDGE_TUYA
        puts("Wi-Fi link ready");
#else
        printf("Open http://" IPSTR " or http://%s.local\n", IP2STR(&e->ip_info.ip), hostname);
#endif
        ipv4 = e->ip_info.ip.addr;
        online = true;
        wifi_phy_mode_t phy;
        wifi_ap_record_t ap;
        if (esp_wifi_sta_get_negotiated_phymode(&phy) == ESP_OK &&
            esp_wifi_sta_get_ap_info(&ap) == ESP_OK)
            printf("Link channel=%u mode=%s RSSI=%d dBm\n", ap.primary,
                   phy == WIFI_PHY_MODE_HT20 ? "HT20" : phy == WIFI_PHY_MODE_HT40 ? "HT40" :
                   phy == WIFI_PHY_MODE_11G ? "11g" : "other", ap.rssi);
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        printf("Wi-Fi disconnected, reason=%u\n", ((wifi_event_sta_disconnected_t *)data)->reason);
        online = false;
        revision++;
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_CONNECTED) {
        // Some receivers answer mDNS on IPv6. The audio transport still uses IPv4.
        ESP_ERROR_CHECK_WITHOUT_ABORT(esp_netif_create_ip6_linklocal(arg));
    }
}

static void network_init(void)
{
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
#ifdef AIRBRIDGE_TUYA
    esp_netif_t *sta = esp_netif_create_default_wifi_sta();
    if (!sta) abort();
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_STA_CONNECTED, event, sta));
#else
    network cfg = {0};
    setup_mode = !load_network(store, &cfg);
    if (setup_mode) esp_netif_create_default_wifi_ap();
    else {
        esp_netif_t *sta = esp_netif_create_default_wifi_sta();
        ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_STA_CONNECTED, event, sta));
    }
#endif
    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&init));
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_STA_DISCONNECTED, event, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, event, NULL));
    uint8_t mac[6];
    ESP_ERROR_CHECK(esp_wifi_get_mac(WIFI_IF_STA, mac));
    snprintf(hostname, sizeof(hostname), "airbridge-%02x%02x", mac[4], mac[5]);
    // Enable the radio before generating the per-device setup secret.
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    if (!setup_mode) {
        // 1 or 2 Mbit/s DSSS fallback cannot carry 1.41 Mbit/s of stereo
        // payload plus Wi-Fi overhead while the radio also receives A2DP.
        ESP_ERROR_CHECK_WITHOUT_ABORT(esp_wifi_config_11b_rate(WIFI_IF_STA, true));
        ESP_ERROR_CHECK_WITHOUT_ABORT(esp_wifi_set_bandwidth(WIFI_IF_STA, WIFI_BW20));
    }
    ESP_ERROR_CHECK(esp_wifi_start());
    // Reduce the wait for receiver timing replies and retransmission requests.
    // Bluetooth and Wi-Fi still share the radio through the coexistence driver.
    if (!setup_mode) ESP_ERROR_CHECK_WITHOUT_ABORT(esp_wifi_set_ps(WIFI_PS_NONE));
#ifdef AIRBRIDGE_TUYA
    ab_cloud_init();
    if (!setup_mode) {
        ESP_ERROR_CHECK(mdns_init());
        ESP_ERROR_CHECK(mdns_hostname_set(hostname));
    }
#else
    bool new_code;
    ESP_ERROR_CHECK(load_identity(store, &new_code));
    printf("AirBridge %s\nDevice UUID: %s\n", hostname, device.uuid);
    if (setup_mode || new_code) printf("Web code: %s\n", device.web_code);
    wifi_config_t w = {0};
    if (setup_mode) {
        printf("Setup key: %s\n", device.ap_password);
        ESP_ERROR_CHECK(esp_wifi_stop());
        ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));
        strcpy((char *)w.ap.ssid, hostname);
        strcpy((char *)w.ap.password, device.ap_password);
        w.ap.authmode = WIFI_AUTH_WPA2_PSK;
        w.ap.max_connection = 1;
        ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &w));
        ESP_ERROR_CHECK(esp_wifi_start());
        puts("Join the setup AP and open http://192.168.4.1");
    } else {
        memcpy(w.sta.ssid, cfg.ssid, sizeof(cfg.ssid));
        memcpy(w.sta.password, cfg.pass, sizeof(cfg.pass));
        // Prefer the strongest matching access point in multi-AP homes.
        w.sta.scan_method = WIFI_ALL_CHANNEL_SCAN;
        w.sta.sort_method = WIFI_CONNECT_AP_BY_SIGNAL;
        w.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;
        ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &w));
        ESP_ERROR_CHECK(mdns_init());
        ESP_ERROR_CHECK(mdns_hostname_set(hostname));
        ESP_ERROR_CHECK(mdns_service_add("AirBridge", "_http", "_tcp", 80, NULL, 0));
    }
#endif
}

bool request_demo(enum preview_kind kind)
{
    destination dest;
    if (!load_destination(store, &dest) || !online || active || playing || testing) return false;
    blocked = false;
    int empty = NONE_QUEUED;
    return atomic_compare_exchange_strong(&testing, &empty, kind);
}

static bool cancelled(void *ctx)
{
    playback *p = ctx;
    return p->generation != revision || !online || blocked || (p->demo ? playing : !connected);
}

static bool read_audio(void *ctx, int16_t *out)
{
    playback *p = ctx;
    if (!sending) {
        sending = true;
        last_result = 0;
    }
    if (!p->demo) {
        if (!source_read(out)) return false;
        unsigned peak = pcm_peak((const uint8_t *)out, FRAMES * 4);
        if (peak > out_peak) out_peak = peak;
        return true;
    }
    if (p->demo == CHANNELS) {
        if (p->offset >= 6*RATE || cues_end - cues_start != 4*RATE) return false;
        // Two one-second, mono 44.1 kHz clips. Announce L, R, L, R, with
        // silence on the opposite side and in the gaps between announcements.
        memset(out, 0, FRAMES*4);
        for (unsigned i = 0; i < FRAMES; ++i) {
            unsigned frame = p->offset + i;
            if (frame < RATE) continue;
            unsigned cue = (frame - RATE) / (RATE * 6 / 5);
            unsigned pos = (frame - RATE) % (RATE * 6 / 5);
            unsigned ch = cue & 1u;
            if (cue < 4 && pos < RATE)
                memcpy(out + i*2 + ch, cues_start + 2*(ch*RATE + pos), 2);
        }
        p->offset += FRAMES;
        return true;
    }
#ifdef AIRBRIDGE_TUYA
    return false;
#else
    size_t size = preview_end - preview_start;
    if (p->offset >= size) return false;
    size_t bytes = size - p->offset;
    if (bytes > FRAMES*4) bytes = FRAMES*4;
    memset(out, 0, FRAMES*4);
    memcpy(out, preview_start+p->offset, bytes);
    p->offset += bytes;
    return true;
#endif
}

static void sender(void *unused)
{
    unsigned attempted = UINT32_MAX;
    unsigned retries = 0;
    int64_t retry_at = 0;
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(50));
        if (!online || blocked) continue;
        playback p = {.generation = revision, .demo = atomic_exchange(&testing, NONE_QUEUED)};
        if (!p.demo && (!playing || !source_rate())) continue;
        if (!p.demo && attempted == p.generation) {
            if (!retry_at || esp_timer_get_time() < retry_at) continue;
        } else retries = 0;
        retry_at = 0;
        attempted = p.generation;
        previewing = p.demo;
        active = true;
        destination dest;
        speaker_t speakers[2];
        if (p.demo || retries) source_reset();
        else source_begin();
        int rc = load_destination(store, &dest)
            ? lookup(dest.left.id, dest.right.id, speakers) : -5;
        int64_t started = esp_timer_get_time();
        if (!rc && !cancelled(&p)) {
            pcm_input input = {read_audio, cancelled, &p};
            printf("Selected %.12s at %s:%u\n", dest.left.id, speakers[0].ip, speakers[0].port);
            if (dest.right.id[0]) {
                printf("Right %.12s at %s:%u\n", dest.right.id, speakers[1].ip, speakers[1].port);
                rc = raop_send_pair(speakers[0].ip, speakers[0].port,
                                    speakers[1].ip, speakers[1].port, input);
            } else rc = raop_send(speakers[0].ip, speakers[0].port, input);
        }
        last_result = rc;
        active = false;
        sending = false;
        previewing = false;
        if (rc && rc != -2) ++failures;
        printf("Session result %d, dropped=%u, underruns=%u, RTP=%u busy=%u lost=%u errno=%d\n",
               rc, (unsigned)drops, (unsigned)underflows, (unsigned)transport.sent,
               (unsigned)transport.busy, (unsigned)transport.lost, (int)transport.last_errno);
        // A transient discovery/network error must not mute a continuous BT stream.
        // Never replay a preview, retry a refusal, or switch to a different target.
        if (!p.demo && playing && !cancelled(&p) && (rc == -1 || rc == -3 || rc == -6)) {
            if (esp_timer_get_time() - started > 30000000) retries = 0;
            // Back off rather than abandoning a still-playing phone forever.
            // Keep discovery retries finite if the saved speaker is absent.
            if (rc != -6 || retries < 3) {
                unsigned seconds = retries < 4 ? 1u << retries : 15u;
                if (retries < 4) retries++;
                retry_at = esp_timer_get_time() + seconds * 1000000;
                printf("RAOP retry in %u s\n", seconds);
            }
        }
    }
}

void app_main(void)
{
    printf("AirBridge boot: PSRAM %u KiB\n", (unsigned)(esp_psram_get_size()/1024));
    ESP_ERROR_CHECK(nvs_flash_init());
    ESP_ERROR_CHECK(nvs_open("direct", NVS_READWRITE, &store));
    network_init();
#ifdef AIRBRIDGE_TUYA
    panel_start();
#endif
    if (!setup_mode) {
        source_init();
        if (xTaskCreate(sender, "raop", 12288, NULL, 6, NULL) != pdPASS) abort();
        pair_request = esp_bt_gap_get_bond_device_num() == 0;
    }
#ifdef AIRBRIDGE_TUYA
    if (!setup_mode) ab_dp_init(store);
    ab_cloud_start();
#else
    panel_start();
#endif
    gpio_config_t buttons = {
        .pin_bit_mask = (1ULL<<GPIO_NUM_0) | (1ULL<<GPIO_NUM_26),
        .mode = GPIO_MODE_INPUT, .pull_up_en = GPIO_PULLUP_ENABLE
    };
    ESP_ERROR_CHECK(gpio_config(&buttons));
    oled_start();
    printf("Ready: internal heap %u, largest block %u, free PSRAM %u\n",
           (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
           (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
           (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
    key_state boot = {0};
    if (setup_mode) {
#ifdef AIRBRIDGE_TUYA
        oled_show(&(screen_info){.setup=true,.name=ab_cloud_setup_name()});
        for (;;) {
            int64_t now=esp_timer_get_time()/1000;
            if (key_update(&boot,!gpio_get_level(GPIO_NUM_0),now)==RECONFIGURE) ab_cloud_reset();
            ab_cloud_tick(now);
            status_light(status_color(true,false,false,false,false));
            vTaskDelay(pdMS_TO_TICKS(100));
        }
#else
        oled_show(&(screen_info){.setup=true,.name=hostname,.key=device.ap_password,.code=device.web_code});
        int64_t flash_until = 0;
        for (;;) {
            int64_t now = esp_timer_get_time()/1000;
            if (key_update(&boot, !gpio_get_level(GPIO_NUM_0), now) == TAP) {
                puts("IO0 OK: finish Wi-Fi setup before Bluetooth pairing");
                flash_until = now + 350;
            }
            status_light(now < flash_until ? 0x101010 : status_color(true,false,false,false,false));
            vTaskDelay(pdMS_TO_TICKS(20));
        }
#endif
    }
    int mode = -1;
    key_state key = {0};
    int64_t until = 0, refresh = 0, sample_at = 0, signal_at = 0;
#ifndef AIRBRIDGE_TUYA
    int64_t retry = 0;
#endif
    unsigned prev_frames = 0;
    for (;;) {
        int64_t now = esp_timer_get_time()/1000;
        if (now >= signal_at) {
            int signal;
            wifi_rssi = online && esp_wifi_sta_get_rssi(&signal) == ESP_OK ? signal : 0;
            signal_at = now + 3000;
        }
        if (now >= sample_at) {
            sample_at = now + 1000;
            input_level = source_take_peak();
            output_level = atomic_exchange(&out_peak, 0);
            unsigned frames = source_frames();
            if (playing || frames != prev_frames)
                printf("PCM +%u frames, peaks in=%u out=%u, queue=%u ms, drops=%u, gaps=%u\n",
                    frames-prev_frames, (unsigned)input_level, (unsigned)output_level,
                    source_buffer_ms(), (unsigned)drops, (unsigned)underflows);
            if (active)
                printf("RTP sent=%u busy=%u lost=%u requested=%u resent=%u late=%ums RSSI=%d err=%d minheap=%u\n",
                    (unsigned)transport.sent, (unsigned)transport.busy, (unsigned)transport.lost,
                    (unsigned)transport.requested, (unsigned)transport.resent, (unsigned)transport.late_ms,
                    (int)wifi_rssi, (int)transport.last_errno,
                    (unsigned)heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT));
            prev_frames = frames;
        }
#ifdef AIRBRIDGE_TUYA
        ab_cloud_tick(now);
#else
        if (!online && now >= retry) {
            esp_wifi_connect();
            retry = now + 7000;
        }
#endif
        bool pressed = !gpio_get_level(GPIO_NUM_26);
        bool onboard = !gpio_get_level(GPIO_NUM_0);
        enum key_event evt = key_update(&key, pressed, now);
        enum key_event io = boot_update(&boot, onboard, now);
        if (evt == RECONFIGURE || io == RECONFIGURE) {
#ifdef AIRBRIDGE_TUYA
            ab_cloud_reset();
#else
            puts("Button: entering Wi-Fi setup");
            ESP_ERROR_CHECK(nvs_set_u8(store, "setup", 1));
            ESP_ERROR_CHECK(nvs_commit(store));
            esp_restart();
#endif
        }
#ifdef AIRBRIDGE_TUYA
        if (io == DOUBLE_TAP) request_demo(CHANNELS);
#else
        if (io == DOUBLE_TAP)
            puts(request_demo(TEST_TONE) ? "IO0: demo requested" : "IO0: demo unavailable, check target and playback");
#endif
        if ((evt == TAP || io == TAP) && !connected) pair_request = true;
        if (atomic_exchange(&pair_request, false)) {
            puts("AirBridge Bluetooth pairing window: 120 s");
            until = now + 120000;
        }
        if (connected) until = 0;
        pairing = now < until;
        int next = connected ? 0 : (pairing ? 2 : 1);
        if (next != mode) {
            ESP_ERROR_CHECK(esp_bt_gap_set_scan_mode(next ? ESP_BT_CONNECTABLE : ESP_BT_NON_CONNECTABLE,
                next == 2 ? ESP_BT_GENERAL_DISCOVERABLE : ESP_BT_NON_DISCOVERABLE));
            mode = next;
        }
#ifdef AIRBRIDGE_TUYA
        ab_bt_tick(now);
        ab_dp_tick(now, pairing ? (unsigned)((until-now+999)/1000) : 0);
#endif
        if (now >= refresh || evt != NONE || io != NONE) {
            char ip[16];
            destination dest;
            load_destination(store, &dest);
            esp_ip4_addr_t addr = {.addr = ipv4};
            snprintf(ip,sizeof(ip),IPSTR,IP2STR(&addr));
            status_light(status_color(false,online,pairing,connected,sending));
            oled_show(&(screen_info){
                .name=hostname, .ip=ip, .id=dest.left.id,
                .speaker=dest.right.id[0] ? "双音箱" : dest.left.name, .online=online,
                .paired=connected, .live=active, .sending=sending, .blocked=blocked,
                .pairing_s=now<until ? (until-now+999)/1000 : 0,
                .held_ms=key.stable && pressed ? now-key.start :
                         boot.stable && onboard ? now-boot.start : 0,
                .rate=playing ? source_rate() : 0, .result=last_result
            });
            refresh=now+((key.stable || boot.stable)?100:500);
        }
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}
