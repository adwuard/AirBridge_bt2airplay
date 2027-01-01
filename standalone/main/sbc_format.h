#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef struct {
    unsigned hz;
    bool mono;
} sbc_format;

// ESP-IDF 5.x delivers the first negotiated SBC codec octet unmodified.
// Its low nibble is a one-hot channel mode, not a channel count. Bluedroid
// delivers two interleaved samples per frame for joint stereo, stereo and dual.
static inline sbc_format sbc_from_cie(uint8_t first)
{
    unsigned rate;
    switch (first & 0xf0) {
    case 0x80: rate = 16000; break;
    case 0x40: rate = 32000; break;
    case 0x20: rate = 44100; break;
    case 0x10: rate = 48000; break;
    default: return (sbc_format){0};
    }
    switch (first & 0x0f) {
    case 0x08: return (sbc_format){rate, true};
    case 0x04: // dual channel
    case 0x02: // stereo
    case 0x01: // joint stereo
        return (sbc_format){rate, false};
    default: return (sbc_format){0};
    }
}
