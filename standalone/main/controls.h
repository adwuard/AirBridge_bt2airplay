#pragma once
#include <stdbool.h>
#include <stdint.h>

enum key_event { NONE, TAP, RECONFIGURE, DOUBLE_TAP };
typedef struct {
    bool raw, stable;
    int64_t changed, start, tap_deadline;
} key_state;
typedef struct {
    bool setup, online, paired, live, sending, blocked;
    unsigned pairing_s, held_ms, rate;
    int result;
    const char *name, *key, *code, *ip, *speaker, *id;
} screen_info;
enum key_event key_update(key_state *s, bool pressed, int64_t ms);
enum key_event boot_update(key_state *s, bool pressed, int64_t ms);
void screen_lines(const screen_info *info, char lines[4][48]);
void screen_pixels(char lines[4][48], uint8_t pixels[1024]);
void oled_start(void);
void oled_show(const screen_info *info);
