#pragma once
#include <stdbool.h>
#include <stdint.h>

// Low intensity, packed RGB. Precedence matches the user-facing status.
static inline uint32_t status_color(bool setup, bool wifi, bool pair, bool phone, bool tx) {
    if (setup) return 0x100500;
    if (!wifi) return 0x080001;
    if (tx) return 0x000b07;
    if (pair) return 0x000512;
    if (phone) return 0x000900;
    return 0x020202;
}
void status_light(uint32_t rgb);
