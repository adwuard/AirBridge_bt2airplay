#include "controls.h"
#include "face.h"
#include <stdio.h>
#include <string.h>

enum key_event key_update(key_state *s, bool pressed, int64_t ms)
{
    if (pressed != s->raw) { s->changed = ms; s->raw = pressed; }
    if (s->stable == pressed || ms - s->changed < 40) return NONE;
    s->stable = pressed;
    if (pressed) { s->start = s->changed; return NONE; }
    int64_t duration = s->changed - s->start;
    if (duration >= 5000) return RECONFIGURE;
    return duration < 800 ? TAP : NONE;
}

// Only the onboard button has a double tap. Do not open pairing on its first tap.
enum key_event boot_update(key_state *s, bool pressed, int64_t ms)
{
    enum key_event event = key_update(s, pressed, ms);
    if (event == RECONFIGURE) {
        s->tap_deadline = 0;
        return event;
    }
    if (s->tap_deadline && ms > s->tap_deadline) {
        s->tap_deadline = event == TAP ? ms + 450 : 0;
        return TAP;
    }
    if (event == TAP) {
        if (s->tap_deadline) {
            s->tap_deadline = 0;
            return DOUBLE_TAP;
        }
        s->tap_deadline = ms + 450;
    }
    return NONE;
}

// Only render complete, known labels. Unsupported room names use their stable ID.
static int glyph(const unsigned char **p)
{
    const unsigned char *s = *p;
    for (unsigned i=0; i<sizeof(face)/sizeof(face[0]); i++) {
        size_t n = strlen(face[i].text);
        if (!strncmp((const char *)s, face[i].text, n)) { *p = s+n; return (int)i; }
    }
    return -1;
}

static int width(const char *text)
{
    const unsigned char *p = (const unsigned char *)text;
    int pixels = 0;
    while (*p) {
        int i = glyph(&p);
        if (i < 0) return -1;
        pixels += face[i].width;
    }
    return pixels;
}

void screen_lines(const screen_info *v, char lines[4][48])
{
    memset(lines, 0, 4*48);
    if (v->setup) {
#ifdef AIRBRIDGE_TUYA
        if (!v->name) {
            strcpy(lines[0], "AirBridge");
            strcpy(lines[1], "No license");
            return;
        }
        strcpy(lines[0], "Wi-Fi 配网");
        strcpy(lines[1], "Tuya App");
        snprintf(lines[2], 48, "%.16s", v->name);
        strcpy(lines[3], "2.4 GHz");
#else
        snprintf(lines[0], 48, "管理码 %.4s", v->code ? v->code : "----");
        snprintf(lines[1], 48, "%.16s", v->name);
        // The 16-character hotspot password fills all 128 pixels.
        snprintf(lines[2], 48, "%.16s", v->key);
        strcpy(lines[3], "192.168.4.1");
#endif
        return;
    }
    if (v->held_ms >= 800) {
        strcpy(lines[0], "Wi-Fi 配网");
        if (v->held_ms < 5000) {
            snprintf(lines[1], 48, "再按住 %u 秒", (5999-v->held_ms)/1000);
            strcpy(lines[3], "松开取消");
        } else {
            strcpy(lines[1], "松开进入配网");
            strcpy(lines[3], "将重启");
        }
        return;
    }
    if (v->pairing_s && !v->paired) {
        snprintf(lines[0],48,"蓝牙配对 %us", v->pairing_s);
        strcpy(lines[1], "AirBridge");
    } else {
        strcpy(lines[0],"AirBridge");
        if (!v->online) strcpy(lines[1],"连接 Wi-Fi");
        else if (v->blocked) strcpy(lines[1],"转发已停止");
        else if (v->live && v->sending && v->rate)
            snprintf(lines[1],48,"转发 %u Hz",v->rate);
        else if (v->live) strcpy(lines[1],v->sending?"试听中":"连接音箱");
        else if (!v->id[0]) strcpy(lines[1],"请先选择音箱");
        else if (v->result && v->result!=-2) snprintf(lines[1],48,"错误 %d",v->result);
        else strcpy(lines[1], v->paired?"蓝牙已连接":"短按配对");
    }
    if (!v->online) strcpy(lines[2],"等待网络");
    else if (v->id[0]) {
        int w=width(v->speaker);
        if (w>0 && w<=128) snprintf(lines[2],48,"%.32s",v->speaker);
        else snprintf(lines[2],48,"音箱 %.4s",v->id+8);
    }
#ifdef AIRBRIDGE_TUYA
    else strcpy(lines[2],"App 选音箱");
#else
    else strcpy(lines[2],"网页选音箱");
#endif
    if (v->online) snprintf(lines[3],48,"%.15s",v->ip);
    else strcpy(lines[3],"长按5秒配网");
}

void screen_pixels(char lines[4][48], uint8_t pixels[1024])
{
    memset(pixels,0,1024);
    for (int line=0; line<4; ++line) {
        int w=width(lines[line]);
        if (w<0 || w>128) continue;
        int x=(128-w)/2;
        const unsigned char *p=(unsigned char *)lines[line];
        while (*p) {
            int i=glyph(&p);
            if (i<0) break;
            for (unsigned a=0;a<face[i].width;a++,x++)
                for (int y=0;y<16;y++)
                    if (face[i].bits[y] & (0x8000u >> a))
                        pixels[(line*2+y/8)*128+x] |= 1u << (y%8);
        }
    }
    for (int i=0;i<256;i++) pixels[i]^=0xff;
}
