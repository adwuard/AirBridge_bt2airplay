#pragma once
#include "qos.h"

// Single low-current RGB in the grille. Time comes from the main loop, never
// the media callbacks. Red is reserved for actual failed packets.
typedef struct {
    bool setup, wifi, pairing, phone, streaming, armed;
    unsigned alerts, held_ms;
} light_state;
static inline uint32_t light_color(light_state v, int64_t ms)
{
    unsigned phase=(unsigned)(ms%1000);
    if (v.armed) return phase%400 < 200 ? 0x180000 : 0x160700;
    if (v.held_ms>=8000) return 0x180300;
    if (v.held_ms>=2400) return 0x100515;
    if (v.held_ms>=800) return 0x101010;
    if (v.setup) return ms%1600 < 700 ? 0x100500 : 0;
    if (!v.wifi) return ms%1600 < 700 ? 0x08000e : 0;
    if (v.alerts & (Q_LOSS|Q_GAP)) {
        bool pulse=phase<100 || (phase>=200 && phase<300);
        return pulse ? (v.alerts & Q_LOSS ? 0x1d0000 : 0x180900) : 0;
    }
    if (v.streaming) return ms%320 < 120 ? 0x00110a : 0;
    if (v.pairing) return ms%400 < 200 ? 0x00051a : 0;
    if (v.phone) return 0x000900;
    int step=(ms%3200)/400;
    unsigned white=(unsigned)(step<4 ? step : 7-step);
    return white*0x010101;
}
void status_light(uint32_t rgb);
