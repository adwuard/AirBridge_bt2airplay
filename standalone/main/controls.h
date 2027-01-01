#pragma once
#include "qos.h"

enum key_event { NONE, TAP, DOUBLE_TAP, CONFIRM, BACK, EXTENDED };
enum { HOLD_MS=800, BACK_MS=2400, ARM_MS=8000, DOUBLE_MS=320 };
typedef struct {
    bool raw, stable, immediate, wait_release;
    int64_t changed, start, tap_deadline;
} key_state;
enum ui_page { NOW_PLAYING, QUALITY, NETWORK, DEVICES, MENU, PAGE_COUNT };
enum ui_view { OVERVIEW, DETAIL, LIST, VERIFY, DELAY_HISTOGRAM };
enum ui_action { UI_NONE, UI_PAIR, UI_TEST, UI_REBOOT, UI_RESET };
enum ui_notice { QUIET, BUSY, NO_TARGET, OPEN_PAIRING, UNPLUG_PHONE };
typedef struct {
    enum ui_page page;
    enum ui_view view;
    unsigned item;
    bool accept;
    int64_t verify_until, notice_until;
    enum ui_notice notice;
} ui_state;
typedef struct {
    bool setup, online, paired, live, sending, blocked, dual;
    unsigned pairing_s, held_ms, rate, channel, level, target_ms, phones;
    int result, rssi;
    int64_t now;
    const char *name, *key, *code, *ip, *speaker, *id, *right, *phone, *version;
    ui_state ui;
    audio_quality q;
} screen_info;
enum key_event key_update(key_state *s, bool pressed, int64_t ms);
enum ui_action ui_update(ui_state *s, enum key_event event, bool display, int64_t now);
void screen_render(const screen_info *info, uint8_t pixels[1024]);
void oled_start(void);
bool oled_present(void);
bool oled_retry(int64_t now);
void oled_show(const screen_info *info);
